#include "backend.h"

#include <QClipboard>
#include <QCollator>
#include <QDir>
#include <QEventLoopLocker>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <memory>
#include <numeric>

#include "markers.h"
#include "reportfile.h"

namespace {

QString statusKey(Status status) {
    switch (status) {
    case Status::Low: return "low";
    case Status::Normal: return "normal";
    case Status::High: return "high";
    case Status::Unknown: break;
    }
    return "unknown";
}

QString localPath(const QString &pathOrUrl) {
    const QUrl url(pathOrUrl);
    if (url.isLocalFile())
        return url.toLocalFile();
    return pathOrUrl;
}

// A number someone typed, as the lab writes it ("13,5", "<0.5"); an empty
// text is no number, which a range bound may be.
bool typedNumber(const QString &text, double *value, QString *qualifier, int *decimals) {
    QString s = text.trimmed();
    if (qualifier) {
        qualifier->clear();
        if (s.startsWith('<') || s.startsWith('>')) {
            *qualifier = s.left(1);
            s = s.mid(1);
        }
    }
    return Reports::parseNumber(s, value, decimals);
}

} // namespace

Backend::Backend(FilePicker *picker, const QString &settingsPath, QObject *parent)
    : QObject(parent), m_picker(picker),
      m_settingsPath(!settingsPath.isEmpty()
                         ? settingsPath
                         : QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/hemo/settings.conf") {
    QSettings settings(m_settingsPath, QSettings::IniFormat);
    m_unitSystem = UnitSystem(std::clamp(settings.value("units", 0).toInt(), 0, 2));
    m_sex = Sex(std::clamp(settings.value("ranges", 0).toInt(), 0, 2));

    if (m_picker) {
        connect(m_picker, &FilePicker::selected, this, [this](FilePicker::Purpose, const QList<QUrl> &urls) {
            if (!urls.isEmpty())
                load(urls.first().toString());
        });
        connect(m_picker, &FilePicker::failed, this, &Backend::setProblem);
    }
    rebuildMarkers();
}

Backend::~Backend() {
    cancelProcess();
}

int Backend::lowCount() const {
    return int(std::count_if(m_results.begin(), m_results.end(),
                             [](const QVariant &r) { return r.toMap().value("status") == "low"; }));
}

int Backend::highCount() const {
    return int(std::count_if(m_results.begin(), m_results.end(),
                             [](const QVariant &r) { return r.toMap().value("status") == "high"; }));
}

QString Backend::source() const {
    if (m_readings.isEmpty())
        return {};
    return m_pasted ? tr("Pasted text") : m_source.isEmpty() ? tr("Added by hand") : m_source;
}

void Backend::setUnitSystem(int system) {
    const UnitSystem value = UnitSystem(std::clamp(system, 0, 2));
    if (value == m_unitSystem)
        return;
    m_unitSystem = value;
    saveSettings();
    emit settingsChanged();
    rebuild();
    rebuildMarkers();
}

void Backend::setSex(int sex) {
    const Sex value = Sex(std::clamp(sex, 0, 2));
    if (value == m_sex)
        return;
    m_sex = value;
    saveSettings();
    emit settingsChanged();
    rebuild();
}

void Backend::saveSettings() {
    QDir().mkpath(QFileInfo(m_settingsPath).absolutePath());
    QSettings settings(m_settingsPath, QSettings::IniFormat);
    settings.setValue("units", int(m_unitSystem));
    settings.setValue("ranges", int(m_sex));
}

void Backend::openReport() {
    if (m_picker)
        m_picker->choose(FilePicker::Purpose::OpenReport);
}

void Backend::cancelProcess() {
    if (!m_process)
        return;
    QProcess *process = m_process;
    m_process = nullptr;
    process->disconnect(this);
    process->kill();
    process->waitForFinished(1000);
    process->deleteLater();
    emit busyChanged();
}

