#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QtTest>

#include "backend.h"
#include "markers.h"
#include "reading.h"
#include "theme.h"
#include "translator.h"
#include "reportfile.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// A made-up report, laid out as pdftotext -layout prints a US lab's.
const char *UsReport = R"(Sample Laboratory                         Patient: Test Person
Collected: 2026-03-14 08:12               DOB: 1980-01-01

Test                        Result   Flag   Units          Reference Interval
Hemoglobin                   13.5           g/dL           13.0-17.7
Hematocrit                   41.2           %              37.5-51.0
WBC                           6.8           x10E3/uL       3.4-10.8
Platelets                     250           x10E3/uL       150-450
Neutrophils                    55           %              Not Estab.
Neutrophils (Absolute)        3.7           x10E3/uL       1.4-7.0
Glucose                       105    H      mg/dL          70-99
Hemoglobin A1c                5.9    H      %              4.8-5.6
Cholesterol, Total            212    H      mg/dL          100-199
HDL Cholesterol                52           mg/dL          >39
LDL Chol Calc (NIH)           138    H      mg/dL          0-99
Chol/HDL Ratio                4.1           ratio          0.0-5.0
TSH                         2.110           uIU/mL         0.450-4.500
Vitamin D, 25-Hydroxy        22.4    L      ng/mL          30.0-100.0
ALT (SGPT)                     25           IU/L           0-44
eGFR                          >90           mL/min/1.73    >59
C-Reactive Protein, Cardiac  <0.3           mg/L           0.0-3.0
)";

// A made-up German report, with decimal commas.
const char *GermanReport = R"(Laborbefund
Hämoglobin        13,8   g/dl      12,0 - 16,0
Leukozyten         7,2   /nl        4,0 - 10,0
Kreatinin          0,9   mg/dl      0,5 - 1,0
Cholesterin        245 + mg/dl      < 200
Ferritin            12 - ng/ml       15 - 150
Natrium            139   mmol/l     135 - 145
)";

const Reading *findReading(const QList<Reading> &readings, const QString &marker) {
    for (const Reading &r : readings)
        if (r.marker == marker)
            return &r;
    return nullptr;
}

Status statusOf(const QList<Reading> &readings, const QString &marker, Sex sex = Sex::Any) {
    const Reading *r = findReading(readings, marker);
    return r ? Reports::evaluate(*r, UnitSystem::Reported, sex).status : Status::Unknown;
}

