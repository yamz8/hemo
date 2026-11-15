#include "reading.h"

#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <optional>

namespace {

bool isWordChar(QChar c) { return c.isLetterOrNumber(); }

// Where a name is found in a line, and how much of it.
struct Match {
    const Marker *marker = nullptr;
    qsizetype start = -1;
    qsizetype length = 0;
};

// The earliest name in the line, the longest one where two start together, so
// "HDL cholesterol" is HDL and "hemoglobin A1c" is HbA1c. Names of three
// letters or fewer (Hb, K, Na, ALT) only count first on their line, since
// they turn up inside other words and units too.
Match findMarker(const QString &folded) {
    Match best;
    // Text before the first letter: list numbers, bullets, spaces.
    qsizetype firstLetter = 0;
    while (firstLetter < folded.size() && !folded[firstLetter].isLetter())
        ++firstLetter;
    for (const Marker &marker : Markers::all()) {
        for (const QString &alias : marker.aliases) {
            const bool shortName = alias.size() <= 3;
            qsizetype from = 0;
            while (true) {
                const qsizetype at = folded.indexOf(alias, from);
                if (at < 0)
                    break;
                from = at + 1;
                if (best.marker && at > best.start)
                    break;
                const qsizetype end = at + alias.size();
                const bool startsWord = at == 0 || !isWordChar(folded[at - 1]) || !isWordChar(alias[0]);
                const bool endsWord = end >= folded.size() || !isWordChar(folded[end]) || !isWordChar(alias.back());
                if (!startsWord || !endsWord)
                    continue;
                if (shortName && (at != firstLetter || (end < folded.size() && folded[end] == '/')))
                    continue;
                if (!best.marker || at < best.start || (at == best.start && alias.size() > best.length))
                    best = {&marker, at, alias.size()};
                break;
            }
        }
    }
    return best;
}

// A stretch of a line with spaces removed and units normalized, and where
// each character of it came from.
struct Normalized {
    QString text;
    QList<qsizetype> origin;
};

Normalized normalizeFrom(const QString &line, qsizetype from) {
    Normalized n;
    for (qsizetype i = from; i < line.size(); ++i) {
        const QString piece = Markers::normalizeUnit(QString(line[i]));
        for (const QChar c : piece) {
            n.text += c;
            n.origin << i;
        }
    }
    return n;
}

// A unit of one of the markers starting at `from` (after spaces), as
// [unit index, end in the line], or {-1, from}.
struct UnitMatch {
    const Marker *marker = nullptr;
    int unit = -1;
    qsizetype start = -1;
    qsizetype end = -1;
};

UnitMatch unitAt(const QString &line, qsizetype from, const QList<const Marker *> &markers) {
    while (from < line.size() && line[from].isSpace())
        ++from;
    if (from >= line.size())
        return {};
    // Units start with a letter, a slash, a percent sign, a micro sign, or a
    // power of ten.
    const QChar first = line[from];
    if (!(first.isLetter() || first == '/' || first == '%' || first == QChar(0x00D7) || first == '1'))
        return {};
    const Normalized n = normalizeFrom(line, from);
    UnitMatch best;
    qsizetype bestLength = 0;
    for (const Marker *marker : markers) {
        for (int u = 0; u < marker->units.size(); ++u) {
            for (const QString &key : marker->units[u].keys) {
                if (key.isEmpty() || key.size() <= bestLength || !n.text.startsWith(key))
                    continue;
                const qsizetype end = n.origin[key.size() - 1] + 1;
                // A unit ends at a word's end: "U/L Normal" is U/L, "mg/dLx" is nothing.
                if (end < line.size() && line[end].isLetter() && line[end - 1].isLetter())
                    continue;
                best = {marker, u, from, end};
                bestLength = key.size();
            }
        }
    }
    return best;
}

const QRegularExpression &numberPattern() {
    static const QRegularExpression pattern(
        QStringLiteral("(?<![\\p{L}\\p{N}.,])([<>\u2264\u2265]=?)?\\s*(\\d+(?:[.,]\\d+)*+)(?![\\d^*])"));
    return pattern;
}

const QRegularExpression &rangePattern() {
    static const QRegularExpression pattern(
        QStringLiteral("(?<![\\p{L}\\p{N}.,^])(\\d+(?:[.,]\\d+)?)\\s*(?:-|\u2013|\u2014|\u2212|~|\\.\\.|"
                       "\\bto\\b|\\bbis\\b|\\ba\\b|\u00e0|\\bal\\b|\\bdo\\b|\u0434\u043e)\\s*(\\d+(?:[.,]\\d+)?)(?![\\d^])"),
        QRegularExpression::CaseInsensitiveOption);
    return pattern;
}

const QRegularExpression &boundPattern() {
    static const QRegularExpression pattern(
        QStringLiteral("(<=?|>=?|\u2264|\u2265|\\bup to\\b|\\bbelow\\b|\\babove\\b|\\bover\\b|\\bunder\\b|\\bmax\\.?|\\bmin\\.?)"
                       "\\s*(\\d+(?:[.,]\\d+)?)(?![\\d^])"),
        QRegularExpression::CaseInsensitiveOption);
    return pattern;
}

bool countsPerMicrolitre(const Marker *marker, int unit) {
    return marker && unit >= 0 && marker->units[unit].factor < 0.01;
}

// The unit a value without one is most likely in: of the SI and
// conventional units, the one whose typical range it falls near, if exactly
// one does; failing those, any other unit the same way.
int plausibleUnit(const Marker &marker, double value) {
    auto plausible = [&](int u) {
        const Range range = marker.any;
        const double low = std::isnan(range.low) ? Open : marker.units[u].fromBase(range.low);
        const double high = std::isnan(range.high) ? Open : marker.units[u].fromBase(range.high);
        const double top = std::isnan(high) ? low * 4 : high;
        const double bottom = std::isnan(low) || low <= 0 ? top / 20 : low;
        return value >= bottom / 2 && value <= top * 2;
    };
    for (int u = 0; u < marker.units.size(); ++u)
        if (marker.units[u].keys.contains(QString()))
            return u;
    QList<int> main{marker.si}, others;
    if (marker.conventional != marker.si)
        main << marker.conventional;
    for (int u = 0; u < marker.units.size(); ++u)
        if (!main.contains(u))
            others << u;
    for (const QList<int> &group : {main, others}) {
        int found = -1;
        bool ambiguous = false;
        for (const int u : group) {
            if (!plausible(u))
                continue;
            // Two spellings of one unit (10⁹/L and 10³/µL) agree.
            if (found >= 0 && (marker.units[found].factor != marker.units[u].factor
                               || marker.units[found].offset != marker.units[u].offset))
                ambiguous = true;
            else if (found < 0)
                found = u;
        }
        if (ambiguous)
            return -1;
        if (found >= 0)
            return found;
    }
    return -1;
}

double convert(const Marker &marker, int from, int to, double value) {
    if (from == to || from < 0 || to < 0 || std::isnan(value))
        return value;
    return marker.units[to].fromBase(marker.units[from].toBase(value));
}

} // namespace

