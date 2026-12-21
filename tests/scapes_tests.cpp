#include <QDir>
#include <QCommandLineParser>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJSValue>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "portalfilepicker.h"
#include "displaylayout.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class ScapesTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void splitCanvasEditor() {
        QTemporaryDir dir;
        const auto path = dir.filePath("config.ini");
        Theme theme(dir.path());
        Backend backend({}, false, path);
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Editor.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVariantMap left{{"name","DP-1"}, {"width",600}, {"height",340}, {"x",-600},
                         {"y",0}, {"rotation",0}, {"unit","mm"}};
        QVariantMap right{{"name","DP-2"}, {"width",340}, {"height",600}, {"x",50},
                          {"y",-100}, {"rotation",90}, {"unit","mm"}};
        QVariantList layout{left, right};
        QVERIFY(window->setProperty("panels", layout));
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *stage = window->findChild<QQuickItem *>("stage");
        QVERIFY(stage);
        QCOMPARE(stage->property("canvas").toRectF(), QRectF(-600,-100,990,600));
        auto *half = window->findChild<QQuickItem *>("half");
        auto *save = window->findChild<QQuickItem *>("save");
        auto *tabs = window->findChild<QQuickItem *>("tabs");
        QVERIFY(half && save && tabs);
        QVERIFY(QMetaObject::invokeMethod(half, "click"));
        tabs->setProperty("currentIndex", 1);
        QVERIFY(QMetaObject::invokeMethod(save, "click"));
        QVERIFY2(QFileInfo::exists(path), qPrintable(window->property("message").toString()));
        QCommandLineParser parser;
        QVERIFY(parser.parse({"moonscape"}));
        Settings loaded;
        QCOMPARE(loaded.read(path,parser), QString());
        QCOMPARE(loaded.parameters.value("centerY").toDouble(), 1.);
        QCOMPARE(loaded.parameters.value("diameter").toDouble(), 1.65);
        QCOMPARE(loaded.layout, layout);
        QCOMPARE(DisplayLayout::resolve(layout, {right,left}), QVariantList({right,left}));
        QCOMPARE(DisplayLayout::resolve(layout, {right}), QVariantList({right}));
        QVERIFY(!DisplayLayout::valid({left,left}));
        right["width"] = 0;
        QVERIFY(!DisplayLayout::valid({right}));
        QCOMPARE(warnings.size(), 0);
    }

    void scenePackages() {
        QTemporaryDir dir;
        const auto path = dir.filePath("config.ini");
        Theme theme(dir.path());
        Backend backend({}, false, path);
        PortalFilePicker filePicker;
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("filePicker", &filePicker);
        engine.load(QUrl("qrc:/Editor.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto scenes = backend.catalog();
        for (const QString id : {"auralis", "vesper", "pictures", "moonscape"}) {
            QVERIFY(scenes.contains(id));
            auto options = backend.options();
            options["scene"] = id;
            options["kp"] = 7;
            options["mistPalette"] = 2;
            options["assignments"] = R"({"DP-1":"/one, two.jpg","DP-2":"/three.png"})";
            options["picture"] = QFINDTESTDATA("../previews/auralis.png");
            QVERIFY(window->setProperty("options",options));
            QCoreApplication::processEvents();
            QCOMPARE(backend.save(options, {}), QString());
            Settings loaded;
            QCommandLineParser parser;
            QVERIFY(parser.parse({"scapes"}));
            QCOMPARE(loaded.read(path,parser), QString());
            QCOMPARE(loaded.scene, id);
            QCOMPARE(loaded.parameters["assignments"], options["assignments"]);
            QCOMPARE(loaded.parameters["kp"].toInt(), 7);
            QCOMPARE(loaded.parameters["mistPalette"].toInt(), 2);
            backend.apply(loaded);
        }
        auto options = backend.options();
        options["kp"] = 10;
        QVERIFY(!backend.save(options, {}).isEmpty());
        options["kp"] = 1;
        options["scene"] = "../missing";
        QVERIFY(!backend.save(options, {}).isEmpty());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }

    void settingsAndOverrides() {
        QTemporaryDir dir;
        QCommandLineParser parser;
        for (QString name : {"duration","phase","fps","stars","earthshine","diameter","resolution"})
            parser.addOption({name, name, "value"});
        Settings options;
        QVERIFY(parser.parse({"moonscape"}));
        const auto path = dir.filePath("config.ini");
        QVERIFY(options.read(path,parser).isEmpty());
        QCOMPARE(options.duration,600.);
        QVERIFY(options.resolution.isEmpty());
        auto example = QFINDTESTDATA("../config.ini");
        QVERIFY(!example.isEmpty());
        Settings fromFile;
        QVERIFY(fromFile.read(example, parser).isEmpty());
        QCOMPARE(fromFile.duration, options.duration);
        QCOMPARE(fromFile.resolution, options.resolution);
        QCOMPARE(fromFile.parameters.value("earthshine").toDouble(), options.parameters.value("earthshine").toDouble());
        QCOMPARE(fromFile.parameters.value("diameter").toDouble(), options.parameters.value("diameter").toDouble());
        QCOMPARE(fromFile.start, options.start);
        QCOMPARE(fromFile.parameters.value("stars").toDouble(), options.parameters.value("stars").toDouble());
        QCOMPARE(fromFile.fps, options.fps);
        QVERIFY(write(path,"duration=3600\nresolution=3840x2160\n"));
        QVERIFY(parser.parse({"moonscape","--duration","45"}));
        QVERIFY(options.read(path,parser).isEmpty());
        QCOMPARE(options.duration,45.);
        QCOMPARE(options.resolution,QSize(3840,2160));
        for (QString setting : {"duration=0","fps=nan","fps=0","fps=61","fps=2.5","resolution=99999x1","resolution=8000x8000","stars=-1"}) {
            QVERIFY(parser.parse({"moonscape"}));
            QVERIFY(write(path,setting.toUtf8()));
            QVERIFY(!options.read(path,parser).isEmpty());
        }
    }

    void framePacing() {
        Settings settings;
        settings.fps = 20;
        Backend backend(settings);
        QSignalSpy changes(&backend, &Backend::phaseChanged);
        QElapsedTimer elapsed;
        elapsed.start();
        // Simulate 35 ms of rendering inside each 50 ms frame budget.
        for (int frame = 1; frame <= 8; ++frame) {
            QTest::qWait(35);
            backend.framePresented();
            backend.framePresented(); // a second monitor shares the same deadline
            QVERIFY(changes.wait(300));
            QCOMPARE(changes.size(), frame);
        }
        QVERIFY(elapsed.elapsed() >= 390);
        QVERIFY(elapsed.elapsed() < 600); // waiting a full interval after each swap takes 680 ms
        QTest::qWait(80);
        QCOMPARE(changes.size(), 8); // no swaps while hidden
        const auto phase = backend.phase();
        settings.fps = 24;
        backend.apply(settings);
        QCOMPARE(backend.phase(), phase);
        QCOMPARE(backend.options().value("fps").toInt(), 24);
        backend.setTiming(600, 30);
        QCOMPARE(backend.options().value("fps").toInt(), 30);
        QVERIFY(changes.wait(200));
        QVERIFY(backend.phase() > phase);
    }

    void animationLoopsAndPauses() {
        Settings settings;
        settings.start = .96;
        settings.duration = 1;
        settings.fps = 10;
        Backend backend(settings);
        backend.framePresented();
        QTRY_VERIFY_WITH_TIMEOUT(backend.phase() < .5, 600);
        backend.togglePause();
        const auto phase = backend.phase();
        backend.framePresented();
        QTest::qWait(150);
        QCOMPARE(backend.phase(),phase);
        backend.togglePause();
        QTRY_VERIFY(backend.phase() > phase);
    }

    void liveShellTheme() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.filePath("theme/colors.toml"), "accent = \"#204060\"\n"));
        QVERIFY(write(dir.filePath("theme/shell.toml"),
                      "[font]\nbase-size = 15\n[controls]\nnormal-color = accent\n"
                      "normal-fill-alpha = 0.25\nselected-border = \"#123456\" # ink\n"
                      "[spacing]\ncontrol-gap = 9\n"));
        Theme theme(dir.path());
        QCOMPARE(theme.textSize(), 15);
        QCOMPARE(theme.style()["height"].toInt(), 35);
        QCOMPARE(theme.style()["selectedBorder"].value<QColor>(), QColor("#123456"));
        QCOMPARE(theme.style()["normal"].value<QColor>().alpha(), 64);
        QCOMPARE(theme.style()["normal"].value<QColor>().blue(), 96);
        QVERIFY(write(dir.filePath("shell.toml"),
                      "[font]\nbase-size=18\n[spacing]\nscale-with-font=false\n"
                      "[controls]\nnormal-fill-alpha = 0.5\n"));
        QTRY_COMPARE(theme.textSize(), 18);
        QCOMPARE(theme.style()["height"].toInt(), 28);
        QCOMPARE(theme.style()["gap"].toInt(), 9);
        QCOMPARE(theme.style()["normal"].value<QColor>().alpha(), 128);
        QVERIFY(QFile::remove(dir.filePath("shell.toml")));
        QTRY_COMPARE(theme.textSize(), 15);
        QVERIFY(write(dir.filePath("theme/colors.toml"), "accent = '#ff8833'\n"));
        QTRY_COMPARE(theme.style()["normal"].value<QColor>().red(), 255);
    }

    void editorKeyboardAndHistory() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        Backend backend({}, false, dir.filePath("config.ini"));
        PortalFilePicker filePicker;
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("filePicker", &filePicker);
        engine.load(QUrl("qrc:/Editor.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto *tabs = window->findChild<QQuickItem *>("tabs");
        auto *half = window->findChild<QQuickItem *>("half");
        auto *picker = window->findChild<QQuickItem *>("picker");
        auto *confirm = window->findChild<QObject *>("confirm");
        QVERIFY(tabs && half && picker && confirm);
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QCOMPARE(tabs->property("currentIndex").toInt(), 2);
        auto *rate = window->findChild<QQuickItem *>("targetFps");
        auto *preset = item(window->contentItem(), "fps24");
        QVERIFY(rate && preset);
        QVERIFY(QMetaObject::invokeMethod(preset, "click"));
        QCOMPARE(rate->property("text").toString(), "24");
        QCOMPARE(backend.options().value("fps").toInt(), 24);
        rate->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_1);
        QTest::keyClick(window, Qt::Key_7);
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(backend.options().value("fps").toInt(), 17);
        tabs->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(backend.options().value("fps").toInt(), 12);
        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier);
        QCOMPARE(tabs->property("currentIndex").toInt(), 1);
        QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier);
        QCOMPARE(tabs->property("currentIndex").toInt(), 0);
        QVERIFY(!window->property("dirty").toBool());
        QVERIFY(QMetaObject::invokeMethod(half, "click"));
        QVERIFY(window->property("dirty").toBool());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(!window->property("dirty").toBool());
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(window->property("dirty").toBool());
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QVERIFY(window->property("dirty").toBool());
        QTest::mouseClick(window, Qt::LeftButton, {}, picker->mapToScene(picker->boundingRect().center()).toPoint());
        QTRY_VERIFY(picker->property("down").toBool());
        QTest::keyClick(window, Qt::Key_Home);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(window->property("options").value<QJSValue>().property("scene").toString(), "auralis");
        QCOMPARE(warnings.size(), 0);
    }

    void picturePickerResponse() {
        PortalFilePicker picker;
        QSignalSpy selected(&picker, &FilePicker::openSelected);
        QSignalSpy failed(&picker, &FilePicker::failed);
        const QUrl url = QUrl::fromLocalFile(QFINDTESTDATA("../previews/auralis.png"));
        QVariantMap results{{"uris", QStringList{url.toString()}}};
        QVERIFY(QMetaObject::invokeMethod(&picker, "handleResponse", Q_ARG(uint, 0), Q_ARG(QVariantMap, results)));
        QCOMPARE(selected.takeFirst().first().toUrl(), url);
        results["uris"] = QStringList{"https://example.invalid/photo.png"};
        QVERIFY(QMetaObject::invokeMethod(&picker, "handleResponse", Q_ARG(uint, 0), Q_ARG(QVariantMap, results)));
        QCOMPARE(failed.size(), 1);
        QVERIFY(selected.isEmpty());
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        auto used = translatables(sources, &problems);
        const QDir scenes(sources + "/../scenes");
        for (auto dir : scenes.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            used.insert(translatables(scenes.filePath(dir), &problems));
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(backend.paused());
        QTest::keyClick(window, Qt::Key_N);
        QCOMPARE(backend.phase(),0.);
        QTest::keyClick(window, Qt::Key_Left);
        QCOMPARE(backend.phase(),.875);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(backend.phase(),0.);
        QTest::keyClick(window, Qt::Key_F);
        QCOMPARE(backend.phase(),.5);

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(ScapesTests)
#include "scapes_tests.moc"