void Backend::load(const QString &pathOrUrl) {
    const QString path = localPath(pathOrUrl);
    const QString name = QFileInfo(path).fileName();
    QString error;
    switch (ReportFile::kind(path)) {
    case ReportFile::Kind::Missing:
        setProblem(tr("%1 doesn't exist.").arg(path));
        return;
    case ReportFile::Kind::Image:
        setProblem(ReportFile::picture());
        return;
    case ReportFile::Kind::Text:
    case ReportFile::Kind::Other: {
        const QString text = ReportFile::readText(path, &error);
        if (!error.isEmpty()) {
            setProblem(error);
            return;
        }
        const QList<Reading> readings = Reports::parse(text);
        if (readings.isEmpty()) {
            setProblem(tr("No blood test results were found in %1.").arg(name));
            return;
        }
        setReadings(readings, name, name);
        return;
    }
    case ReportFile::Kind::Pdf:
        break;
    }

    const QString program = ReportFile::pdfProgram();
    if (program.isEmpty()) {
        setProblem(ReportFile::missingPdfTool());
        return;
    }
    cancelProcess();
    clearProblem();
    auto *process = new QProcess(this);
    m_process = process;
    // The app keeps running until the PDF is read, even if its window closes.
    auto locker = std::make_shared<QEventLoopLocker>();
    connect(process, &QProcess::finished, this, [this, process, name, locker](int code, QProcess::ExitStatus status) {
        if (process != m_process)
            return;
        m_process = nullptr;
        process->deleteLater();
        emit busyChanged();
        if (status != QProcess::NormalExit || code != 0) {
            const QString detail = QString::fromUtf8(process->readAllStandardError()).trimmed();
            setProblem(tr("Couldn't read the PDF: %1").arg(detail.isEmpty() ? process->errorString() : detail));
            return;
        }
        const QString text = QString::fromUtf8(process->readAllStandardOutput());
        if (text.trimmed().isEmpty()) {
            setProblem(ReportFile::noTextInPdf());
            return;
        }
        const QList<Reading> readings = Reports::parse(text);
        if (readings.isEmpty()) {
            setProblem(tr("No blood test results were found in %1.").arg(name));
            return;
        }
        setReadings(readings, name, name);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, locker](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || process != m_process)
            return;
        m_process = nullptr;
        process->deleteLater();
        emit busyChanged();
        setProblem(tr("Couldn't read the PDF: %1").arg(process->errorString()));
    });
    QTimer::singleShot(60000, process, [process] { process->kill(); });
    process->start(program, ReportFile::pdfArguments(path));
    emit busyChanged();
}

void Backend::loadText(const QString &text, const QString &sourceName) {
    const QList<Reading> readings = Reports::parse(text);
    if (readings.isEmpty()) {
        setProblem(sourceName.isEmpty() ? tr("No blood test results were found in the pasted text.")
                                        : tr("No blood test results were found in %1.").arg(sourceName));
        return;
    }
    setReadings(readings, sourceName, sourceName);
    m_pasted = sourceName.isEmpty();
    emit resultsChanged();
}

void Backend::pasteFromClipboard() {
    const QString text = QGuiApplication::clipboard()->text();
    if (text.trimmed().isEmpty()) {
        setProblem(tr("The clipboard has no text in it."));
        return;
    }
    loadText(text);
}

void Backend::clear() {
    cancelProcess();
    if (!m_readings.isEmpty())
        remember();
    m_readings.clear();
    m_source.clear();
    m_pasted = false;
    m_modified = false;
    rebuild();
}

void Backend::setReadings(const QList<Reading> &readings, const QString &source, const QString &) {
    if (!m_readings.isEmpty())
        remember();
    m_readings = readings;
    m_source = source;
    m_pasted = false;
    m_modified = false;
    clearProblem();
    rebuild();
    emit loaded();
}

bool Backend::makeReading(const QString &markerId, const QString &value, int unit, const QString &labLow,
                          const QString &labHigh, Reading *reading) {
    const Marker *marker = Markers::find(markerId);
    if (!marker) {
        setProblem(tr("Pick a test first."));
        return false;
    }
    Reading r;
    r.marker = marker->id;
    if (!typedNumber(value, &r.value, &r.qualifier, &r.decimals)) {
        setProblem(value.trimmed().isEmpty() ? tr("Type the result's value.") : tr("%1 isn't a number.").arg(value.trimmed()));
        return false;
    }
    r.unit = unit >= 0 && unit < marker->units.size() ? unit : 0;
    r.unitText = marker->units[r.unit].label;
    for (const auto &[text, bound] : {std::pair{labLow, &r.lab.low}, std::pair{labHigh, &r.lab.high}}) {
        if (text.trimmed().isEmpty())
            continue;
        if (!typedNumber(text, bound, nullptr, nullptr)) {
            setProblem(tr("%1 isn't a number.").arg(text.trimmed()));
            return false;
        }
    }
    if (!std::isnan(r.lab.low) && !std::isnan(r.lab.high) && r.lab.low > r.lab.high)
        std::swap(r.lab.low, r.lab.high);
    r.manual = true;
    *reading = r;
    return true;
}

bool Backend::addResult(const QString &markerId, const QString &value, int unit, const QString &labLow,
                        const QString &labHigh) {
    Reading reading;
    if (!makeReading(markerId, value, unit, labLow, labHigh, &reading))
        return false;
    // One result per test: adding one that's there replaces it.
    remember();
    const auto existing = std::find_if(m_readings.begin(), m_readings.end(),
                                       [&](const Reading &r) { return r.marker == reading.marker; });
    if (existing != m_readings.end())
        *existing = reading;
    else
        m_readings << reading;
    m_modified = true;
    clearProblem();
    rebuild();
    return true;
}

bool Backend::updateResult(int index, const QString &markerId, const QString &value, int unit, const QString &labLow,
                           const QString &labHigh) {
    if (index < 0 || index >= m_readings.size())
        return false;
    Reading reading;
    if (!makeReading(markerId, value, unit, labLow, labHigh, &reading))
        return false;
    reading.line = m_readings[index].line;
    remember();
    // Changed to a test that's already listed: that one goes.
    for (int i = 0; i < m_readings.size(); ++i)
        if (i != index && m_readings[i].marker == reading.marker) {
            m_readings.removeAt(i);
            if (i < index)
                --index;
            break;
        }
    m_readings[index] = reading;
    m_modified = true;
    clearProblem();
    rebuild();
    return true;
}

