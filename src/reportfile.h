#pragma once

#include <QCoreApplication>
#include <QString>
#include <QStringList>

// Getting a report's text out of a file: PDFs through pdftotext (poppler),
// text and CSV files as they are.
class ReportFile {
    Q_DECLARE_TR_FUNCTIONS(ReportFile)

public:
    enum class Kind { Pdf, Text, Image, Other, Missing };

    static Kind kind(const QString &path);
    // The program and arguments that print a PDF's text, laid out as on the
    // page so each result stays on its line.
    static QString pdfProgram();
    static QStringList pdfArguments(const QString &path);

    // Text from a text file, or an error. Files over a few megabytes aren't
    // lab reports.
    static QString readText(const QString &path, QString *error);
    // Waits for pdftotext; only for the command line, never the window.
    static QString readTextBlocking(const QString &path, QString *error);

    static QString missingPdfTool();
    static QString noTextInPdf();
    static QString picture();
};