namespace Reports {

bool parseNumber(const QString &text, double *value, int *decimals) {
    QString s = text.trimmed();
    if (s.isEmpty())
        return false;
    // Several separators, or a separator before a group of three repeated,
    // is a thousands separator: 1,234,567 or 1.234.567.
    static const QRegularExpression grouped("^\\d{1,3}([.,])\\d{3}(\\1\\d{3})+$");
    int places = 0;
    if (grouped.match(s).hasMatch()) {
        s.remove(',').remove('.');
    } else {
        // Both a comma and a point: the last is the decimal separator.
        const qsizetype comma = s.lastIndexOf(','), point = s.lastIndexOf('.');
        if (comma >= 0 && point >= 0) {
            const QChar group = comma > point ? '.' : ',';
            s.remove(group);
        }
        s.replace(',', '.');
        if (s.count('.') > 1)
            return false;
        const qsizetype dot = s.indexOf('.');
        places = dot < 0 ? 0 : int(s.size() - dot - 1);
    }
    bool ok = false;
    const double v = s.toDouble(&ok);
    if (!ok || !std::isfinite(v))
        return false;
    *value = v;
    if (decimals)
        *decimals = places;
    return true;
}

} // namespace Reports

namespace {

// One result from one line of a report, if the line holds one. `shown` is the
// line as the report printed it, kept to show where the result came from.
std::optional<Reading> readLine(const QString &line, const QString &shown) {
    static const QRegularExpression ratio("\\b(ratio|quotient|verhaltnis|rapport|indice aterogenico)\\b");
    const QString folded = Markers::foldText(line);
    const Match match = findMarker(folded);
    if (!match.marker)
        return std::nullopt;
    if (match.marker->id != "inr" && ratio.match(folded).hasMatch())
        return std::nullopt;
    // Ionized calcium is a different test from total calcium, with its own
    // range, though its name contains the other's.
    static const QRegularExpression ionized("ioni[sz]|jonis|ионизир|іонізов|ιονισμ");
    if (match.marker->id == "calcium" && ionized.match(folded).hasMatch())
        return std::nullopt;

    // The marker, and its sibling counted the other way (neutrophils as a
    // count or a percentage), which the unit decides between.
    QList<const Marker *> candidates{match.marker};
    QString base = match.marker->id;
    if (base.endsWith("_pct"))
        base.chop(4);
    for (const QString &id : {base, base + "_pct"})
        if (const Marker *m = Markers::find(id); m && m != match.marker)
            candidates << m;

    qsizetype pos = match.start + match.length;
    // Some labs print the unit before the value.
    UnitMatch unit = unitAt(line, pos, candidates);
    qsizetype valueFrom = unit.marker ? unit.end : pos;

    const QRegularExpressionMatch number = numberPattern().match(line, valueFrom);
    if (!number.hasMatch())
        return std::nullopt;
    const qsizetype valueEnd = number.capturedEnd();

    if (!unit.marker) {
        // Skip flags labs print between the value and the unit.
        static const QRegularExpression flags("^(?:\\s*(?:\\(?(?:hh|ll|high|low|h|l|a|n)\\)?(?=\\s|$)|[*!+\u2191\u2193]))*",
                                              QRegularExpression::CaseInsensitiveOption);
        const qsizetype after = valueEnd + flags.match(line.mid(valueEnd)).capturedLength();
        unit = unitAt(line, after, candidates);
    }

    // The lab's range, after the value and its unit.
    const qsizetype rangeFrom = unit.marker && unit.start >= valueEnd ? unit.end : valueEnd;
    Range lab;
    qsizetype rangeEnd = rangeFrom;
    const QRegularExpressionMatch span = rangePattern().match(line, rangeFrom);
    const QRegularExpressionMatch bound = boundPattern().match(line, rangeFrom);
    if (span.hasMatch() && (!bound.hasMatch() || span.capturedStart() <= bound.capturedStart())) {
        double low = 0, high = 0;
        if (Reports::parseNumber(span.captured(1), &low) && Reports::parseNumber(span.captured(2), &high) && low <= high) {
            lab = {low, high};
            rangeEnd = span.capturedEnd();
        }
    } else if (bound.hasMatch()) {
        double limit = 0;
        const QString word = bound.captured(1).toLower();
        if (Reports::parseNumber(bound.captured(2), &limit)) {
            const bool upper = word.startsWith('<') || word == QString(QChar(0x2264)) || word.startsWith("up")
                               || word.startsWith("below") || word.startsWith("under") || word.startsWith("max");
            lab = upper ? Range{Open, limit} : Range{limit, Open};
            rangeEnd = bound.capturedEnd();
        }
    }

    // A unit printed after the range.
    if (!unit.marker) {
        for (qsizetype i = rangeEnd; i < line.size() && !unit.marker; ++i)
            if ((i == 0 || line[i - 1].isSpace()) && !line[i].isSpace())
                unit = unitAt(line, i, candidates);
    }

    const Marker *marker = unit.marker ? unit.marker : match.marker;

    Reading reading;
    reading.marker = marker->id;
    reading.qualifier = number.captured(1).left(1);
    if (reading.qualifier == QString(QChar(0x2264)))
        reading.qualifier = "<";
    else if (reading.qualifier == QString(QChar(0x2265)))
        reading.qualifier = ">";
    QString digits = number.captured(2);
    // 4,500 per microlitre is four and a half thousand, not four and a half.
    static const QRegularExpression thousands("^\\d{1,3},\\d{3}$");
    if (countsPerMicrolitre(marker, unit.unit) && thousands.match(digits).hasMatch())
        digits.remove(',');
    if (!Reports::parseNumber(digits, &reading.value, &reading.decimals))
        return std::nullopt;
    reading.unit = unit.unit;
    if (unit.marker) {
        reading.unitText = line.mid(unit.start, unit.end - unit.start).trimmed();
    } else {
        // A unit Hemo doesn't know is kept as written, and not guessed at.
        static const QRegularExpression unknownUnit("^\\s*([^\\s\\d()<>\\-][^\\s]*/[^\\s]+|%)(?=\\s|$)");
        const QRegularExpressionMatch m = unknownUnit.match(line.mid(valueEnd));
        if (m.hasMatch())
            reading.unitText = m.captured(1);
    }
    if (reading.unit < 0 && reading.unitText.isEmpty()) {
        reading.unit = plausibleUnit(*marker, reading.value);
        reading.unitAssumed = reading.unit >= 0 && !marker->units[reading.unit].keys.contains(QString());
    }
    reading.lab = lab;
    reading.line = shown.simplified();
    return reading;
}

// Invisible marks that set the direction of right-to-left text. PDFs of
// Hebrew and Arabic reports wrap every run of text in them.
QString withoutDirectionMarks(QString line) {
    static const QRegularExpression marks(QStringLiteral("[\u200E\u200F\u061C\u202A-\u202E\u2066-\u2069]"));
    return line.remove(marks);
}

// A line laid out value first, as a right-to-left report reads once its
// columns are put left to right: "7.0 K/ul   WBC" is "WBC 7.0 K/ul".
QString nameFirst(const QString &line) {
    static const QRegularExpression valueFirst(
        QStringLiteral("^\\s*([<>\u2264\u2265]?\\s*\\d[\\d.,]*)(?:\\s?(\\S+))?\\s{2,}(\\p{L}.*?)\\s*$"));
    const QRegularExpressionMatch m = valueFirst.match(line);
    if (!m.hasMatch())
        return {};
    return m.captured(3) + "  " + m.captured(1) + (m.captured(2).isEmpty() ? QString() : " " + m.captured(2));
}

} // namespace

