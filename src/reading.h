#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>

#include "markers.h"

// One result: a marker, its value as the lab wrote it, and the lab's own
// reference range when the report printed one.
struct Reading {
    QString marker;
    double value = 0;
    QString qualifier;   // "<" or ">" when the lab gave a bound, not a number
    int decimals = 0;    // as written, so the reported value shows as written
    int unit = -1;       // index into the marker's units, -1 when unknown
    bool unitAssumed = false;
    QString unitText;    // as written on the report
    Range lab;           // in the reported unit
    Range labFemale;     // where the lab gives women and men ranges of their own
    Range labMale;
    QString line;        // the report's line it came from
    bool manual = false;
};

// How results are shown.
enum class UnitSystem { Reported = 0, SI = 1, Conventional = 2 };
enum class Status { Unknown, Low, Normal, High };

// A reading as it is shown: converted, formatted, and judged against a range.
struct Evaluation {
    double value = 0;
    QString valueText;     // with the qualifier, in the default locale
    QString unitText;
    Range range;           // in the shown unit
    QString rangeText;
    bool rangeFromLab = false;
    Status status = Status::Unknown;
    double position = -1;  // where the value sits on a bar, 0 to 1, or -1
};

namespace Reports {

// Every result found in a report's text, in the order they appear. A marker
// found twice keeps its first result, unless that one had no unit and the
// later one does.
QList<Reading> parse(const QString &text);

// A number as people write it: "13.5", "13,5", "<0.5", "1,234" with a
// thousands separator when the unit counts cells per microlitre.
bool parseNumber(const QString &text, double *value, int *decimals = nullptr);

Evaluation evaluate(const Reading &reading, UnitSystem system, Sex sex);

// A number with about three significant digits, in the default locale.
QString formatNumber(double value, int decimals = -1);

} // namespace Reports

class ReportTexts {
    Q_DECLARE_TR_FUNCTIONS(ReportTexts)

public:
    static QString status(Status status);
    static QString rangeText(const Range &range, const QString &unit, int decimals);
};