// The smallest PDF with one line of text per entry, so reading a PDF is tested
// without a PDF library.
QByteArray makePdf(const QStringList &lines) {
    QByteArray stream = "BT /F1 10 Tf 12 TL 40 760 Td\n";
    for (const QString &line : lines)
        stream += "(" + line.toLatin1() + ") Tj T*\n";
    stream += "ET";
    const QList<QByteArray> objects{
        "<< /Type /Catalog /Pages 2 0 R >>",
        "<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
        "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 4 0 R "
        "/Resources << /Font << /F1 5 0 R >> >> >>",
        "<< /Length " + QByteArray::number(stream.size()) + " >>\nstream\n" + stream + "\nendstream",
        "<< /Type /Font /Subtype /Type1 /BaseFont /Courier >>",
    };
    QByteArray pdf = "%PDF-1.4\n";
    QList<qsizetype> offsets;
    for (int i = 0; i < objects.size(); ++i) {
        offsets << pdf.size();
        pdf += QByteArray::number(i + 1) + " 0 obj\n" + objects[i] + "\nendobj\n";
    }
    const qsizetype xref = pdf.size();
    pdf += "xref\n0 " + QByteArray::number(objects.size() + 1) + "\n0000000000 65535 f \n";
    for (const qsizetype offset : offsets)
        pdf += QByteArray::number(offset).rightJustified(10, '0') + " 00000 n \n";
    pdf += "trailer\n<< /Size " + QByteArray::number(objects.size() + 1) + " /Root 1 0 R >>\nstartxref\n"
           + QByteArray::number(xref) + "\n%%EOF\n";
    return pdf;
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class HemoTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void readsAUsReport() {
        const QList<Reading> readings = Reports::parse(UsReport);
        QStringList found;
        for (const Reading &r : readings)
            found << r.marker;
        QCOMPARE(found, (QStringList{"hemoglobin", "hematocrit", "wbc", "platelets", "neutrophils_pct", "neutrophils",
                                     "glucose", "hba1c", "cholesterol", "hdl", "ldl", "tsh", "vitamin_d", "alt", "egfr",
                                     "crp"}));

        const Reading *hb = findReading(readings, "hemoglobin");
        QCOMPARE(hb->value, 13.5);
        QCOMPARE(hb->unitText, QString("g/dL"));
        QCOMPARE(hb->lab.low, 13.0);
        QCOMPARE(hb->lab.high, 17.7);
        QVERIFY(!hb->unitAssumed);

        QCOMPARE(statusOf(readings, "hemoglobin"), Status::Normal);
        QCOMPARE(statusOf(readings, "glucose"), Status::High);
        QCOMPARE(statusOf(readings, "hba1c"), Status::High);
        QCOMPARE(statusOf(readings, "ldl"), Status::High);
        QCOMPARE(statusOf(readings, "hdl"), Status::Normal);
        QCOMPARE(statusOf(readings, "vitamin_d"), Status::Low);
        QCOMPARE(statusOf(readings, "tsh"), Status::Normal);
        // Bounds: more than 90 against at least 59, less than 0.3 against up to 3.
        QCOMPARE(statusOf(readings, "egfr"), Status::Normal);
        QCOMPARE(statusOf(readings, "crp"), Status::Normal);
        QCOMPARE(findReading(readings, "crp")->qualifier, QString("<"));
        // A percentage with no lab range falls back to the typical one.
        QCOMPARE(statusOf(readings, "neutrophils_pct"), Status::Normal);
        QCOMPARE(findReading(readings, "wbc")->value, 6.8);
        QCOMPARE(findReading(readings, "tsh")->decimals, 3);
    }

    void readsAGermanReport() {
        const QList<Reading> readings = Reports::parse(GermanReport);
        QCOMPARE(readings.size(), 6);
        QCOMPARE(findReading(readings, "hemoglobin")->value, 13.8);
        QCOMPARE(findReading(readings, "hemoglobin")->lab.low, 12.0);
        QCOMPARE(findReading(readings, "wbc")->unitText, QString("/nl"));
        QCOMPARE(statusOf(readings, "creatinine"), Status::Normal);
        QCOMPARE(statusOf(readings, "cholesterol"), Status::High);
        QCOMPARE(statusOf(readings, "ferritin"), Status::Low);
        QCOMPARE(statusOf(readings, "sodium"), Status::Normal);
    }

    void readsOtherLanguagesAndLayouts() {
        // French glucose in g/L, a Spanish range with "a", a Russian name,
        // and the unit printed before the value.
        const QList<Reading> readings = Reports::parse(
            "Glycémie à jeun : 0,95 g/L (0,70-1,10)\n"
            "Hemoglobina 11,2 g/dL 12 a 16\n"
            "Холестерин 6,4 ммоль/л 0 - 5,2\n"
            "Potassium (mmol/L) 4.1 3.5-5.1\n");
        QCOMPARE(readings.size(), 4);
        const Reading *glucose = findReading(readings, "glucose");
        QCOMPARE(glucose->value, 0.95);
        QCOMPARE(Reports::evaluate(*glucose, UnitSystem::SI, Sex::Any).status, Status::Normal);
        QVERIFY(qAbs(Reports::evaluate(*glucose, UnitSystem::SI, Sex::Any).value - 5.27) < 0.01);
        QCOMPARE(statusOf(readings, "hemoglobin"), Status::Low);
        QCOMPARE(findReading(readings, "potassium")->value, 4.1);
        QCOMPARE(statusOf(readings, "cholesterol"), Status::High);
    }

    void readsARightToLeftReport() {
        // A Hebrew lab's table as pdftotext lays it out: value, unit, then
        // the name, each run wrapped in direction marks. Made-up values.
        const QString rle(QChar(0x202B)), lre(QChar(0x202A)), pdf(QChar(0x202C));
        auto row = [&](const QString &value, const QString &name) {
            return "                " + rle + lre + value + pdf + pdf + "   " + rle + lre + name + pdf + pdf + "\n";
        };
        const QList<Reading> readings = Reports::parse(
            rle + QString::fromUtf8("תאריך הבדיקה ") + lre + "01.02.2026 08:00" + pdf + pdf + "\n"
            + row("5.1 K/ul", "WBC") + row("4.20 M/ul", "RBC") + row("10.9 g/dl", "HB") + row("38.0 %", "HCT")
            + row("62.0 %", "NEUT%") + row("1.3 %", "EOS %") + row("3.1 K/ul", "NEUT.abs")
            + row("1.6 K/ul", "LYMP.abs") + "                 0.0 K/ul   LUC abs\n"
            + "                         1.0   MICRO%/HYPO%\n" + row("410 K/ul", "PLT"));
        QCOMPARE(readings.size(), 9);
        QCOMPARE(findReading(readings, "wbc")->value, 5.1);
        QCOMPARE(findReading(readings, "rbc")->unitText, QString("M/ul"));
        QCOMPARE(statusOf(readings, "hemoglobin", Sex::Female), Status::Low);
        QCOMPARE(findReading(readings, "hematocrit")->value, 38.0);
        QCOMPARE(findReading(readings, "neutrophils_pct")->value, 62.0);
        QCOMPARE(findReading(readings, "eosinophils_pct")->value, 1.3);
        QCOMPARE(findReading(readings, "neutrophils")->value, 3.1);
        QCOMPARE(findReading(readings, "lymphocytes")->value, 1.6);
        QCOMPARE(statusOf(readings, "platelets"), Status::High);
        // The line shown is the report's own, without the marks.
        QVERIFY(findReading(readings, "wbc")->line.startsWith("5.1 K/ul"));
    }

    // Reports laid out as labs around the world print them, with made-up
    // results, as pdftotext reads them; each beside the results a perfect
    // reader would find. Results marked "known" are ones Hemo can't read yet.
    void readsLabLayoutsFromAroundTheWorld_data() {
        QTest::addColumn<QString>("name");
        const QDir folder(QFileInfo(QFINDTESTDATA("reports")).absoluteFilePath());
        const QStringList reports = folder.entryList({"*.txt"}, QDir::Files, QDir::Name);
        QVERIFY(reports.size() >= 20);
        for (const QString &report : reports)
            QTest::newRow(qPrintable(report)) << folder.filePath(QFileInfo(report).completeBaseName());
    }

    void readsLabLayoutsFromAroundTheWorld() {
        QFETCH(QString, name);
        QFile text(name + ".txt"), expected(name + ".json");
        QVERIFY(text.open(QIODevice::ReadOnly) && expected.open(QIODevice::ReadOnly));
        const QList<Reading> readings = Reports::parse(QString::fromUtf8(text.readAll()));
        const QJsonObject doc = QJsonDocument::fromJson(expected.readAll()).object();
        const QString sexName = doc["sex"].toString();
        const Sex sex = sexName == "female" ? Sex::Female : sexName == "male" ? Sex::Male : Sex::Any;

        auto same = [](double a, const QJsonValue &b) {
            if (b.isNull())
                return std::isnan(a);
            return !std::isnan(a) && qAbs(a - b.toDouble()) <= 1e-6 * qMax(1.0, qAbs(b.toDouble()));
        };
        QStringList wrong;
        QSet<QString> wanted;
        for (const QJsonValue &entry : doc["results"].toArray()) {
            const QJsonObject e = entry.toObject();
            const QString marker = e["marker"].toString();
            wanted << marker;
            if (e.contains("known"))
                continue;
            const Reading *r = findReading(readings, marker);
            if (!r) {
                wrong << marker + ": not read";
                continue;
            }
            if (!same(r->value, e["value"]))
                wrong << QString("%1: %2, not %3 (%4)").arg(marker).arg(r->value).arg(e["value"].toDouble()).arg(r->line);
            // The lab's own range, for the patient's sex where it gives one.
            Range lab = r->lab;
            if (sex == Sex::Female && !r->labFemale.isOpen())
                lab = r->labFemale;
            else if (sex == Sex::Male && !r->labMale.isOpen())
                lab = r->labMale;
            if (!same(lab.low, e["labLow"]) || !same(lab.high, e["labHigh"]))
                wrong << QString("%1: range %2-%3 (%4)").arg(marker).arg(lab.low).arg(lab.high).arg(r->line);
        }
        // Nothing read that isn't a result.
        for (const Reading &r : readings)
            if (!wanted.contains(r.marker))
                wrong << r.marker + ": not a result (" + r.line + ")";
        QVERIFY2(wrong.isEmpty(), qPrintable("\n" + wrong.join('\n')));
    }

    void skipsWhatIsNotAResult() {
        const QList<Reading> readings = Reports::parse(
            "Sample Laboratory, 12 Main Street\n"
            "Cholesterol/HDL ratio 3.2\n"
            "Fasting: yes\n"
            "Ordered: hemoglobin, glucose\n"
            "Note: values in mg/dL\n"
            "Calcium, ionized 1.21 mmol/L 1.15-1.33\n");
        QVERIFY2(readings.isEmpty(), qPrintable(readings.isEmpty() ? QString() : readings.first().marker));
    }

    void convertsUnits() {
        Reading glucose;
        glucose.marker = "glucose";
        glucose.value = 100;
        glucose.unit = Markers::find("glucose")->unitIndex("mg/dl");
        QVERIFY(glucose.unit >= 0);
        Evaluation e = Reports::evaluate(glucose, UnitSystem::SI, Sex::Any);
        QVERIFY(qAbs(e.value - 5.55) < 0.01);
        QCOMPARE(e.unitText, QString("mmol/L"));

        Reading a1c;
        a1c.marker = "hba1c";
        a1c.value = 48;
        a1c.unit = Markers::find("hba1c")->unitIndex("mmol/mol");
        e = Reports::evaluate(a1c, UnitSystem::Conventional, Sex::Any);
        QVERIFY(qAbs(e.value - 6.54) < 0.01);
        QCOMPARE(e.status, Status::High);

        Reading creatinine;
        creatinine.marker = "creatinine";
        creatinine.value = 1.0;
        creatinine.unit = Markers::find("creatinine")->unitIndex("mg/dl");
        e = Reports::evaluate(creatinine, UnitSystem::SI, Sex::Any);
        QVERIFY(qAbs(e.value - 88.42) < 0.01);

        QCOMPARE(Markers::foldText("Hämoglobin ÉRY Й"), QString("hamoglobin ery и"));
        // Hangul syllables and kana keep their letters.
        QCOMPARE(Markers::foldText("혈색소 グ"), QString("혈색소 グ"));
        QCOMPARE(Markers::normalizeUnit("x10E9 /L"), QString("10^9/l"));
        QCOMPARE(Markers::normalizeUnit("×10⁹/L"), QString("10^9/l"));
        QCOMPARE(Markers::normalizeUnit("µmol/L"), QString("umol/l"));
        QCOMPARE(Markers::normalizeUnit("mcg/dL"), QString("ug/dl"));
    }

    void typicalRangesFollowSex() {
        const QList<Reading> readings = Reports::parse("Hemoglobin 125 g/L\n");
        QCOMPARE(readings.size(), 1);
        QCOMPARE(statusOf(readings, "hemoglobin", Sex::Female), Status::Normal);
        QCOMPARE(statusOf(readings, "hemoglobin", Sex::Male), Status::Low);
        QCOMPARE(statusOf(readings, "hemoglobin", Sex::Any), Status::Normal);
    }

    void assumesAMissingUnitOnlyWhenClear() {
        // 13.5 is only plausible as g/dL; glucose 95 only as mg/dL.
        QList<Reading> readings = Reports::parse("Hemoglobin 13.5\nGlucose 95\nTSH 2.1\n");
        QCOMPARE(readings.size(), 3);
        const Marker *hb = Markers::find("hemoglobin");
        QCOMPARE(hb->units[findReading(readings, "hemoglobin")->unit].label, QString("g/dL"));
        QVERIFY(findReading(readings, "hemoglobin")->unitAssumed);
        QCOMPARE(Markers::find("glucose")->units[findReading(readings, "glucose")->unit].label, QString("mg/dL"));
        QCOMPARE(statusOf(readings, "glucose"), Status::Normal);

        // An unknown unit stays unknown, and is judged only by the lab's range.
        readings = Reports::parse("Hemoglobin 8.4 mval/l\nCalcium 9.9 furlongs 8.5-10.2\n");
        QCOMPARE(findReading(readings, "hemoglobin")->unit, -1);
        QCOMPARE(statusOf(readings, "hemoglobin"), Status::Unknown);
        QCOMPARE(statusOf(readings, "calcium"), Status::Normal);
    }

    void readsNumbersAsPeopleWriteThem() {
        double v = 0;
        int places = 0;
        QVERIFY(Reports::parseNumber("13,5", &v, &places));
        QCOMPARE(v, 13.5);
        QCOMPARE(places, 1);
        QVERIFY(Reports::parseNumber("1.234,5", &v));
        QCOMPARE(v, 1234.5);
        QVERIFY(Reports::parseNumber("1,234,567", &v));
        QCOMPARE(v, 1234567.0);
        QVERIFY(!Reports::parseNumber("1.2.3", &v));
        QVERIFY(!Reports::parseNumber("abc", &v));

        // Cells per microlitre with a thousands separator.
        const QList<Reading> readings = Reports::parse("WBC 6,500 /uL 4,000-11,000\n");
        QCOMPARE(readings.size(), 1);
        QCOMPARE(readings.first().value, 6500.0);
        const Evaluation e = Reports::evaluate(readings.first(), UnitSystem::SI, Sex::Any);
        QVERIFY(qAbs(e.value - 6.5) < 1e-9);
    }

    void everyMarkerIsComplete() {
        QStringList problems;
        QSet<QString> ids;
        for (const Marker &m : Markers::all()) {
            if (ids.contains(m.id))
                problems << m.id + ": listed twice";
            ids << m.id;
            const MarkerTexts::Text text = MarkerTexts::text(m.id);
            if (text.name == m.id || text.about.isEmpty() || text.high.isEmpty() || text.low.isEmpty())
                problems << m.id + ": needs its texts";
            if (!Markers::categories().contains(m.category))
                problems << m.id + ": unknown category " + m.category;
            if (MarkerTexts::category(m.category) == m.category)
                problems << m.category + ": needs a name";
            if (m.units.isEmpty() || m.si >= m.units.size() || m.conventional >= m.units.size())
                problems << m.id + ": units";
            if (m.aliases.isEmpty())
                problems << m.id + ": no names to find it by";
            if (m.any.isOpen())
                problems << m.id + ": no typical range";
        }
        // The alias catalogs name only markers that exist.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/aliases")).absoluteFilePath();
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << file.fileName() + ": not a JSON object, or empty";
            for (auto it = catalog.begin(); it != catalog.end(); ++it)
                if (!ids.contains(it.key()) || !it.value().isArray())
                    problems << file.fileName() + ": " + it.key();
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void backendEditsAndUndoes() {
        QTemporaryDir dir;
        Backend backend(nullptr, dir.filePath("settings.conf"));
        QSignalSpy loaded(&backend, &Backend::loaded);
        backend.loadText(GermanReport, "befund.txt");
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(backend.results().size(), 6);
        QCOMPARE(backend.source(), QString("befund.txt"));
        QVERIFY(!backend.modified());
        QCOMPARE(backend.highCount(), 1);
        QCOMPARE(backend.lowCount(), 1);

        // The list is grouped: the blood count comes first.
        QCOMPARE(backend.results().first().toMap().value("marker").toString(), QString("hemoglobin"));

        QVERIFY(!backend.addResult("tsh", "abc", 0, "", ""));
        QVERIFY(!backend.problem().isEmpty());
        QVERIFY(backend.addResult("tsh", "5,9", 0, "0.4", "4.0"));
        QVERIFY(backend.problem().isEmpty());
        QVERIFY(backend.modified());
        QCOMPARE(backend.highCount(), 2);

        int ferritin = -1;
        for (const QVariant &result : backend.results())
            if (result.toMap().value("marker") == "ferritin")
                ferritin = result.toMap().value("index").toInt();
        QCOMPARE(backend.readings().at(ferritin).marker, QString("ferritin"));
        QVERIFY(backend.updateResult(ferritin, "ferritin", "40", 0, "15", "150"));
        QCOMPARE(backend.lowCount(), 0);

        backend.undo();
        QCOMPARE(backend.lowCount(), 1);
        backend.undo();
        QCOMPARE(backend.results().size(), 6);
        QVERIFY(!backend.modified());
        backend.redo();
        QCOMPARE(backend.results().size(), 7);
        QVERIFY(backend.modified());

        // A new report replaces the results, and that can be undone too.
        backend.loadText("Glucose 5.0 mmol/L 3.9-5.6\n", "other.txt");
        QCOMPARE(backend.results().size(), 1);
        backend.undo();
        QCOMPARE(backend.results().size(), 7);

        // Nothing found keeps what's there and says so.
        backend.loadText("nothing here", "empty.txt");
        QCOMPARE(backend.results().size(), 7);
        QVERIFY(backend.problem().contains("empty.txt"));
    }

    void backendRemembersHowToShow() {
        QTemporaryDir dir;
        {
            Backend backend(nullptr, dir.filePath("settings.conf"));
            backend.loadText("Glucose 99 mg/dL\n", "a.txt");
            QCOMPARE(backend.results().first().toMap().value("unit").toString(), QString("mg/dL"));
            backend.setUnitSystem(int(UnitSystem::SI));
            QCOMPARE(backend.results().first().toMap().value("unit").toString(), QString("mmol/L"));
            QCOMPARE(backend.results().first().toMap().value("value").toString(), QLocale().toString(5.5, 'f', 1));
            backend.setSex(int(Sex::Female));
        }
        Backend again(nullptr, dir.filePath("settings.conf"));
        QCOMPARE(again.unitSystem(), int(UnitSystem::SI));
        QCOMPARE(again.sex(), int(Sex::Female));
    }

    void backendReadsFiles() {
        QTemporaryDir dir;
        Backend backend(nullptr, dir.filePath("settings.conf"));
        QVERIFY(write(dir.filePath("report.txt"), GermanReport));
        backend.load(QUrl::fromLocalFile(dir.filePath("report.txt")).toString());
        QCOMPARE(backend.results().size(), 6);

        backend.load(dir.filePath("missing.pdf"));
        QVERIFY(backend.problem().contains("missing.pdf"));

        // A PDF goes through pdftotext, without holding up the window.
        QVERIFY2(!ReportFile::pdfProgram().isEmpty(), "pdftotext (poppler) is needed to test reading PDFs");
        QVERIFY(write(dir.filePath("report.pdf"),
                      makePdf({"Hemoglobin       11.0   g/dL   12.0-16.0", "Platelets        210    10^9/L 150-400"})));
        backend.load(dir.filePath("report.pdf"));
        QVERIFY(backend.busy());
        QTRY_VERIFY(!backend.busy());
        QVERIFY2(backend.problem().isEmpty(), qPrintable(backend.problem()));
        QCOMPARE(backend.results().size(), 2);
        QCOMPARE(backend.source(), QString("report.pdf"));
        QCOMPARE(backend.lowCount(), 1);

        // A PDF with no text is most likely a scan.
        QVERIFY(write(dir.filePath("scan.pdf"), makePdf({})));
        backend.load(dir.filePath("scan.pdf"));
        QTRY_VERIFY(!backend.busy());
        QCOMPARE(backend.problem(), ReportFile::noTextInPdf());
        QCOMPARE(backend.results().size(), 2);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language, theme, and settings, so the test never depends on
        // the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(nullptr, dir.filePath("settings.conf"));

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // The open button reads on the accent: black on the fallback yellow.
        auto *open = window->findChild<QQuickItem *>("emptyOpen");
        QVERIFY(open && open->isVisible());
        QCOMPARE(open->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());

        backend.loadText(UsReport, "results.pdf");
        auto *name = window->findChild<QObject *>("detailName");
        auto *status = window->findChild<QObject *>("detailStatus");
        QTRY_COMPARE(name->property("text").toString(), QString("Hemoglobin"));
        QCOMPARE(status->property("text").toString(), QString("In range"));
        QCOMPARE(window->findChild<QObject *>("summary")->property("text").toString(),
                 QString("16 results, 5 out of range"));

        // Tiled narrow, the toolbar wraps rather than running past the edge,
        // and the list and the result stack.
        for (const int width : {1180, 664, 380}) {
            window->resize(width, 720);
            QTRY_COMPARE(window->width(), width);
            QTest::qWait(50);
            for (const char *child : {"openButton", "addButton", "units", "ranges"}) {
                auto *item = window->findChild<QQuickItem *>(child);
                QVERIFY(item);
                const QRectF box = item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
                QVERIFY2(box.left() >= 0 && box.right() <= width + 0.5,
                         qPrintable(QString("%1 at %2 wide: %3-%4").arg(child).arg(width).arg(box.left()).arg(box.right())));
            }
            QCOMPARE(window->property("stacked").toBool(), width < 600);
        }
        window->resize(1080, 720);

        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(name->property("text").toString(), QString("Hematocrit"));
        QTest::keyClick(window, Qt::Key_End);
        QCOMPARE(name->property("text").toString(), QString("C-reactive protein (CRP)"));
        QTest::keyClick(window, Qt::Key_K);
        QCOMPARE(name->property("text").toString(), QString("Vitamin D"));
        QCOMPARE(status->property("text").toString(), QString("Low"));

        // U switches units: vitamin D in SI is nmol/L.
        auto *value = window->findChild<QObject *>("detailValue");
        QCOMPARE(value->property("text").toString(), QString("22.4"));
        QTest::keyClick(window, Qt::Key_U);
        QCOMPARE(backend.unitSystem(), int(UnitSystem::SI));
        QCOMPARE(value->property("text").toString(), QString("55.9"));
        QTest::keyClick(window, Qt::Key_U);
        QTest::keyClick(window, Qt::Key_U);
        QCOMPARE(backend.unitSystem(), int(UnitSystem::Reported));

        // E edits the selected result; typing goes to the field, not the shortcuts.
        auto *editor = window->findChild<QObject *>("editor");
        QTest::keyClick(window, Qt::Key_E);
        QTRY_VERIFY(editor->property("opened").toBool());
        for (const char c : QByteArray("35"))
            QTest::keyClick(window, c);
        QCOMPARE(backend.unitSystem(), int(UnitSystem::Reported));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!editor->property("visible").toBool());
                QTRY_COMPARE(value->property("text").toString(), QString("35"));
        QCOMPARE(status->property("text").toString(), QString("In range"));
        QVERIFY(backend.modified());

        // Ctrl+Z takes the edit back.
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(value->property("text").toString(), QString("22.4"));
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(value->property("text").toString(), QString("35"));

        // A bad value says why, and keeps the dialog open.
        QTest::keyClick(window, Qt::Key_A);
        QTRY_VERIFY(editor->property("opened").toBool());
        auto *valueField = window->findChild<QQuickItem *>("valueField");
        valueField->forceActiveFocus();
        for (const char c : QByteArray("lots"))
            QTest::keyClick(window, c);
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(editor->property("opened").toBool());
        QVERIFY(!window->findChild<QObject *>("editorProblem")->property("text").toString().isEmpty());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!editor->property("visible").toBool());

        // Quitting with changes asks first, and Escape keeps them.
        auto *confirm = window->findChild<QObject *>("confirm");
        QTest::keyClick(window, Qt::Key_Q);
        QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QVERIFY(window->isVisible());

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(HemoTests)
#include "hemo_tests.moc"
