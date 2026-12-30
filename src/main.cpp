#include <LayerShellQt/Window>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QScreen>
#include <QStandardPaths>

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--help" || arg == "-h" || arg == "--version" || arg == "--stop")
            qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QGuiApplication app(argc, argv);
    app.setApplicationName("scapes");
    app.setApplicationVersion("0.1.0");

    // Matches the window to scapes.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("scapes");
    app.setWindowIcon(QIcon::fromTheme("scapes", QIcon(":/scapes.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    const QString config =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/config.ini";
    QCommandLineParser parser;
    parser.setApplicationDescription("Render panoramic scenes on the Wayland background layer.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions({{"configure", "Arrange displays and edit the wallpaper."},
                       {"scene", "Select a visualisation.", "id"},
                       {"preview", "Open a preview window. Press ? for shortcuts."},
                       {"toggle", "Start or stop the wallpaper."},
                       {"stop", "Stop the wallpaper."},
                       {"config", "Read settings from this file.", "path", config},
                       {"duration", "Seconds per cycle (600).", "seconds"},
                       {"resolution", "Render size, e.g. 1920x1080 or native.", "size"},
                       {"phase", "Starting point in the cycle, 0 to 1.", "fraction"},
                       {"fps", "Target frame rate, 1 to 60 FPS (12).", "rate"}});
    for (const auto &key : Catalog::get().parameters.keys())
        parser.addOption({key, "Override scene parameter " + key, "value"});
    parser.process(app);
    const int modes = int(parser.isSet("configure")) + parser.isSet("preview") + parser.isSet("stop") +
                      parser.isSet("toggle");
    if (!parser.positionalArguments().isEmpty() || modes > 1)
        parser.showHelp(1);

    const bool editor = parser.isSet("configure");
    const bool wallpaper = !editor && !parser.isSet("preview");
    QLocalServer server;
    const auto socket = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/scapes.sock";
    if (wallpaper) {
        QLocalSocket peer;
        peer.connectToServer(socket);
        if (peer.waitForConnected(500)) {
            if (!parser.isSet("toggle") && !parser.isSet("stop")) {
                qCritical("Already running. Use --stop before changing settings.");
                return 1;
            }
            peer.write("stop\n");
            return peer.waitForBytesWritten(1000) ? 0 : 1;
        }
        if (parser.isSet("stop"))
            return 0;
        if (!app.platformName().startsWith("wayland")) {
            qCritical("Wallpaper mode requires a Wayland session with layer shell.");
            return 1;
        }
        if (peer.error() == QLocalSocket::ConnectionRefusedError)
            QLocalServer::removeServer(socket);
        if (!server.listen(socket)) {
            qCritical() << server.errorString();
            return 1;
        }
    }

    Settings settings;
    const QString path = parser.value("config");
    if (parser.isSet("config") && !QFileInfo::exists(path)) {
        qCritical() << "Missing config file" << path;
        return 1;
    }
    const auto legacy =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/moonscape/config.ini";
    const auto source = !parser.isSet("config") && !QFileInfo::exists(path) ? legacy : path;
    if (auto error = settings.read(source, parser); !error.isEmpty()) {
        qCritical().noquote() << error;
        return 1;
    }
    Theme theme;
    Backend backend(settings, wallpaper, path);

    if (editor) {
        QObject::connect(&backend, &Backend::saved, &app, [&] {
            QLocalSocket peer;
            peer.connectToServer(socket);
            if (peer.waitForConnected(150)) {
                peer.write("reload\n");
                peer.waitForBytesWritten(500);
            }
        });
    } else if (wallpaper) {
        QObject::connect(&server, &QLocalServer::newConnection, &backend, [&] {
            auto *client = server.nextPendingConnection();
            QObject::connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
            QObject::connect(client, &QLocalSocket::readyRead, &backend, [&, client] {
                if (!client->canReadLine())
                    return;
                const auto command = client->readLine();
                if (command == "stop\n") {
                    QCoreApplication::quit();
                } else if (command == "reload\n" && QFileInfo::exists(path)) {
                    Settings next;
                    const auto error = next.read(path, parser);
                    if (error.isEmpty())
                        backend.apply(next);
                    else
                        qWarning().noquote() << error;
                }
            });
        });
    }

    PortalFilePicker filePicker;
    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("filePicker", &filePicker);
    auto watchScreen = [&](QScreen *screen) {
        QObject::connect(screen, &QScreen::geometryChanged, &backend, &Backend::displaysChanged);
    };
    for (auto *screen : app.screens())
        watchScreen(screen);
    QHash<QScreen *, QQuickWindow *> windows;
    auto openWindow = [&](QScreen *screen) {
        const auto count = engine.rootObjects().size();
        engine.load(QUrl(editor ? "qrc:/Editor.qml" : "qrc:/Main.qml"));
        if (engine.rootObjects().size() == count)
            return false;
        auto *view = qobject_cast<QQuickWindow *>(engine.rootObjects().last());
        if (!view)
            return false;
        if (wallpaper) {
            windows.insert(screen, view);
            view->setProperty("outputName", screen->name());
            using Layer = LayerShellQt::Window;
            view->setFlags(Qt::FramelessWindowHint | Qt::WindowTransparentForInput |
                           Qt::WindowDoesNotAcceptFocus);
            view->setScreen(screen);
            view->resize(screen->size());
            auto *layer = Layer::get(view);
            layer->setScreen(screen);
            layer->setScope("scapes");
            layer->setLayer(Layer::LayerBackground);
            layer->setAnchors(Layer::Anchors(Layer::AnchorTop) | Layer::AnchorBottom | Layer::AnchorLeft |
                              Layer::AnchorRight);
            layer->setExclusiveZone(-1);
            layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
            layer->setActivateOnShow(false);
        }
        QObject::connect(view, &QQuickWindow::frameSwapped, &backend, &Backend::framePresented);
        view->show();
        return true;
    };
    if (wallpaper) {
        app.setQuitOnLastWindowClosed(false);
        for (auto *screen : app.screens())
            if (!openWindow(screen))
                return 1;
    } else if (!openWindow(nullptr)) {
        return 1;
    }
    QObject::connect(&app, &QGuiApplication::screenAdded, &engine, [&](QScreen *screen) {
        watchScreen(screen);
        emit backend.displaysChanged();
        if (wallpaper && !openWindow(screen))
            app.exit(1);
    });
    QObject::connect(&app, &QGuiApplication::screenRemoved, &engine, [&](QScreen *screen) {
        delete windows.take(screen);
        emit backend.displaysChanged();
    });

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0 &&
                        shortcut->property("enabled").toBool() &&
                        QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS")
                              : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            // A screenshot may leave unsaved edits. Skip the interactive close dialog.
            QCoreApplication::exit(0);
        });
    }

    return app.exec();
}