namespace Reports {

QList<Reading> parse(const QString &text) {
    QList<Reading> readings;
    QSet<QString> seen;
    static const QRegularExpression newline("\r\n|\n|\r");
    for (QString line : text.split(newline)) {
        line = withoutDirectionMarks(line.replace('\t', ' '));
        if (line.trimmed().isEmpty())
            continue;
        std::optional<Reading> reading = readLine(line, line);
        if (!reading) {
            if (const QString reordered = nameFirst(line); !reordered.isEmpty())
                reading = readLine(reordered, line);
        }
        if (!reading || seen.contains(reading->marker))
            continue;
        seen.insert(reading->marker);
        readings << *reading;
    }
    return readings;
}

QString formatNumber(double value, int decimals) {
    // No thousands separators: 1,245 would read back as one and a quarter
    // where the comma is the decimal separator.
    QLocale locale;
    locale.setNumberOptions(QLocale::OmitGroupSeparator);
    if (decimals >= 0)
        return locale.toString(value, 'f', decimals);
    const double magnitude = std::fabs(value);
    const int places = magnitude >= 100 ? 0 : magnitude >= 10 ? 1 : magnitude >= 1 ? 2 : 3;
    QString text = locale.toString(value, 'f', places);
    if (places > 0) {
        const QString point = locale.decimalPoint();
        while (text.endsWith(locale.zeroDigit()))
            text.chop(1);
        if (text.endsWith(point))
            text.chop(point.size());
    }
    return text;
}

Evaluation evaluate(const Reading &reading, UnitSystem system, Sex sex) {
    Evaluation e;
    const Marker *marker = Markers::find(reading.marker);
    if (!marker)
        return e;

    int target = reading.unit;
    if (reading.unit >= 0 && system == UnitSystem::SI)
        target = marker->si;
    else if (reading.unit >= 0 && system == UnitSystem::Conventional)
        target = marker->conventional;
    const bool asReported = target == reading.unit;

    e.value = convert(*marker, reading.unit, target, reading.value);
    const int decimals = asReported ? reading.decimals : -1;
    e.valueText = reading.qualifier + formatNumber(e.value, decimals);
    if (target < 0)
        e.unitText = reading.unitText;
    else if (asReported && !reading.unitText.isEmpty())
        e.unitText = reading.unitText;
    else
        e.unitText = marker->units[target].label;

    if (!reading.lab.isOpen()) {
        e.range = {convert(*marker, reading.unit, target, reading.lab.low),
                   convert(*marker, reading.unit, target, reading.lab.high)};
        e.rangeFromLab = true;
    } else if (target >= 0) {
        const Range typical = marker->range(int(sex));
        e.range = {std::isnan(typical.low) ? Open : marker->units[target].fromBase(typical.low),
                   std::isnan(typical.high) ? Open : marker->units[target].fromBase(typical.high)};
    }
    if (e.range.isOpen())
        return e;
    e.rangeText = ReportTexts::rangeText(e.range, e.unitText, -1);

    const double v = e.value, low = e.range.low, high = e.range.high;
    const bool hasLow = !std::isnan(low), hasHigh = !std::isnan(high);
    if (reading.qualifier == "<") {
        // Below a bound: low if the bound is at or under the range, unknown if
        // the bound is above it.
        e.status = hasLow && v <= low ? Status::Low : hasHigh && v > high ? Status::Unknown : Status::Normal;
    } else if (reading.qualifier == ">") {
        e.status = hasHigh && v >= high ? Status::High : hasLow && v < low ? Status::Unknown : Status::Normal;
    } else {
        e.status = hasLow && v < low ? Status::Low : hasHigh && v > high ? Status::High : Status::Normal;
    }

    // The range sits in the middle half of the bar.
    double lo = hasLow ? low : 0;
    double hi = hasHigh ? high : (lo > 0 ? lo * 2 : 1);
    if (hi <= lo)
        hi = lo + 1;
    e.position = std::clamp(0.25 + 0.5 * (v - lo) / (hi - lo), 0.02, 0.98);
    return e;
}

} // namespace Reports

QString ReportTexts::status(Status status) {
    switch (status) {
    case Status::Low: return tr("Low");
    case Status::Normal: return tr("In range");
    case Status::High: return tr("High");
    case Status::Unknown: break;
    }
    return tr("No range");
}

QString ReportTexts::rangeText(const Range &range, const QString &unit, int decimals) {
    const QString low = Reports::formatNumber(range.low, decimals), high = Reports::formatNumber(range.high, decimals);
    QString text;
    if (std::isnan(range.low))
        text = QStringLiteral("< %1").arg(high);
    else if (std::isnan(range.high))
        text = QStringLiteral("> %1").arg(low);
    else
        text = QStringLiteral("%1–%2").arg(low, high);
    return unit.isEmpty() ? text : text + ' ' + unit;
}
