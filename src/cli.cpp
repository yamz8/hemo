#include "cli.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <cmath>

#include "markers.h"
#include "reading.h"
#include "reportfile.h"

namespace {

const char *Usage = R"(Usage:
  hemo [report]                    Open the window, with a report if given
  hemo open [report]               The same
  hemo read <report> [--json] [--units reported|si|conventional] [--ranges any|female|male]
                                   Read a PDF or text lab report and judge each result
                                   against the lab's range, or a typical adult one
  hemo markers [--json]            The tests Hemo knows, with units and typical ranges
  hemo --help | --version

Commands exit 0 on success and 1 on failure, with errors on stderr.
Hemo explains results in general terms; it is not medical advice.
)";

QTextStream &out() {
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err() {
    static QTextStream stream(stderr);
    return stream;
}

int fail(const QString &message, bool json) {
    if (json)
        err() << QJsonDocument(QJsonObject{{"error", message}}).toJson(QJsonDocument::Compact) << Qt::endl;
    else
        err() << "hemo: " << message << Qt::endl;
    return 1;
}

bool takeFlag(QStringList &args, const QString &name) {
    return args.removeAll(name) > 0;
}

QString option(QStringList &args, const QString &name, bool *missing) {
    const int i = args.indexOf(name);
    if (i < 0)
        return {};
    if (i + 1 >= args.size()) {
        *missing = true;
        args.removeAt(i);
        return {};
    }
    const QString value = args[i + 1];
    args.remove(i, 2);
    return value;
}

QJsonValue number(double value) {
    return std::isnan(value) ? QJsonValue() : QJsonValue(value);
}

const char *statusKey(Status status) {
    switch (status) {
    case Status::Low: return "low";
    case Status::Normal: return "normal";
    case Status::High: return "high";
    case Status::Unknown: break;
    }
    return "unknown";
}

int read(QStringList args) {
    const bool json = takeFlag(args, "--json");
    bool missing = false;
    const QString units = option(args, "--units", &missing);
    const QString ranges = option(args, "--ranges", &missing);
    if (missing)
        return fail("--units and --ranges each need a value", json);
    const QStringList systems{"reported", "si", "conventional"}, sexes{"any", "female", "male"};
    if (!units.isEmpty() && !systems.contains(units))
        return fail("--units is reported, si, or conventional", json);
    if (!ranges.isEmpty() && !sexes.contains(ranges))
        return fail("--ranges is any, female, or male", json);
    if (args.size() != 1)
        return fail("read takes one report", json);

    QString error;
    const QString text = ReportFile::readTextBlocking(args.first(), &error);
    if (!error.isEmpty())
        return fail(error, json);
    const QList<Reading> readings = Reports::parse(text);
    if (readings.isEmpty())
        return fail("no blood test results were found", json);

    const UnitSystem system = UnitSystem(std::max<qsizetype>(0, systems.indexOf(units)));
    const Sex sex = Sex(std::max<qsizetype>(0, sexes.indexOf(ranges)));
    QJsonArray results;
    for (const Reading &reading : readings) {
        const Evaluation e = Reports::evaluate(reading, system, sex);
        const QString name = MarkerTexts::text(reading.marker).name;
        if (json) {
            results.append(QJsonObject{
                {"marker", reading.marker},
                {"name", name},
                {"value", e.value},
                {"qualifier", reading.qualifier},
                {"unit", e.unitText},
                {"unitAssumed", reading.unitAssumed},
                {"status", statusKey(e.status)},
                {"range", QJsonObject{{"low", number(e.range.low)}, {"high", number(e.range.high)},
                                      {"from", e.range.isOpen() ? "none" : e.rangeFromLab ? "lab" : "typical"}}},
                {"line", reading.line},
            });
        } else {
            out() << name << ": " << e.valueText << (e.unitText.isEmpty() ? "" : " ") << e.unitText << " — "
                  << ReportTexts::status(e.status);
            if (!e.rangeText.isEmpty())
                out() << " (" << e.rangeText << (e.rangeFromLab ? ", lab" : ", typical") << ")";
            out() << Qt::endl;
        }
    }
    if (json)
        out() << QJsonDocument(QJsonObject{{"results", results}}).toJson(QJsonDocument::Indented);
    return 0;
}

int markers(QStringList args) {
    const bool json = takeFlag(args, "--json");
    if (!args.isEmpty())
        return fail("markers takes no arguments but --json", json);
    QJsonArray list;
    for (const Marker &marker : Markers::all()) {
        const Unit &base = marker.units.first();
        if (json) {
            QJsonArray units;
            for (const Unit &unit : marker.units)
                units.append(QJsonObject{{"label", unit.label}, {"toBase", unit.factor}, {"offset", unit.offset}});
            auto range = [](const Range &r) { return QJsonObject{{"low", number(r.low)}, {"high", number(r.high)}}; };
            list.append(QJsonObject{{"id", marker.id},
                                    {"name", MarkerTexts::text(marker.id).name},
                                    {"category", marker.category},
                                    {"units", units},
                                    {"typical", QJsonObject{{"any", range(marker.any)},
                                                            {"female", range(marker.female)},
                                                            {"male", range(marker.male)}}}});
        } else {
            out() << marker.id << "\t" << MarkerTexts::text(marker.id).name << "\t"
                  << ReportTexts::rangeText(marker.any, base.label, -1) << Qt::endl;
        }
    }
    if (json)
        out() << QJsonDocument(list).toJson(QJsonDocument::Indented);
    return 0;
}

} // namespace

bool isCommand(int argc, char *argv[]) {
    if (argc < 2)
        return false;
    const QByteArray first = argv[1];
    return first == "read" || first == "markers" || first == "help" || first == "--help" || first == "-h"
           || first == "--version";
}

int runCli(const QStringList &arguments, QStringList &open) {
    QStringList args = arguments.mid(1);
    if (args.isEmpty())
        return -1;
    const QString command = args.takeFirst();
    if (command == "--help" || command == "-h" || command == "help") {
        out() << Usage;
        return 0;
    }
    if (command == "--version") {
        out() << "hemo " << QCoreApplication::applicationVersion() << Qt::endl;
        return 0;
    }
    if (command == "read")
        return read(args);
    if (command == "markers")
        return markers(args);
    if (command == "open") {
        open = args;
        return -1;
    }
    open = QStringList{command} + args;
    return -1;
}