void Backend::removeResult(int index) {
    if (index < 0 || index >= m_readings.size())
        return;
    remember();
    m_readings.removeAt(index);
    m_modified = true;
    rebuild();
}

Backend::Snapshot Backend::snapshot() const {
    return {m_readings, m_source, m_pasted, m_modified};
}

void Backend::restore(const Snapshot &snapshot) {
    m_readings = snapshot.readings;
    m_source = snapshot.source;
    m_pasted = snapshot.pasted;
    m_modified = snapshot.modified;
    clearProblem();
    rebuild();
}

void Backend::remember() {
    m_undo << snapshot();
    if (m_undo.size() > 100)
        m_undo.removeFirst();
    m_redo.clear();
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_redo << snapshot();
    restore(m_undo.takeLast());
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_undo << snapshot();
    restore(m_redo.takeLast());
}

void Backend::setProblem(const QString &problem) {
    if (problem == m_problem)
        return;
    m_problem = problem;
    emit problemChanged();
}

void Backend::clearProblem() {
    setProblem({});
}

void Backend::retranslate() {
    rebuild();
    rebuildMarkers();
}

void Backend::rebuild() {
    QList<int> order(m_readings.size());
    std::iota(order.begin(), order.end(), 0);
    const QStringList &categories = Markers::categories();
    auto categoryOf = [&](int i) {
        const Marker *m = Markers::find(m_readings[i].marker);
        return m ? categories.indexOf(m->category) : int(categories.size());
    };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return categoryOf(a) < categoryOf(b); });

    QVariantList results;
    for (const int i : order) {
        const Reading &reading = m_readings[i];
        const Marker *marker = Markers::find(reading.marker);
        if (!marker)
            continue;
        const Evaluation e = Reports::evaluate(reading, m_unitSystem, m_sex);
        const MarkerTexts::Text text = MarkerTexts::text(marker->id);

        QString rangeNote;
        if (e.rangeFromLab)
            rangeNote = tr("Range from your lab");
        else if (!e.range.isOpen())
            rangeNote = m_sex == Sex::Female ? tr("Typical range for women")
                      : m_sex == Sex::Male   ? tr("Typical range for men")
                                             : tr("Typical adult range");

        QString unitNote;
        if (reading.unit < 0 && !reading.unitText.isEmpty())
            unitNote = tr("Hemo doesn't know the unit %1 for this test, so it can't compare the result with a typical range.")
                           .arg(reading.unitText);
        else if (reading.unit < 0)
            unitNote = tr("The report gave no unit for this result, so Hemo can't compare it with a typical range.");
        else if (reading.unitAssumed)
            unitNote = tr("The report gave no unit for this result; Hemo assumed %1.").arg(marker->units[reading.unit].label);

        const QString labLow = std::isnan(reading.lab.low) ? QString() : Reports::formatNumber(reading.lab.low, reading.decimals);
        const QString labHigh = std::isnan(reading.lab.high) ? QString() : Reports::formatNumber(reading.lab.high, reading.decimals);

        results << QVariantMap{
            {"index", i},
            {"marker", marker->id},
            {"name", text.name},
            {"category", marker->category},
            {"categoryName", MarkerTexts::category(marker->category)},
            {"value", e.valueText},
            {"unit", e.unitText},
            {"status", statusKey(e.status)},
            {"statusText", ReportTexts::status(e.status)},
            {"range", e.rangeText},
            {"rangeNote", rangeNote},
            {"position", e.position},
            {"hasLow", !std::isnan(e.range.low)},
            {"hasHigh", !std::isnan(e.range.high)},
            {"about", text.about},
            {"high", text.high},
            {"low", text.low},
            {"unitNote", unitNote},
            {"line", reading.line},
            {"manual", reading.manual},
            // What the edit dialog starts from: the result as reported.
            {"enteredValue", reading.qualifier + Reports::formatNumber(reading.value, reading.decimals)},
            {"enteredUnit", std::max(reading.unit, 0)},
            {"labLow", labLow},
            {"labHigh", labHigh},
        };
    }
    m_results = results;
    emit resultsChanged();
}

void Backend::rebuildMarkers() {
    struct Entry {
        QString name;
        QVariantMap map;
    };
    QList<Entry> entries;
    for (const Marker &marker : Markers::all()) {
        QStringList units;
        for (const Unit &unit : marker.units)
            units << (unit.label.isEmpty() ? tr("No unit") : unit.label);
        const QString name = MarkerTexts::text(marker.id).name;
        const int preferred = m_unitSystem == UnitSystem::Conventional ? marker.conventional : marker.si;
        entries << Entry{name, QVariantMap{{"id", marker.id},
                                           {"name", name},
                                           {"category", MarkerTexts::category(marker.category)},
                                           {"units", units},
                                           {"unit", preferred}}};
    }
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(entries.begin(), entries.end(), [&](const Entry &a, const Entry &b) { return collator.compare(a.name, b.name) < 0; });
    QVariantList markers;
    for (const Entry &entry : entries)
        markers << entry.map;
    m_markers = markers;
    emit markersChanged();
}
