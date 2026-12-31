// wiremoon — a WireGuard client: tunnels, their traffic, and their settings.

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include <memory>

#include "backend.h"
#include "demotunnels.h"
#include "nmtunnels.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("wiremoon");
    app.setApplicationVersion("0.1.0");

    // Matches the window to wiremoon.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("wiremoon");
    app.setWindowIcon(QIcon::fromTheme("wiremoon", QIcon(":/wiremoon.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    QCommandLineParser arguments;
    arguments.setApplicationDescription("A WireGuard client for NetworkManager.");
    arguments.addHelpOption();
    arguments.addVersionOption();
    arguments.addOption({"demo", "Show made-up tunnels, and leave the real ones alone."});
    arguments.addPositionalArgument("files", "WireGuard .conf files to import.", "[files...]");
    arguments.process(app);
    const bool demo = arguments.isSet("demo");

    std::unique_ptr<Tunnels> tunnels;
    if (demo)
        tunnels = std::make_unique<DemoTunnels>();
    else
        tunnels = std::make_unique<NmTunnels>();
    PortalFilePicker picker;
    Backend backend(tunnels.get(), &picker);
    if (demo)
        // A minute of traffic, so the graph has something to show.
        for (int i = 0; i < Backend::historyLength; ++i)
            backend.sample(qint64(i + 1 - Backend::historyLength) * 1000);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // Files wait for the first look at what exists, so a name isn't used twice.
    if (const QStringList files = arguments.positionalArguments(); !files.isEmpty()) {
        QList<QUrl> urls;
        for (const QString &file : files)
            urls << QUrl::fromUserInput(file, QDir::currentPath(), QUrl::AssumeLocalFile);
        if (backend.loaded())
            backend.importFiles(urls);
        else
            QObject::connect(&backend, &Backend::tunnelsChanged, &backend,
                             [&backend, urls] { backend.importFiles(urls); }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
