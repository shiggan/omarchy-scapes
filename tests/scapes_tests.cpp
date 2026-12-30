#include <QQmlProperty>
#include <QPainter>
#include "orbit.h"
#include <QMatrix4x4>
#include <QTimeZone>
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
    void earthSunFollowsUtcAndSeasons() {
        const auto noon = Backend::sunlight(QDateTime(QDate(2026,6,21), QTime(12,0), QTimeZone::UTC));
        QVERIFY(qAbs(noon.y()) < 1);
        QVERIFY(noon.z() > 23 && noon.z() < 24);
        const auto evening = Backend::sunlight(QDateTime(QDate(2026,12,21), QTime(18,0), QTimeZone::UTC));
        QVERIFY(qAbs(evening.y()+90) < 1);
        QVERIFY(evening.z() < -23 && evening.z() > -24);
    }

    void stormSampling() {
        const Settings settings;
        QCOMPARE(settings.parameters["hourlyStorms"].toInt(), 0);
        const QString prefix = "GLM-L2-LCFA/2026/360/01/";
        const QDateTime now(QDate(2026,12,26),QTime(1,20),QTimeZone::UTC);
        QByteArray xml = "<ListBucketResult>";
        for (int minute = 0; minute < 20; ++minute) {
            const auto key = prefix + "OR_GLM-L2-LCFA_G18_s202636001" +
                             QString::number(minute).rightJustified(2,'0') +
                             "000_e20263600120200_c20263600120209.nc";
            xml += "<Key>" + key.toUtf8() + "</Key>";
        }
        xml += "<Key>unrelated</Key></ListBucketResult>";
        auto keys = StormMap::samples(xml,prefix,now);
        QCOMPARE(keys.size(),3);
        QVERIFY(keys[0].contains("_s20263600119"));
        QVERIFY(keys[1].contains("_s20263600115"));
        QVERIFY(keys[2].contains("_s20263600111"));
        QVERIFY(StormMap::samples(xml,prefix,now.addSecs(3600)).isEmpty());
        QVERIFY(StormMap::samples(xml,prefix,now.addSecs(-3600)).isEmpty());
        QVERIFY(StormMap::samples(xml.left(xml.size()-1),prefix,now).isEmpty());
        QVERIFY(StormMap::samples(xml,"wrong/path/",now).isEmpty());
        QImage map(720,360,QImage::Format_Grayscale8);
        map.fill(0);
        QVERIFY(!StormMap::addFlashes(map,"<html>unavailable</html>"));
        QVERIFY(!StormMap::addFlashes(map,"\x89HDF\r\n\x1a\ntruncated"));
    }

    void earthCloudValidation() {
        Settings settings;
        QCOMPARE(settings.parameters["cloudMode"].toInt(), 1);
        QFile map(QFINDTESTDATA("../scenes/earthscape/clouds.jpg"));
        QVERIFY(map.open(QIODevice::ReadOnly));
        const auto bytes = map.readAll();
        QVERIFY(CloudMap::valid(bytes));
        QVERIFY(!CloudMap::valid(bytes.left(512)));
        QVERIFY(!CloudMap::valid(QByteArray(4*1024*1024, 'x') + bytes));
        QVERIFY(!CloudMap::valid("<html>not an image</html>"));
        QFile wrongSize(QFINDTESTDATA("../scenes/earthscape/lights.jpg"));
        QVERIFY(wrongSize.open(QIODevice::ReadOnly));
        QVERIFY(!CloudMap::valid(wrongSize.readAll()));
    }

    void initTestCase() { QQuickStyle::setStyle("Material"); }
    // Opt in on a machine with an RHI backend. Use separate processes to
    // measure peak resident memory for each size and sky independently.
    void skyCapture() {
        const auto size = qEnvironmentVariable("SCAPES_CAPTURE");
        if (size.isEmpty()) QSKIP("Set SCAPES_CAPTURE to 1080, 2160 or split for RHI captures");
        const bool split = size == "split";
        const int h = size == "2160" ? 2160 : 1080, w = h*16/9;
        const int span = split ? 2*w+56 : w;
        QTemporaryDir dir;
        Theme theme(dir.path());
        Settings settings;
        settings.scene = "earthscape";
        settings.parameters.insert({{"timeMode",1},{"skyMode",qEnvironmentVariableIntValue("SCAPES_SKY")},
            {"orbitMode",1},{"earthSize",1.35},{"earthTilt",38},{"longitude",143},
            {"latitude",24},{"physicalLight",1},{"altitude",3200},{"earthStars",1.8}});
        Backend backend(settings);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        auto *renderer = window->findChild<QQuickItem *>("renderer");
        QVERIFY(renderer);
        QQmlProperty::write(renderer,"canvas", QRectF(0,0,span,h));
        QQmlProperty::write(renderer,"compensate",true);
        auto panel = [&](int x, int width, int rotation) {
            QQmlProperty::write(renderer,"panel",QVariantMap{{"x",x},{"y",0},{"width",width},{"height",h},{"rotation",rotation}});
            window->resize(rotation ? QSize(h,width) : QSize(width,h));
        };
        panel(0,w,0);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(window->rendererInterface()->graphicsApi() != QSGRendererInterface::Software);
        QTest::qWait(350);
        const auto left = window->grabWindow();
        QCOMPARE(renderer->property("canvas").toRectF().width(),double(span));
        QVERIFY(!left.isNull());
        auto measure = [&] {
            QElapsedTimer timer;
            timer.start();
            for (int i=0;i<12;++i) window->grabWindow();
            return timer.nsecsElapsed()/12.e6;
        };
        double ms = measure();
        if (split) {
            panel(w+56,w,90);
            QTest::qWait(100);
            QCOMPARE(renderer->property("turn").toDouble(),90.);
            auto right = window->grabWindow().transformed(QTransform().rotate(90));
            ms += measure();
            panel(0,span,0);
            QTest::qWait(100);
            auto full = window->grabWindow();
            QImage joined(span,h,QImage::Format_RGB32);
            joined.fill(Qt::black);
            QPainter painter(&joined);
            painter.drawImage(0,0,left);
            painter.drawImage(w+56,0,right);
            painter.end();
            QVERIFY(joined.save("split.png"));
            int changed = 0;
            for (int y=0;y<h;++y) for (int x=0;x<span;++x) {
                if (x>=w && x<w+56) continue;
                auto a = joined.pixelColor(x,y), b = full.pixelColor(x,y);
                if (qAbs(a.blue()-b.blue())>12 || qAbs(a.red()-b.red())>12 || qAbs(a.green()-b.green())>12)
                    ++changed;
            }
            qInfo() << "pixels differing by >12 levels:" << changed;
            QVERIFY(changed < w*h/1000);
        }
        qInfo() << size << "render and readback ms" << ms;
    }

    void orbitalCamera_data() {
        QTest::addColumn<QString>("body");
        for (const QString body : {"Earth", "Moon", "Mars"})
            QTest::newRow(qPrintable(body)) << body;
    }

    void orbitalCamera() {
        QFETCH(QString, body);
        // A third body requires only metadata, using the same seven field bindings.
        auto camera = Catalog::get().scenes["earthscape"].toMap()["camera"].toMap();
        camera["body"] = body;
        auto o = Settings().values();
        o.insert({{"skyMode", 2}, {"orbitMode", 2}, {"timeMode", 1}, {"longitude", 0}, {"latitude", 0},
                  {"altitude", 1000}, {"inclination", 0}, {"orbitPeriod", 120}});
        auto pose = [&](double t) { return Orbit::resolve(camera, o, {}, t, .3, 16./9); };
        auto first = pose(0);
        QCOMPARE(first, pose(35));
        QCOMPARE(first["direction"].value<QVector3D>().length(), 1.f);
        const double radius = Orbit::radiusKm(body);
        const auto observer = first["observer"].value<QVector3D>() * radius;
        QVERIFY((observer-QVector3D(radius+1000,0,0)).length() < .01);
        const auto near = first["nearby"].value<QMatrix4x4>();
        // Independent geometric ICRF vectors in km from DE421, 2025-01-01 00:00 UTC.
        const QVector3D moon(152116.876,-307796.342,-166865.163);
        const QVector3D sun(26732723.2,-132724330,-57534708.4);
        auto check = [&](QVector3D v, QVector3D expected) {
            const auto error = qRadiansToDegrees(2*asin((v.normalized()-expected.normalized()).length()/2.));
            qInfo() << body << "direction error (degrees)" << error;
            QVERIFY(error < .03);
        };
        if (body != "Mars") {
            const bool earth = body == "Earth";
            QCOMPARE(near.column(earth ? 2 : 1), QVector4D());
            check(near.column(earth ? 1 : 2).toVector3D(), (earth ? moon : -moon)-observer);
            check(near.column(0).toVector3D(), sun-observer-(earth ? QVector3D() : moon));
        }
        o["timeMode"] = 2;
        o["timeScale"] = 60;
        auto quarter = pose(30);
        QVERIFY(qAbs(QVector3D::dotProduct(first["direction"].value<QVector3D>(),
                                          quarter["direction"].value<QVector3D>())) < .0001);
        o["earthX"] = .2;
        QCOMPARE(quarter, pose(30));
        o["altitude"] = 40000;
        QCOMPARE(quarter["fov"], pose(30)["fov"]);
        o["orbitMode"] = 1;
        for (double lat : {-90., 0., 90.}) {
            o["latitude"] = lat;
            for (double size : {.05, 32.}) {
                o["earthSize"] = size;
                o["earthTilt"] = 85;
                o["longitude"] = 180;
                auto a = pose(30);
                o["longitude"] = -180;
                auto b = pose(30);
                QVERIFY((a["direction"].value<QVector3D>()-b["direction"].value<QVector3D>()).length() < .0001);
            }
        }
        QVERIFY(!Orbit::validUtc("2101-01-01T00:00:00Z"));
        QVERIFY(!Orbit::validUtc("2025-01-01T00:00:00"));
    }


    void celestialNavigation_data() {
        QTest::addColumn<QString>("id");
        QTest::newRow("earth") << QString("earthscape");
        QTest::newRow("moon") << QString("moonscape");
    }

    void celestialNavigation() {
        QFETCH(QString, id);
        QTemporaryDir dir;
        Theme theme(dir.path());
        Settings initial;
        initial.scene = id;
        Backend backend(initial);
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto *renderer = window->findChild<QQuickItem *>("renderer");
        QVERIFY(renderer);
        const auto keys = backend.catalog()[id].toMap()["camera"].toMap();
        auto value = [&](QString key) {
            const auto options = renderer->property("options");
            const auto map = options.metaType() == QMetaType::fromType<QJSValue>()
                ? options.value<QJSValue>().toVariant().toMap() : options.toMap();
            return map.value(keys[key].toString()).toDouble();
        };
        const QPoint centre(window->width()/2,window->height()/2);
        auto drag = [&](Qt::MouseButton button, Qt::KeyboardModifiers mods, QPoint delta) {
            QTest::mousePress(window,button,mods,centre);
            QTest::mouseMove(window,centre+delta);
            QTest::mouseRelease(window,button,mods,centre+delta);
        };
        const double start = value("longitude");
        drag(Qt::LeftButton,Qt::NoModifier,{55,0});
        QVERIFY(value("longitude") < start);
        QCOMPARE(value("x"),.5);
        drag(Qt::RightButton,Qt::NoModifier,{55,0});
        QVERIFY(value("x") > .5);
        drag(Qt::LeftButton,Qt::ShiftModifier,{50,-55});
        QVERIFY(value("tilt") > 0 && value("heading") > 0);
        const double tilt = value("tilt");
        drag(Qt::MiddleButton,Qt::NoModifier,{0,-25});
        QVERIFY(value("tilt") > tilt);
        QTest::keyClick(window,Qt::Key_H);
        QCOMPARE(value("tilt"),74.);
        QVERIFY(value("size") >= 4.5);
        QTest::keyClick(window,Qt::Key_R);
        QCOMPARE(value("tilt"),0.);
        QCOMPARE(value("longitude"),start);
        const auto size = value("size");
        const QPoint cursor = centre + QPoint(50,0);
        QWheelEvent wheel(cursor,window->mapToGlobal(cursor),{},QPoint(0,120),
                          Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(window,&wheel);
        QCOMPARE(value("size"),size*1.1);
        QVERIFY(qAbs(value("x")-(.5-5./window->width())) < 1e-6);
        QCOMPARE(backend.options()["scene"].toString(),id);
        QCOMPARE(backend.options()[keys["size"].toString()].toDouble(),size);
        QVERIFY(warnings.isEmpty());
    }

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
        for (const QString id : {"auralis", "vesper", "pictures", "earthscape", "moonscape"}) {
            QVERIFY(scenes.contains(id));
            auto options = backend.options();
            options["scene"] = id;
            options["kp"] = 7;
            options["longitude"] = -171;
            options["lightning"] = 1;
            options["hourlyStorms"] = 1;
            options["flashBrightness"] = .42;
            options["flashFrequency"] = .54;
            options["stormCoverage"] = .35;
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
            QCOMPARE(loaded.parameters["longitude"].toInt(), -171);
            for (const auto key : {"lightning","hourlyStorms","flashBrightness","flashFrequency","stormCoverage"})
                QCOMPARE(loaded.parameters[key].toDouble(), options[key].toDouble());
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
        QCOMPARE(options.parameters["lightning"].toDouble(), 0.);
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
        for (QString setting : {"duration=0","fps=nan","fps=0","fps=61","fps=2.5","resolution=99999x1","resolution=8000x8000","stars=-1",
                                "lightning=3","hourlyStorms=2","flashBrightness=-1","flashFrequency=1.1","stormCoverage=nan"}) {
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
        const auto seconds = backend.playbackSeconds();
        QVERIFY(seconds > 0.);
        backend.framePresented();
        QTest::qWait(150);
        QCOMPARE(backend.phase(),phase);
        QCOMPARE(backend.playbackSeconds(),seconds);
        backend.togglePause();
        QTRY_VERIFY(backend.phase() > phase);
        QVERIFY(backend.playbackSeconds() > seconds);
        const auto resumed = backend.playbackSeconds();
        backend.seek(.75);
        backend.setTiming(600, 30);
        QCOMPARE(backend.playbackSeconds(), resumed);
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
