#include "reading.h"

#include <QLocale>
#include <QRegularExpression>
#include <QHash>
#include <algorithm>
#include <cmath>
#include <limits>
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
// letters or fewer (Hb, K, Na, ALT) only count first on their line, or in
// brackets after the full name, since they turn up inside other words and
// units too.
Match findMarker(const QString &folded) {
    Match best;
    // Text before the first letter: list numbers, bullets, spaces.
    qsizetype firstLetter = 0;
    while (firstLetter < folded.size() && !folded[firstLetter].isLetter())
        ++firstLetter;
    for (const Marker &marker : Markers::all()) {
        for (const QString &alias : marker.aliases) {
            // Short in an alphabet, that is: three Chinese or Japanese
            // characters already make a whole name.
            const QChar::Script script = alias[0].script();
            const bool alphabetic = script == QChar::Script_Latin || script == QChar::Script_Greek
                                    || script == QChar::Script_Cyrillic || script == QChar::Script_Common;
            const bool shortName = alias.size() <= 3 && alphabetic;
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
                // ...or after a name in another script ("平均血红蛋白含量 MCH"),
                // in brackets after the full name ("Aspartat transaminaz (AST)"),
                // or after a word that only qualifies it ("Serum ALT", "Total WBC").
                static const QRegularExpression qualifier(
                    QStringLiteral("^\\s*(?:\\d{1,2}[.:]\\d{2}\\s+)?(?:serum|plasma|blood|whole blood|total|fasting|absolute|"
                                   "s|p|b|fs|fp|ps|abs)[\\s.-]+$"));
                bool first = at == firstLetter || (at > 0 && folded[at - 1] == '(' && end < folded.size()
                                                   && (folded[end] == ')' || folded[end] == ','))
                             || qualifier.match(folded.left(at)).hasMatch();
                if (!first && at > firstLetter && alias[0].script() == QChar::Script_Latin) {
                    first = true;
                    for (qsizetype i = firstLetter; i < at && first; ++i)
                        first = !folded[i].isLetter() || folded[i].script() != QChar::Script_Latin;
                }
                if (shortName && (!first || (end < folded.size() && folded[end] == '/')))
                    continue;
                if (!best.marker || at < best.start || (at == best.start && alias.size() > best.length))
                    best = {&marker, at, alias.size()};
                break;
            }
        }
    }
    return best;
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
    // The text ahead, up to a gap between columns, normalized as a whole and
    // a character at a time more, so a key's end is found in the line:
    // "x10E3/cmm" reads as 10^3/mm3.
    qsizetype size = std::min<qsizetype>(28, line.size() - from);
    if (const qsizetype gap = line.indexOf("  ", from); gap >= 0 && gap - from < size)
        size = gap - from;
    QStringList prefixes;
    for (qsizetype k = 1; k <= size; ++k) {
        QString n = Markers::normalizeUnit(line.mid(from, k));
        // "x10^9/L" is 10^9/L.
        if (n.startsWith("x10"))
            n.remove(0, 1);
        prefixes << n;
    }
    if (prefixes.isEmpty())
        return {};
    UnitMatch best;
    qsizetype bestLength = 0;
    for (const Marker *marker : markers) {
        for (int u = 0; u < marker->units.size(); ++u) {
            for (const QString &key : marker->units[u].keys) {
                if (key.isEmpty() || key.size() <= bestLength || !prefixes.last().startsWith(key))
                    continue;
                qsizetype k = 0;
                while (!prefixes[k].startsWith(key))
                    ++k;
                const qsizetype end = from + k + 1;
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

// ---------------------------------------------------------------------------
// Cleaning a line

// Invisible marks that set the direction of right-to-left text (PDFs of
// Hebrew and Arabic reports wrap every run of text in them), full-width
// letters and digits as Japanese and Chinese reports print them, Arabic and
// Persian digits, and wave dashes, all made plain. Each character stays one
// character, so columns keep their places.
QString cleanLine(const QString &raw) {
    QString line;
    line.reserve(raw.size());
    for (QChar c : raw) {
        const char16_t u = c.unicode();
        if (u == 0x200E || u == 0x200F || u == 0x061C || (u >= 0x202A && u <= 0x202E) || (u >= 0x2066 && u <= 0x2069))
            continue;
        if (u == '\t' || u == 0x3000 || u == 0x00A0)
            c = ' ';
        else if (u == 0xFF5E || u == 0x301C)
            c = '~';
        else if (u >= 0xFF01 && u <= 0xFF5D)
            c = QChar(char16_t(u - 0xFEE0));
        else if (u >= 0x0660 && u <= 0x0669)
            c = QChar(char16_t('0' + u - 0x0660));
        else if (u >= 0x06F0 && u <= 0x06F9)
            c = QChar(char16_t('0' + u - 0x06F0));
        line += c;
    }
    return line;
}

// A line laid out value first, as a right-to-left report reads once its
// columns are put left to right: "7.0 K/ul   WBC" is "WBC 7.0 K/ul".
QString nameFirst(const QString &line) {
    static const QRegularExpression valueFirst(
        QStringLiteral("^\\s*([<>≤≥]?\\s*\\d[\\d.,]*)(?:\\s?(\\S+))?\\s{2,}(\\p{L}.*?)\\s*$"));
    const QRegularExpressionMatch m = valueFirst.match(line);
    if (!m.hasMatch())
        return {};
    return m.captured(3) + "  " + m.captured(1) + (m.captured(2).isEmpty() ? QString() : " " + m.captured(2));
}

double parseCount(const QString &digits, bool perMicrolitre, int *decimals = nullptr) {
    // 4,500 or 4.500 cells per microlitre is four and a half thousand.
    static const QRegularExpression thousands(QStringLiteral("^\\d{1,3}(?:[.,]\\d{3})+$"));
    if (perMicrolitre && thousands.match(digits).hasMatch()) {
        QString plain = digits;
        plain.remove(',').remove('.');
        if (decimals)
            *decimals = 0;
        return plain.toDouble();
    }
    double value = Open;
    if (!Reports::parseNumber(digits, &value, decimals))
        return Open;
    return value;
}

// ---------------------------------------------------------------------------
// Reading a line as a row of a table: numbers, ranges, units, dates, flags,
// and labels, each where it is in the line.

enum class Kind { Number, Range, Unit, Date, Flag, Label, Word };

struct Token {
    Kind kind = Kind::Word;
    qsizetype start = 0;
    qsizetype end = 0;
    QString digits;            // a number as written
    QString qualifier;         // "<" or ">" for a number given as a bound
    QString lowText;           // a range's ends as written; empty where it's open
    QString highText;
    bool comparator = false;   // a range written "<5" or ">60", which can also be a result
    const Marker *unitMarker = nullptr;
    int unit = -1;
    QString unitText;
    Sex sex = Sex::Any;        // a label or a range for women or men only
    bool interpretive = false; // a range for a category ("Pre-diabetes: 5.7-6.4"), not the reference
    bool labelled = false;     // a range right after its label
};

Token token(Kind kind, qsizetype start, qsizetype end) {
    Token t;
    t.kind = kind;
    t.start = start;
    t.end = end;
    return t;
}

const QRegularExpression &datePattern() {
    static const QRegularExpression pattern(
        QStringLiteral("(?:[mtshr]\\d{1,2}\\.\\d{1,2}\\.\\d{1,2}|\\d{1,4}([./-])\\d{1,2}\\1\\d{1,4}|\\d{1,2}:\\d{2}(?::\\d{2})?)"
                       "(?![\\d.,]*\\d)"));
    return pattern;
}

const QString &numberText() {
    static const QString text = QStringLiteral("\\d+(?:[.,]\\d+)*");
    return text;
}

const QRegularExpression &rangePattern() {
    static const QRegularExpression pattern(
        "(" + numberText() + ")\\s*(?:-|–|—|−|~|\\.\\.|\\bto\\b|\\bbis\\b|\\ba\\b|\\bal\\b|\\bdo\\b|"
        "\\bate\\b|\\bhasta\\b|до)\\s*(" + numberText() + ")(?![\\d^])");
    return pattern;
}

// Bounds: "<5", "> OR = 40", "up to 35", "inferior a 5,7", "до 5".
const QRegularExpression &boundPattern() {
    static const QRegularExpression pattern(
        "(<\\s*or\\s*=|>\\s*or\\s*=|<=?|>=?|≤|≥|=<|=>|\\bup\\s?to\\b|\\bless than\\b|\\bgreater than\\b|\\bbelow\\b|"
        "\\babove\\b|\\bunder\\b|\\bover\\b|\\bmax\\.?|\\bmin\\.?|\\binferior(?:e)? a\\b|\\bsuperior(?:e)? a\\b|"
        "\\bigual ou superior a\\b|\\bigual ou inferior a\\b|\\bmenor (?:de|que|a)\\b|\\bmayor (?:de|que|a)\\b|"
        "\\bhasta\\b|\\bfino a\\b|\\bate\\b|\\bponizej\\b|\\bpowyzej\\b|\\bbis\\b|до|ниже|"
        "выше|более|менее)\\s*(" + numberText() + ")(?![\\d^])");
    return pattern;
}

bool upperBound(const QString &word) {
    static const QRegularExpression upper(QStringLiteral("^(<|≤|=<|up|less|below|under|max|inferior|igual ou inferior|menor|"
                                                         "hasta|fino|ate|ponizej|bis|до|ниже|"
                                                         "менее)"));
    return upper.match(word).hasMatch();
}

const QRegularExpression &flagPattern() {
    static const QRegularExpression pattern(
        QStringLiteral("(?:hh|ll|h|l|a|n|b|c|d|\\*+|!+|↑+|↓+|▲|▼|\\++|-|high|low|hoch|niedrig|alto|bajo|"
                       "baixo|basso|haut|bas|abnormal|crit)(?=\\s|$|[,;])"));
    return pattern;
}

// Words that say whom a range is for.
Sex sexOf(const QString &word) {
    static const QStringList women{"female", "females", "women", "woman", "f", "w", "donne", "donna", "mujeres", "mujer",
                                   "mulheres", "mulher", "frauen", "frau", "femmes", "femme", "kadin", "kobiety",
                                   "vrouwen", "vrouw", "женщины", "жен",
                                   "ж", "女性", "女", "여", "여자", "نساء",
                                   "إناث", "nainen", "kvinnor", "kvinder", "kvinner"};
    static const QStringList men{"male", "males", "men", "man", "m", "uomini", "uomo", "hombres", "hombre", "varones",
                                 "homens", "homem", "manner", "mann", "hommes", "homme", "erkek", "mezczyzni", "mannen",
                                 "мужчины", "муж", "м",
                                 "男性", "男", "남", "남자", "رجال",
                                 "ذكور", "mies", "maend", "menn"};
    QString w = word;
    while (w.endsWith(':') || w.endsWith('.') || w.endsWith(')'))
        w.chop(1);
    while (w.startsWith('('))
        w.remove(0, 1);
    if (women.contains(w))
        return Sex::Female;
    if (men.contains(w))
        return Sex::Male;
    return Sex::Any;
}

// Labels that introduce the reference range itself, not a category.
bool referenceWord(const QString &word) {
    static const QRegularExpression reference(QStringLiteral(
        "^(normal|normale|normaal|norma|norm|ref|reference|referencia|referenza|referentie|referenz|referans|"
        "riferimento|range|valores?|valeurs?|норма|нормы|adult|adults|"
        "adultos|adulti|adultes|erwachsene|optimal|ottimale|optimo|otimo|desirable|desejavel|desiderabile|deseable|"
        "souhaitable|healthy|sufficien\\w*|suficien\\w*|sufficienza|suffisan\\w*|non[- ]?diabeti\\w*|no diabeti\\w*|"
        "nao diabeti\\w*|non diabeti\\w*)"));
    return reference.match(word).hasMatch();
}

Token unitToken(const QString &line, const UnitMatch &unit, qsizetype start) {
    Token t = token(Kind::Unit, start, unit.end);
    t.unitMarker = unit.marker;
    t.unit = unit.unit;
    t.unitText = line.mid(unit.start, unit.end - unit.start);
    return t;
}

// Tokens of `folded` (the line folded by Markers::foldText, the same length)
// from `from` to `to`. Units are read from `line`, as written.
QList<Token> tokenize(const QString &line, const QString &folded, qsizetype from, qsizetype to,
                      const QList<const Marker *> &candidates) {
    QList<Token> tokens;
    const QString text = folded.left(to);
    const QString written = line.left(to);
    const auto anchored = QRegularExpression::AnchorAtOffsetMatchOption;
    Sex labelSex = Sex::Any;
    bool labelInterpretive = false;
    bool labelPending = false;
    auto addRange = [&](Token t) {
        t.kind = Kind::Range;
        if (labelPending) {
            t.sex = labelSex;
            t.interpretive = labelInterpretive;
            t.labelled = true;
            labelPending = false;
        }
        tokens << t;
    };
    qsizetype pos = from;
    while (pos < text.size()) {
        const QChar c = text[pos];
        if (c.isSpace() || c == ',' || c == ';' || c == '|' || c == QChar(0x00B7)) {
            ++pos;
            continue;
        }
        // A bracketed group: a range "(130-180)", a unit "(mmol/L)", or more
        // of the name "(CKD-EPI 2021)".
        if (c == '(' || c == '[') {
            const qsizetype close = text.indexOf(c == '(' ? ')' : ']', pos);
            if (close < 0) {
                ++pos;
                continue;
            }
            const QString inner = text.mid(pos + 1, close - pos - 1).trimmed();
            const QRegularExpressionMatch span = rangePattern().match(inner);
            const QRegularExpressionMatch bound = boundPattern().match(inner);
            qsizetype innerStart = pos + 1;
            while (innerStart < close && text[innerStart].isSpace())
                ++innerStart;
            const UnitMatch unit = unitAt(written.left(close), innerStart, candidates);
            if (span.hasMatch() && span.capturedStart() == 0 && span.capturedLength() == inner.size()) {
                Token t = token(Kind::Range, pos, close + 1);
                t.lowText = span.captured(1);
                t.highText = span.captured(2);
                addRange(t);
            } else if (bound.hasMatch() && bound.capturedStart() == 0 && bound.capturedLength() == inner.size()) {
                Token t = token(Kind::Range, pos, close + 1);
                (upperBound(bound.captured(1)) ? t.highText : t.lowText) = bound.captured(2);
                addRange(t);
            } else if (unit.marker && unit.end >= close - 1) {
                tokens << unitToken(line, unit, pos);
                tokens.last().end = close + 1;
            } else {
                tokens << token(Kind::Word, pos, close + 1);
            }
            pos = close + 1;
            continue;
        }
        if (QRegularExpressionMatch m = datePattern().match(text, pos, QRegularExpression::NormalMatch, anchored);
            m.hasMatch() && (m.capturedEnd() >= text.size() || !text[m.capturedEnd()].isLetter())) {
            tokens << token(Kind::Date, pos, m.capturedEnd());
            pos = m.capturedEnd();
            continue;
        }
        // Units that begin with a digit or a times sign: 10^9/L, ×10³/µL.
        if (c == '1' || c == QChar(0x00D7) || c == 'x') {
            const UnitMatch unit = unitAt(written, pos, candidates);
            if (unit.marker && (c != '1' || unit.end - pos > 3)) {
                tokens << unitToken(line, unit, pos);
                pos = unit.end;
                continue;
            }
        }
        if (c.isDigit()) {
            double low = 0, high = 0;
            if (QRegularExpressionMatch m = rangePattern().match(text, pos, QRegularExpression::NormalMatch, anchored);
                m.hasMatch() && Reports::parseNumber(m.captured(1), &low) && Reports::parseNumber(m.captured(2), &high)
                && (low <= high || parseCount(m.captured(1), true) <= parseCount(m.captured(2), true))) {
                Token t = token(Kind::Range, pos, m.capturedEnd());
                t.lowText = m.captured(1);
                t.highText = m.captured(2);
                addRange(t);
                pos = t.end;
                continue;
            }
        } else if (QRegularExpressionMatch m = boundPattern().match(text, pos, QRegularExpression::NormalMatch, anchored);
                   m.hasMatch() && (pos == 0 || !text[pos - 1].isLetter())) {
            Token t = token(Kind::Range, pos, m.capturedEnd());
            const QString word = m.captured(1);
            (upperBound(word) ? t.highText : t.lowText) = m.captured(2);
            t.comparator = !word.front().isLetter();
            if (t.comparator)
                t.qualifier = upperBound(word) ? "<" : ">";
            t.digits = m.captured(2);
            addRange(t);
            pos = t.end;
            continue;
        }
        if (c.isDigit()) {
            static const QRegularExpression number("(" + numberText() + ")");
            const QRegularExpressionMatch m = number.match(text, pos, QRegularExpression::NormalMatch, anchored);
            const qsizetype end = m.capturedEnd();
            const QString digits = m.captured(1);
            const QChar next = end < text.size() ? text[end] : QChar(' ');
            // Japanese bounds: 40以上 is 40 or more, 84.9以下 84.9 or less.
            const QString suffix = text.mid(end, 2);
            if (suffix == QString::fromUtf8("以上") || suffix == QString::fromUtf8("以下")
                || suffix == QString::fromUtf8("未満")) {
                Token t = token(Kind::Range, pos, end + 2);
                (suffix == QString::fromUtf8("以上") ? t.lowText : t.highText) = digits;
                addRange(t);
                pos = end + 2;
                continue;
            }
            // A lab's code ("01"), a part of a name ("25-OH", "3e"), or a
            // number glued to a flag ("128L") or a unit ("92mg/dL").
            const bool code = digits.size() > 1 && digits.startsWith('0') && digits[1].isDigit();
            bool word = code || next == '^' || (next == '-' && end + 1 < text.size() && text[end + 1].isLetter());
            if (!word && next.isLetter()) {
                const QRegularExpressionMatch flag = flagPattern().match(text, end, QRegularExpression::NormalMatch, anchored);
                const UnitMatch unit = unitAt(written, end, candidates);
                if (!flag.hasMatch() && !unit.marker)
                    word = true;
            }
            if (word) {
                qsizetype stop = end;
                while (stop < text.size() && !text[stop].isSpace())
                    ++stop;
                tokens << token(Kind::Word, pos, stop);
                pos = stop;
                continue;
            }
            Token t = token(Kind::Number, pos, end);
            t.digits = digits;
            tokens << t;
            pos = end;
            continue;
        }
        if (QRegularExpressionMatch m = flagPattern().match(text, pos, QRegularExpression::NormalMatch, anchored);
            m.hasMatch() && (pos == 0 || !text[pos - 1].isLetter())) {
            // A one-letter flag follows a number; otherwise it's a word.
            if (!(m.capturedLength() == 1 && c.isLetter() && (tokens.isEmpty() || tokens.last().kind != Kind::Number))) {
                tokens << token(Kind::Flag, pos, m.capturedEnd());
                pos = m.capturedEnd();
                continue;
            }
        }
        if (const UnitMatch unit = unitAt(written, pos, candidates); unit.marker) {
            tokens << unitToken(line, unit, pos);
            pos = unit.end;
            continue;
        }
        // A word: a unit Hemo doesn't know, a label, or anything else.
        qsizetype stop = pos;
        while (stop < text.size() && !text[stop].isSpace() && (stop == pos || text[stop] != '('))
            ++stop;
        const QString word = text.mid(pos, stop - pos);
        static const QRegularExpression unknownUnit(QStringLiteral("^([^\\d()<>\\-][^\\s]*/[^\\s]+|%)$"));
        Token t = token(Kind::Word, pos, stop);
        // One-letter words are a sex only as a label ("M:"), except in
        // Chinese, Japanese, and Korean, where one character is a word.
        const bool shortWord = word.size() <= 2 && !word.endsWith(':') && word.front().unicode() < 0x3000;
        const Sex sex = shortWord ? Sex::Any : sexOf(word);
        if (unknownUnit.match(word).hasMatch() && !word.endsWith(':')) {
            t.kind = Kind::Unit;
            t.unitText = line.mid(pos, stop - pos);
        } else if (sex != Sex::Any || word.endsWith(':')) {
            t.kind = Kind::Label;
            t.sex = sex;
            labelSex = sex;
            const QString previous = !tokens.isEmpty() && tokens.last().kind == Kind::Word
                                         ? text.mid(tokens.last().start, tokens.last().end - tokens.last().start) + " "
                                         : QString();
            labelInterpretive = sex == Sex::Any && !referenceWord(word) && !referenceWord(previous + word);
            labelPending = true;
        }
        tokens << t;
        pos = stop;
    }
    return tokens;
}

// ---------------------------------------------------------------------------
// Where a table's results are: the result column's header ("Result",
// "Ergebnis", "今回"), or, in a report of results over time, the newest
// date's column.

struct Span {
    qsizetype start = 0;
    qsizetype end = 0;
};

// What a table's header says: where its results are, and the units its
// columns give ("Absolute (x10^3/cmm)").
struct Header {
    QList<Span> results;
    QList<std::pair<Span, QString>> units;
    int dates = 0;       // dated columns of results over time,
    int newest = -1;     // and which of them, left to right, is the newest
};

qint64 dateKey(const QString &date, bool monthFirst) {
    static const QRegularExpression era(QStringLiteral("^([mtshr])(\\d{1,2})\\.(\\d{1,2})\\.(\\d{1,2})$"));
    if (const QRegularExpressionMatch m = era.match(date); m.hasMatch()) {
        static const QHash<QChar, int> start{{'m', 1867}, {'t', 1911}, {'s', 1925}, {'h', 1988}, {'r', 2018}};
        return qint64(start.value(m.captured(1)[0]) + m.captured(2).toInt()) * 10000 + m.captured(3).toInt() * 100
               + m.captured(4).toInt();
    }
    static const QRegularExpression separator(QStringLiteral("[./-]"));
    const QStringList parts = date.split(separator);
    if (parts.size() != 3)
        return 0;
    int y = 0, mo = 0, d = 0;
    if (parts[0].size() == 4) {
        y = parts[0].toInt();
        mo = parts[1].toInt();
        d = parts[2].toInt();
    } else {
        y = parts[2].toInt();
        mo = parts[monthFirst ? 0 : 1].toInt();
        d = parts[monthFirst ? 1 : 0].toInt();
    }
    if (y < 100)
        y += 2000;
    return qint64(y) * 10000 + mo * 100 + d;
}

// What a header line sets, or nothing when it isn't a header.
std::optional<Header> headerColumns(const QString &folded) {
    static const QRegularExpression resultWord(QStringLiteral(
        "(?<![\\p{L}])(results?|ergebnis(?:se)?|resultats?|resultados?|risultat[oi]|wynik|uitslag|"
        "результат|sonuc|结果|結果|今回|"
        "결과|النتيجة|in range|out of range|tulos)(?![\\p{L}])"));
    static const QRegularExpression earlier(QStringLiteral(
        "(previous|prior|last|earlier|vorher\\w*|vorwert|anterior\\w*|precedent\\w*|anteriorit\\w*|poprzedni\\w*|vorig\\w*|"
        "предыдущ\\w*|onceki|前回)\\s*$"));
    static const QRegularExpression digit(QStringLiteral("\\d"));
    static const QRegularExpression cells(QStringLiteral("\\S+(?:\\s\\S+)*"));
    static const QRegularExpression separator(QStringLiteral("[./-]"));

    // Cells: runs of text set apart by two spaces or more.
    int cellCount = 0;
    for (auto it = cells.globalMatch(folded); it.hasNext(); it.next())
        ++cellCount;

    QList<Span> results;
    for (auto it = resultWord.globalMatch(folded); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        if (earlier.match(folded.left(m.capturedStart())).hasMatch())
            continue;
        results << Span{m.capturedStart(), m.capturedEnd()};
    }
    // Dates in columns: the newest one is the result.
    QList<std::pair<QString, Span>> dates;
    QString rest = folded;
    for (auto it = datePattern().globalMatch(folded); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        rest.replace(m.capturedStart(), m.capturedLength(), QString(m.capturedLength(), ' '));
        if (!m.captured(0).contains(':'))
            dates << std::pair{m.captured(0), Span{m.capturedStart(), m.capturedEnd()}};
    }
    // Units in the column names, as "(%)" or "(x10^3/cmm)".
    static const QRegularExpression unitCell(QStringLiteral("\\(([^()\\s]*[/%][^()\\s]*)\\)|(?<=\\s)(%|\\S+/\\S+)(?=\\s|$)"));
    QList<std::pair<Span, QString>> units;
    for (auto it = cells.globalMatch(folded); it.hasNext();) {
        const QRegularExpressionMatch cell = it.next();
        const QString text = " " + cell.captured(0) + " ";
        if (const QRegularExpressionMatch u = unitCell.match(text); u.hasMatch()) {
            const QString unit = u.captured(1).isEmpty() ? u.captured(2) : u.captured(1);
            units << std::pair{Span{cell.capturedStart(), cell.capturedEnd()}, unit};
            rest.replace(cell.capturedStart() + u.capturedStart() - 1, u.capturedLength(), QString(u.capturedLength(), ' '));
        }
    }
    // A header has no numbers of its own, beyond its dates and units.
    if (digit.match(rest).hasMatch())
        return std::nullopt;
    // The result column's name, in a row of column names or on a line of its
    // own above them ("Current Result and" over "Flag").
    static const QRegularExpression word(QStringLiteral("[\\p{L}]+"));
    int words = 0;
    for (auto it = word.globalMatch(rest); it.hasNext(); it.next())
        ++words;
    if (folded.contains(':'))
        return std::nullopt;
    if (!results.isEmpty() && (cellCount >= 3 || words <= 4))
        return Header{results, units};
    if (results.isEmpty() && cellCount >= 3 && !units.isEmpty() && dates.isEmpty())
        return Header{{}, units};
    // Dates over columns of results, with little else.
    if (dates.size() >= 2 && words <= 2) {
        // Day first, unless a date says the month comes first.
        bool monthFirst = false;
        for (const auto &date : std::as_const(dates)) {
            const QStringList parts = date.first.split(separator);
            if (parts.size() == 3 && parts[0].size() <= 2 && parts[1].toInt() > 12)
                monthFirst = true;
        }
        const auto newest = std::max_element(dates.cbegin(), dates.cend(), [&](const auto &a, const auto &b) {
            return dateKey(a.first, monthFirst) < dateKey(b.first, monthFirst);
        });
        return Header{{newest->second}, {}, int(dates.size()), int(newest - dates.cbegin())};
    }
    return std::nullopt;
}

// ---------------------------------------------------------------------------
// From tokens to results


Range rangeOf(const Token &t, bool perMicrolitre) {
    Range r;
    if (!t.lowText.isEmpty())
        r.low = parseCount(t.lowText, perMicrolitre);
    if (!t.highText.isEmpty())
        r.high = parseCount(t.highText, perMicrolitre);
    if (!std::isnan(r.low) && !std::isnan(r.high) && r.low > r.high)
        return {};
    return r;
}

// How far a value is from a range, on a log scale: 0 inside it.
double distance(double value, const Range &r) {
    if (r.isOpen() || value <= 0)
        return 0;
    if (!std::isnan(r.low) && r.low > 0 && value < r.low)
        return std::log(r.low / value);
    if (!std::isnan(r.high) && r.high > 0 && value > r.high)
        return std::log(value / r.high);
    return 0;
}

// How near a value is to the middle of a range, or to its one limit.
double closeness(double value, const Range &r) {
    if (value <= 0)
        return std::numeric_limits<double>::infinity();
    const bool low = !std::isnan(r.low) && r.low > 0, high = !std::isnan(r.high) && r.high > 0;
    const double middle = low && high ? std::sqrt(r.low * r.high) : low ? r.low : high ? r.high : value;
    return std::abs(std::log(value / middle));
}

struct Row {
    QList<Token> tokens;
    Header header;
    QList<const Marker *> candidates;
};

// The unit right after a number, past its flags.
int unitAfter(const QList<Token> &tokens, int i) {
    for (int j = i + 1; j < tokens.size(); ++j) {
        if (tokens[j].kind == Kind::Flag)
            continue;
        return tokens[j].kind == Kind::Unit ? j : -1;
    }
    return -1;
}

// A number's own unit: right after it, or named over its column.
std::optional<Token> ownUnit(const Row &row, int i) {
    if (const int j = unitAfter(row.tokens, i); j >= 0)
        return row.tokens[j];
    const Token &t = row.tokens[i];
    const double middle = (t.start + t.end) / 2.0;
    for (const auto &[span, text] : row.header.units) {
        if (middle < span.start - 2 || middle > span.end + 2)
            continue;
        Token unit = token(Kind::Unit, t.end, t.end);
        unit.unitText = text;
        if (const UnitMatch m = unitAt(text, 0, row.candidates); m.marker && m.end >= text.size() - 1) {
            unit.unitMarker = m.marker;
            unit.unit = m.unit;
        }
        return unit;
    }
    return std::nullopt;
}

// The number that is the result: under the result column when the table
// has one, else the first.
int pickValue(const Row &row) {
    QList<int> numbers;
    for (int i = 0; i < row.tokens.size(); ++i)
        if (row.tokens[i].kind == Kind::Number)
            numbers << i;
    if (numbers.isEmpty()) {
        // A result given as a bound, "<0.5" or ">90", with no other number.
        for (int i = 0; i < row.tokens.size(); ++i)
            if (row.tokens[i].comparator)
                return i;
        return -1;
    }
    // Results over time, one under each date: the newest date's, counted.
    if (row.header.dates >= 2 && numbers.size() == row.header.dates)
        return numbers[row.header.newest];
    // The number whose middle is nearest the result column's, within reach
    // of it; of tables side by side, the first column after the name.
    const qsizetype from = row.tokens.first().start;
    QList<Span> columns = row.header.results;
    std::sort(columns.begin(), columns.end(), [](const Span &a, const Span &b) { return a.start < b.start; });
    for (const Span &column : std::as_const(columns)) {
        if (column.end < from)
            continue;
        int best = -1;
        double bestGap = 0;
        for (const int i : numbers) {
            const Token &t = row.tokens[i];
            const double gap = std::abs((t.start + t.end) / 2.0 - (column.start + column.end) / 2.0);
            const double reach = std::max(8.0, (column.end - column.start) / 2.0 + 4);
            if (gap <= reach && (best < 0 || gap < bestGap)) {
                best = i;
                bestGap = gap;
            }
        }
        if (best >= 0)
            return best;
    }
    return numbers.first();
}

// The result at token `v`, judged against the ranges of the row that are
// its own.
std::optional<Reading> readingAt(const Row &row, int v, const Marker *named, const QString &shown) {
    const QList<Token> &tokens = row.tokens;
    const Token &value = tokens[v];

    // Its unit: its own, or else the row's unit no other number claims.
    std::optional<Token> own = ownUnit(row, v);
    int u = -1;
    if (!own) {
        int bestGap = 1 << 30;
        for (int j = 0; j < tokens.size(); ++j) {
            if (tokens[j].kind != Kind::Unit)
                continue;
            bool claimed = false;
            for (int k = j - 1; k >= 0; --k) {
                if (tokens[k].kind == Kind::Flag)
                    continue;
                claimed = tokens[k].kind == Kind::Number && k != v;
                break;
            }
            if (claimed)
                continue;
            const int gap = std::abs(j - v) + (j < v ? 1 : 0);
            if (gap < bestGap) {
                bestGap = gap;
                u = j;
            }
        }
    }
    if (!own && u >= 0)
        own = tokens[u];
    const Token *unit = own ? &*own : nullptr;
    const Marker *marker = unit && unit->unitMarker ? unit->unitMarker : named;

    Reading reading;
    reading.marker = marker->id;
    reading.unit = unit && unit->unitMarker ? unit->unit : -1;
    const bool perMicrolitre = countsPerMicrolitre(marker, reading.unit);
    reading.value = parseCount(value.digits, perMicrolitre, &reading.decimals);
    if (std::isnan(reading.value))
        return std::nullopt;
    reading.qualifier = value.comparator ? value.qualifier : QString();
    if (unit)
        reading.unitText = unit->unitText.trimmed();
    if (reading.unit < 0 && reading.unitText.isEmpty()) {
        reading.unit = plausibleUnit(*marker, reading.value);
        reading.unitAssumed = reading.unit >= 0 && !marker->units[reading.unit].keys.contains(QString());
    }

    // The row's other results given with a unit of their own: the same
    // result in a second unit, or its sibling (a percentage beside a count).
    QList<std::pair<int, double>> others;
    for (int i = 0; i < tokens.size(); ++i) {
        if (i == v || tokens[i].kind != Kind::Number)
            continue;
        const std::optional<Token> other = ownUnit(row, i);
        if (!other || (unit && other->unitText.trimmed() == unit->unitText.trimmed()))
            continue;
        const bool count = other->unitMarker && countsPerMicrolitre(other->unitMarker, other->unit);
        others << std::pair{i, parseCount(tokens[i].digits, count)};
    }

    auto mine = [&](int r) {
        const Token &t = tokens[r];
        if (t.interpretive || r == v)
            return false;
        const Range range = rangeOf(t, perMicrolitre);
        if (range.isOpen())
            return false;
        // A range followed by a unit is that unit's.
        if (r + 1 < tokens.size() && tokens[r + 1].kind == Kind::Unit && unit && !others.isEmpty())
            return tokens[r + 1].unitText.trimmed() == unit->unitText.trimmed();
        const double own = distance(reading.value, range);
        if (own > std::log(20.0))
            return false;
        // In a row with results in two units, the range after each is its own.
        bool between = false;
        double nearest = std::numeric_limits<double>::infinity();
        double nearestValue = 0;
        for (const auto &[i, otherValue] : others) {
            if ((v < i && i < r) || (r < i && i < v))
                between = true;
            if (const double d = distance(otherValue, rangeOf(t, false)); d < nearest) {
                nearest = d;
                nearestValue = otherValue;
            }
        }
        // The range is the result's printed before it, unless it plainly
        // fits another better; where both fit about as well, the one it's
        // nearer the middle of.
        if (!between)
            return !(nearest + 0.5 < own);
        if (own + 0.5 < nearest)
            return true;
        return own < nearest + 0.5 && closeness(reading.value, range) < closeness(nearestValue, rangeOf(t, false));
    };

    // The range after the result, or before it where the table puts the
    // range first.
    int chosen = -1;
    for (int r = v + 1; r < tokens.size() && chosen < 0; ++r)
        if (tokens[r].kind == Kind::Range && tokens[r].sex == Sex::Any && mine(r))
            chosen = r;
    for (int r = v - 1; r >= 0 && chosen < 0; --r)
        if (tokens[r].kind == Kind::Range && tokens[r].sex == Sex::Any && mine(r))
            chosen = r;
    if (chosen >= 0)
        reading.lab = rangeOf(tokens[chosen], perMicrolitre);
    for (int r = 0; r < tokens.size(); ++r) {
        if (tokens[r].kind != Kind::Range || tokens[r].sex == Sex::Any || !mine(r))
            continue;
        Range &bySex = tokens[r].sex == Sex::Female ? reading.labFemale : reading.labMale;
        if (bySex.isOpen())
            bySex = rangeOf(tokens[r], perMicrolitre);
    }
    reading.line = shown.simplified();
    return reading;
}

// The results in one row of a table, from just after the test's name.
QList<Reading> readRow(const QString &line, const QString &folded, qsizetype from, qsizetype to, const Marker *named,
                       const Header &header, const QString &shown) {
    // The marker, and its sibling counted the other way (neutrophils as a
    // count or a percentage), which the unit decides between.
    QList<const Marker *> candidates{named};
    QString base = named->id;
    if (base.endsWith("_pct"))
        base.chop(4);
    for (const QString &id : {base, base + "_pct"})
        if (const Marker *m = Markers::find(id); m && m != named)
            candidates << m;

    const Row row{tokenize(line, folded, from, to, candidates), header, candidates};
    // Prose that mentions a test, not a row of results.
    int words = 0;
    for (const Token &t : row.tokens) {
        if (t.kind == Kind::Number || t.kind == Kind::Range || t.kind == Kind::Unit)
            break;
        if (t.kind == Kind::Word && t.end - t.start > 2)
            ++words;
    }
    if (words >= 4)
        return {};
    // A number among words with no unit or range at all: a comment
    // ("Repeat folate in 4 weeks").
    int allWords = 0;
    bool measured = false;
    for (const Token &t : row.tokens) {
        allWords += t.kind == Kind::Word && t.end - t.start > 2;
        measured = measured || t.kind == Kind::Unit || t.kind == Kind::Range;
    }
    if (allWords >= 4 && !measured)
        return {};

    const int v = pickValue(row);
    if (v < 0)
        return {};
    const std::optional<Reading> first = readingAt(row, v, named, shown);
    if (!first)
        return {};
    QList<Reading> readings{*first};
    // The sibling in the same row, as French and Brazilian labs print a
    // percentage and a count side by side.
    for (int i = 0; i < row.tokens.size(); ++i) {
        if (i == v || row.tokens[i].kind != Kind::Number)
            continue;
        const std::optional<Token> unit = ownUnit(row, i);
        if (!unit || !unit->unitMarker || unit->unitMarker->id == first->marker)
            continue;
        if (const std::optional<Reading> sibling = readingAt(row, i, unit->unitMarker, shown); sibling) {
            readings << *sibling;
            break;
        }
    }
    return readings;
}

// Where a test's name is in a stretch of the line, if it names one.
Match markerIn(const QString &folded, qsizetype from, qsizetype to) {
    Match m = findMarker(folded.mid(from, to - from));
    if (m.marker)
        m.start += from;
    return m;
}

// Two tables side by side, as Chinese reports print them: the stretches of
// the line that start where another test's name does, after a result.
QList<std::pair<qsizetype, qsizetype>> segments(const QString &folded) {
    QList<std::pair<qsizetype, qsizetype>> out;
    static const QRegularExpression gap(QStringLiteral("\\s{3,}(?:\\d{1,3}\\s+)?"));
    static const QRegularExpression result(QStringLiteral("\\d[\\d.,]*\\s*\\S*\\s+\\S"));
    qsizetype start = 0;
    for (auto it = gap.globalMatch(folded); it.hasNext();) {
        const QRegularExpressionMatch g = it.next();
        const qsizetype cell = g.capturedEnd();
        if (cell >= folded.size() || g.capturedStart() <= start)
            continue;
        // A name in the cell that starts there.
        qsizetype cellEnd = folded.indexOf("  ", cell);
        if (cellEnd < 0)
            cellEnd = folded.size();
        const Match m = markerIn(folded, cell, cellEnd);
        // A numbered row of the next table starts there, whether or not
        // Hemo knows its test.
        static const QRegularExpression numbered(QStringLiteral("\\s\\d{1,3}\\s+$"));
        // A name: a word of letters, not a unit or a flag, and a result after it.
        static const QRegularExpression name(QStringLiteral("^\\p{L}{3,}(?=[\\s(]|$)[^\\d]*\\d"));
        const bool namedRow = numbered.match(g.captured(0)).hasMatch() && name.match(folded.mid(cell)).hasMatch()
                              && !flagPattern().match(folded, cell, QRegularExpression::NormalMatch,
                                                      QRegularExpression::AnchorAtOffsetMatchOption).hasMatch();
        if (!m.marker && !namedRow)
            continue;
        // The stretch before must hold a name and a result after it, whether
        // or not Hemo knows its test (a ratio, say).
        const Match own = markerIn(folded, start, g.capturedStart());
        static const QRegularExpression letter(QStringLiteral("\\p{L}"));
        const qsizetype nameEnd = own.marker ? own.start + own.length
                                             : std::max<qsizetype>(start, folded.lastIndexOf(letter, g.capturedStart()));
        if (!own.marker && folded.indexOf(letter, start) >= g.capturedStart())
            continue;
        if (!result.match(folded.mid(nameEnd, g.capturedStart() - nameEnd)).hasMatch()
            && !result.match(folded.mid(start, g.capturedStart() - start) + " x").hasMatch())
            continue;
        out << std::pair{start, g.capturedStart()};
        start = cell;
    }
    out << std::pair{start, folded.size()};
    return out;
}

// Ranges a line gives by sex or as "Normal:", for the result just above it.
void addContinuedRanges(Reading *reading, const QString &line, const QString &folded) {
    const Marker *marker = Markers::find(reading->marker);
    if (!marker)
        return;
    const QList<Token> tokens = tokenize(line, folded, 0, folded.size(), {marker});
    const bool perMicrolitre = countsPerMicrolitre(marker, reading->unit);
    for (const Token &t : tokens) {
        if (t.kind == Kind::Number)
            return;
        if (t.kind != Kind::Range || t.interpretive || !t.labelled)
            continue;
        const Range range = rangeOf(t, perMicrolitre);
        if (range.isOpen() || distance(reading->value, range) > std::log(20.0))
            continue;
        Range &target = t.sex == Sex::Female ? reading->labFemale : t.sex == Sex::Male ? reading->labMale : reading->lab;
        if (target.isOpen())
            target = range;
    }
}

// Labels that put a result on a line of its own, under its test's heading.
const QRegularExpression &resultLabel() {
    static const QRegularExpression pattern(QStringLiteral(
        "^\\s*(results?|resultado|resultat|risultato|ergebnis|wynik|uitslag|sonuc|valor|value|wert|"
        "результат|结果|結果|결과|"
        "النتيجة)\\s*:"));
    return pattern;
}

// A result with its unit beats one without, as a test's heading line
// ("Glukoza ICD-9: L43") does to the row under it.
bool better(const Reading &a, const Reading &b) {
    return (a.unit >= 0 || !a.unitText.isEmpty()) && b.unit < 0 && b.unitText.isEmpty() && b.lab.isOpen();
}

} // namespace

namespace Reports {

QList<Reading> parse(const QString &text) {
    QList<Reading> readings;
    QHash<QString, int> seen;
    static const QRegularExpression newline("\r\n|\n|\r");
    static const QRegularExpression ratio("\\b(ratio|quotient|verhaltnis|rapport|indice aterogenico)\\b");
    static const QRegularExpression ionized("ioni[sz]|jonis|ионизир|іонізов|ιονισμ");

    Header header;
    const Marker *pending = nullptr; // a test named on a line with no result yet
    int pendingLines = 0;
    int last = -1;                   // the result read just above
    int lastLines = 0;

    auto add = [&](const Reading &reading) {
        if (const auto it = seen.constFind(reading.marker); it != seen.constEnd()) {
            if (!better(reading, readings[*it]))
                return false;
            readings[*it] = reading;
            return true;
        }
        seen.insert(reading.marker, int(readings.size()));
        readings << reading;
        return true;
    };
    // Takes a row's results; the ranges on the lines below are for the
    // first of them, if it was taken.
    auto added = [&](const QList<Reading> &row, int lines) {
        bool first = true;
        for (const Reading &r : row) {
            if (add(r) && first) {
                last = seen.value(r.marker);
                lastLines = lines;
            } else if (first) {
                last = -1;
            }
            first = false;
        }
        if (!row.isEmpty())
            pending = nullptr;
        return !row.isEmpty();
    };

    for (const QString &raw : text.split(newline)) {
        const QString line = cleanLine(raw);
        if (line.trimmed().isEmpty())
            continue;
        const QString folded = Markers::foldText(line);
        --pendingLines;
        --lastLines;
        if (const std::optional<Header> next = headerColumns(folded); next && !findMarker(folded).marker) {
            header = *next;
            continue;
        }

        bool named = false;
        bool found = false;
        for (const auto &[from, to] : segments(folded)) {
            const Match match = markerIn(folded, from, to);
            if (!match.marker)
                continue;
            const QString stretch = folded.mid(from, to - from);
            if (match.marker->id != "inr" && ratio.match(stretch).hasMatch())
                continue;
            // Ionized calcium is a different test from total calcium, with
            // its own range, though its name contains the other's.
            if (match.marker->id == "calcium" && ionized.match(stretch).hasMatch())
                continue;
            named = true;
            if (added(readRow(line, folded, match.start + match.length, to, match.marker, header, line), 3)) {
                found = true;
            } else {
                pending = match.marker;
                pendingLines = 4;
            }
        }
        if (found)
            continue;

        // Right-to-left reports laid out value first.
        if (const QString reordered = nameFirst(line); !reordered.isEmpty()) {
            const QString f = Markers::foldText(reordered);
            if (const Match match = findMarker(f); match.marker
                && added(readRow(reordered, f, match.start + match.length, f.size(), match.marker, {}, line), 3))
                continue;
        }
        if (named)
            continue;

        // A result on a line of its own, under its test's heading.
        if (pending && pendingLines > 0) {
            if (const QRegularExpressionMatch m = resultLabel().match(folded);
                m.hasMatch() && added(readRow(line, folded, m.capturedEnd(), folded.size(), pending, {}, line), 6))
                continue;
        }
        // Ranges for women and men, or the reference, on the lines below.
        if (last >= 0 && lastLines > 0)
            addContinuedRanges(&readings[last], line, folded);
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

    // The lab's range for this sex, where it gives one; for any adult, the
    // span of both.
    Range lab = reading.lab;
    const bool female = !reading.labFemale.isOpen(), male = !reading.labMale.isOpen();
    if (sex == Sex::Female && female)
        lab = reading.labFemale;
    else if (sex == Sex::Male && male)
        lab = reading.labMale;
    else if (lab.isOpen() && female && male)
        lab = {std::fmin(reading.labFemale.low, reading.labMale.low), std::fmax(reading.labFemale.high, reading.labMale.high)};
    else if (lab.isOpen())
        lab = female ? reading.labFemale : reading.labMale;

    if (!lab.isOpen()) {
        e.range = {convert(*marker, reading.unit, target, lab.low), convert(*marker, reading.unit, target, lab.high)};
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
