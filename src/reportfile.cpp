#include "reportfile.h"

#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QProcess>
#include <QStandardPaths>
#include <QStringDecoder>

ReportFile::Kind ReportFile::kind(const QString &path) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile())
        return Kind::Missing;
    const QMimeType type = QMimeDatabase().mimeTypeForFile(path);
    if (type.inherits("application/pdf"))
        return Kind::Pdf;
    if (type.name().startsWith("image/"))
        return Kind::Image;
    if (type.inherits("text/plain"))
        return Kind::Text;
    return Kind::Other;
}

QString ReportFile::pdfProgram() {
    return QStandardPaths::findExecutable("pdftotext");
}

QStringList ReportFile::pdfArguments(const QString &path) {
    return {"-layout", "-enc", "UTF-8", "-q", path, "-"};
}

QString ReportFile::readText(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = tr("Couldn't open %1: %2").arg(QFileInfo(path).fileName(), file.errorString());
        return {};
    }
    if (file.size() > 8 * 1024 * 1024) {
        *error = tr("%1 is too large to be a lab report.").arg(QFileInfo(path).fileName());
        return {};
    }
    const QByteArray bytes = file.readAll();
    // UTF-8 as most files are; failing that, Latin-1, as older lab systems write.
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8.decode(bytes);
    if (utf8.hasError())
        text = QString::fromLatin1(bytes);
    if (text.contains(QChar(0))) {
        *error = tr("%1 isn't a text file or a PDF.").arg(QFileInfo(path).fileName());
        return {};
    }
    return text;
}

QString ReportFile::readTextBlocking(const QString &path, QString *error) {
    switch (kind(path)) {
    case Kind::Missing:
        *error = tr("%1 doesn't exist.").arg(path);
        return {};
    case Kind::Image:
        *error = picture();
        return {};
    case Kind::Text:
    case Kind::Other:
        return readText(path, error);
    case Kind::Pdf:
        break;
    }
    const QString program = pdfProgram();
    if (program.isEmpty()) {
        *error = missingPdfTool();
        return {};
    }
    QProcess process;
    process.start(program, pdfArguments(path));
    if (!process.waitForFinished(60000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString detail = QString::fromUtf8(process.readAllStandardError()).trimmed();
        *error = tr("Couldn't read the PDF: %1").arg(detail.isEmpty() ? process.errorString() : detail);
        return {};
    }
    const QString text = QString::fromUtf8(process.readAllStandardOutput());
    if (text.trimmed().isEmpty())
        *error = noTextInPdf();
    return text;
}

QString ReportFile::missingPdfTool() {
    return tr("Reading PDFs needs pdftotext, from the poppler package, which isn't installed.");
}

QString ReportFile::noTextInPdf() {
    return tr("This PDF has no text in it, so it's probably a scan. Add the results by hand instead.");
}

QString ReportFile::picture() {
    return tr("This is a picture. Hemo reads PDF and text reports; add the results from a photo by hand.");
}
