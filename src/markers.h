#pragma once

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <cmath>
#include <limits>

// What Hemo knows about each blood test: its units and how they convert, a
// typical adult range, and the names labs print it under, in many languages.
// The words a person reads (names, explanations) come from MarkerTexts, so
// they follow the Omarchy language.

constexpr double Open = std::numeric_limits<double>::quiet_NaN();

struct Range {
    double low = Open;
    double high = Open;
    bool isOpen() const { return std::isnan(low) && std::isnan(high); }
};

// A unit converts to its marker's base unit as base = value * factor + offset.
// keys are the unit as labs write it, normalized by normalizeUnit().
struct Unit {
    QString label;
    QStringList keys;
    double factor = 1;
    double offset = 0;

    double toBase(double value) const { return value * factor + offset; }
    double fromBase(double base) const { return (base - offset) / factor; }
};

struct Marker {
    QString id;
    QString category;
    QList<Unit> units;   // units[0] is the base unit
    int si = 0;          // index into units
    int conventional = 0;
    Range any, female, male;
    QStringList aliases; // folded with foldText()

    Range range(int sex) const { return sex == 1 ? female : sex == 2 ? male : any; }
    // The unit a reading is in, by its normalized key, or -1.
    int unitIndex(const QString &normalizedKey) const;
};

enum class Sex { Any = 0, Female = 1, Male = 2 };

namespace Markers {

const QList<Marker> &all();
const Marker *find(const QString &id);
// The categories in the order results are listed.
const QStringList &categories();

// Lowercase, without accents, one character for one, so a match in the
// folded text is at the same place in the original.
QString foldText(const QString &text);
// A unit as labs write it, in one spelling: "x10E9 /L" and "10^9/l" agree.
QString normalizeUnit(const QString &unit);

// Extra names from other languages, loaded from a catalog of aliases
// (":/aliases/<code>.json", marker id to names), so a report in any language
// is read whatever the window's language is.
void addAliases(const QString &markerId, const QStringList &aliases);
void loadAliasDirectory(const QString &directory);

} // namespace Markers

// The translated words for markers and categories, made when asked, so they
// follow a language switch.
class MarkerTexts {
    Q_DECLARE_TR_FUNCTIONS(MarkerTexts)

public:
    struct Text {
        QString name;
        QString about;
        QString high;
        QString low;
    };
    static Text text(const QString &id);
    static QString category(const QString &id);
};
