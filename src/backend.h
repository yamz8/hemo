#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QVariantList>

#include "filepicker.h"
#include "reading.h"

// The results on screen, where they came from, and how they're shown.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(int lowCount READ lowCount NOTIFY resultsChanged)
    Q_PROPERTY(int highCount READ highCount NOTIFY resultsChanged)
    Q_PROPERTY(QString source READ source NOTIFY resultsChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY resultsChanged)
    Q_PROPERTY(QVariantList markers READ markers NOTIFY markersChanged)
    Q_PROPERTY(int unitSystem READ unitSystem WRITE setUnitSystem NOTIFY settingsChanged)
    Q_PROPERTY(int sex READ sex WRITE setSex NOTIFY settingsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY resultsChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY resultsChanged)

public:
    // Tests pass a fake picker and their own settings file.
    explicit Backend(FilePicker *picker = nullptr, const QString &settingsPath = {}, QObject *parent = nullptr);
    ~Backend() override;

    QVariantList results() const { return m_results; }
    int lowCount() const;
    int highCount() const;
    QString source() const;
    bool modified() const { return m_modified; }
    QVariantList markers() const { return m_markers; }
    int unitSystem() const { return int(m_unitSystem); }
    void setUnitSystem(int system);
    int sex() const { return int(m_sex); }
    void setSex(int sex);
    bool busy() const { return m_process != nullptr; }
    QString problem() const { return m_problem; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }

    const QList<Reading> &readings() const { return m_readings; }

    Q_INVOKABLE void openReport();
    // A path or a file:// URL, from the picker, a drop, or the command line.
    Q_INVOKABLE void load(const QString &pathOrUrl);
    Q_INVOKABLE void loadText(const QString &text, const QString &sourceName = {});
    Q_INVOKABLE void pasteFromClipboard();
    Q_INVOKABLE void clear();
    // Returns false, with the reason as the problem, when the value isn't a number.
    Q_INVOKABLE bool addResult(const QString &markerId, const QString &value, int unit, const QString &labLow,
                               const QString &labHigh);
    Q_INVOKABLE bool updateResult(int index, const QString &markerId, const QString &value, int unit,
                                  const QString &labLow, const QString &labHigh);
    Q_INVOKABLE void removeResult(int index);
    Q_INVOKABLE void clearProblem();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    // Strings made here are translated when made, so they're remade on a
    // language switch.
    void retranslate();

signals:
    void resultsChanged();
    void markersChanged();
    void settingsChanged();
    void busyChanged();
    void problemChanged();
    // A report was read and its results replaced the old ones.
    void loaded();

private:
    void setProblem(const QString &problem);
    void setReadings(const QList<Reading> &readings, const QString &source, const QString &sourceName);
    void rebuild();
    void rebuildMarkers();
    bool makeReading(const QString &markerId, const QString &value, int unit, const QString &labLow,
                     const QString &labHigh, Reading *reading);
    void saveSettings();
    void cancelProcess();
    // Every change to the results can be undone, a report read included.
    struct Snapshot {
        QList<Reading> readings;
        QString source;
        bool pasted = false;
        bool modified = false;
    };
    Snapshot snapshot() const;
    void restore(const Snapshot &snapshot);
    void remember();

    FilePicker *m_picker;
    QString m_settingsPath;
    QList<Reading> m_readings;
    QVariantList m_results;
    QVariantList m_markers;
    QString m_source;      // a file name, or empty for pasted text
    bool m_pasted = false;
    bool m_modified = false;
    UnitSystem m_unitSystem = UnitSystem::Reported;
    Sex m_sex = Sex::Any;
    QString m_problem;
    QPointer<QProcess> m_process;
    QList<Snapshot> m_undo, m_redo;
};
