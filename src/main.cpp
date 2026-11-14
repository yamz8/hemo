// Hemo — reads blood test results: open a lab report or type the results in,
// and see each one explained and compared with its range.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "backend.h"
#include "cli.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    // Commands run without a display.
    if (isCommand(argc, argv))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName("hemo");
    app.setApplicationVersion("0.1.0");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes. Commands print in it too.
    Translator translator;
    app.installTranslator(&translator);

    QStringList open;
    if (const int code = runCli(app.arguments(), open); code >= 0)
        return code;

    // Matches the window to hemo.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("hemo");
    app.setWindowIcon(QIcon::fromTheme("hemo", QIcon(":/hemo.svg")));

    QQuickStyle::setStyle("Material");

    Theme theme;
    PortalFilePicker picker;
    Backend backend(&picker);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    // Strings made in C++ are translated when made, so remake them too.
    QObject::connect(&translator, &Translator::changed, &backend, &Backend::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (!open.isEmpty())
        backend.load(open.first());

    return app.exec();
}
