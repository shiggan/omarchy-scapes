#include "backend.h"
#include "orbit.h"
#include "displaylayout.h"
#include <QCommandLineParser>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>
#include <cmath>

QString Settings::read(const QString &path, const QCommandLineParser &parser) {
    QSettings ini(path, QSettings::IniFormat);
    if (QFileInfo::exists(path) && !QFileInfo(path).isReadable())
        return "Cannot read " + path;
    auto fields = values();
    for (auto key : ini.allKeys()) {
        if (key == "layout") {
            const auto doc = QJsonDocument::fromJson(ini.value(key).toByteArray());
            layout = doc.toVariant().toList();
            if (!doc.isArray() || !DisplayLayout::valid(layout))
                return "Invalid monitor layout";
        } else if (fields.contains(key)) {
            fields[key] = ini.value(key);
        } else {
            return "Unknown setting: " + key;
        }
    }
    if (ini.status() != QSettings::NoError)
        return "Invalid configuration in " + path;
    for (const auto &key : parser.optionNames())
        if (fields.contains(key))
            fields[key] = parser.value(key);
    return parse(fields);
}

QVariantMap Settings::values() const {
    auto result = parameters;
    result.insert({{"scene", scene},
                   {"duration", duration},
                   {"fps", fps},
                   {"phase", start},
                   {"resolution", resolution.isValid()
                                      ? QString("%1x%2").arg(resolution.width()).arg(resolution.height())
                                      : "native"}});
    return result;
}

QString Settings::parse(const QVariantMap &input) {
    scene = input.value("scene").toString();
    if (!Catalog::get().scenes.contains(scene))
        return "Unknown scene: " + scene;
    const auto &schema = Catalog::get().parameters;
    for (auto it = schema.begin(); it != schema.end(); ++it) {
        const auto spec = it.value().toList();
        const auto value = input.value(it.key(), spec.first());
        if (spec.size() == 1) {
            parameters[it.key()] = value.toString();
            continue;
        }
        bool ok;
        const double n = value.toDouble(&ok);
        if (!ok || !std::isfinite(n) || n < spec[1].toDouble() || n > spec[2].toDouble())
            return QString("Expected %1 between %2 and %3")
                .arg(it.key(), spec[1].toString(), spec[2].toString());
        if (QStringList{"orbitMode", "timeMode", "skyMode", "satellites", "planets", "physicalLight"}.contains(it.key())
            && n != std::floor(n))
            return "Expected a whole number for " + it.key();
        parameters[it.key()] = n;
    }
    if (parameters.contains("utc") && !Orbit::validUtc(parameters["utc"].toString()))
        return "Expected UTC in 1900–2100, e.g. 2025-01-01T00:00:00Z";
    double rate = fps;
    struct Number {
        QString key;
        double &target;
        double low, high;
    };
    const Number fields[] = {
        {"duration", duration, 1, 31536000}, {"phase", start, 0, 1}, {"fps", rate, 1, 60}};
    for (auto field : fields) {
        bool ok;
        double v = input.value(field.key).toDouble(&ok);
        if (!ok || !std::isfinite(v) || v < field.low || v > field.high)
            return QString("Expected %1 between %2 and %3").arg(field.key).arg(field.low).arg(field.high);
        field.target = v;
    }
    if (rate != std::floor(rate))
        return "Expected a whole number for fps";
    fps = int(rate);
    QString res = input.value("resolution").toString().toLower();
    if (res == "native") {
        resolution = {};
    } else {
        auto match = QRegularExpression("^([0-9]+)x([0-9]+)$").match(res);
        resolution = QSize(match.captured(1).toInt(), match.captured(2).toInt());
        if (resolution.width() < 64 || resolution.height() < 64 || resolution.width() > 8192 ||
            resolution.height() > 8192 || resolution.width() * resolution.height() > 33554432)
            return "Expected native or WIDTHxHEIGHT (64–8192 per side, up to 32 megapixels)";
    }
    return {};
}

QVariantList Backend::detected() const { return DisplayLayout::detected(); }
QVariantList Backend::measuredRow(int gap) const { return DisplayLayout::measuredRow(gap); }

QVariantList Backend::panels() const { return DisplayLayout::resolve(settings.layout, detected()); }

QString Backend::save(const QVariantMap &options, const QVariantList &layout) {
    Settings next;
    if (auto error = next.parse(options); !error.isEmpty())
        return error;
    if (!DisplayLayout::valid(layout))
        return "Invalid monitor layout";
    QSettings ini(configPath, QSettings::IniFormat);
    const auto fields = next.values();
    for (auto it = fields.begin(); it != fields.end(); ++it)
        ini.setValue(it.key(), it.value());
    if (layout == detected() || layout.isEmpty())
        ini.remove("layout");
    else
        ini.setValue("layout", QJsonDocument::fromVariant(layout).toJson(QJsonDocument::Compact));
    ini.sync();
    if (ini.status() != QSettings::NoError)
        return "Cannot write " + configPath;
    emit saved();
    return {};
}

void Backend::apply(Settings next) {
    // Editing playback speed or the target rate should not restart the scene.
    const bool resume = next.scene == settings.scene && next.start == settings.start;
    settings = std::move(next);
    seek(resume ? current : settings.start);
    emit displaysChanged();
    emit optionsChanged();
    framePresented();
}

void Backend::setTiming(double duration, int fps) {
    if (duration < 1 || fps < 1 || fps > 60)
        return;
    settings.duration = duration;
    settings.fps = fps;
    seek(current);
    framePresented();
}

Backend::Backend(Settings options, bool wallpaper, QString path)
    : configPath(path), settings(options), background(wallpaper), current(wrap(options.start)),
      phaseOrigin(current) {
    clock.start();
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer, &QTimer::timeout, this, &Backend::tick);
}

double Backend::wrap(double phase) { return phase - std::floor(phase); }

void Backend::tick() {
    const auto elapsed = clock.elapsed();
    // Short effects keep their real duration across phase loops and speed changes.
    playbackMs = playbackOriginMs + elapsed;
    current = wrap(phaseOrigin + elapsed / (1000. * settings.duration));
    // Skip any deadlines missed while rendering or hidden.
    nextFrame = elapsed * settings.fps / 1000 + 1;
    frameTime = QDateTime::currentDateTimeUtc();
    cachedPose.clear();
    emit phaseChanged();
}

// Let the compositor throttle rendering when the surface is hidden.
void Backend::framePresented() {
    if (frozen || timer.isActive())
        return;
    // Round each absolute deadline up to a millisecond. Render time and
    // fractional intervals (e.g. 1000/24 ms) no longer accumulate as drift.
    const auto deadline = (nextFrame * 1000 + settings.fps - 1) / settings.fps;
    timer.start(int(qMax<qint64>(0, deadline - clock.elapsed())));
}

void Backend::togglePause() {
    frozen = !frozen;
    timer.stop();
    if (!frozen) {
        seek(current);
        framePresented();
    }
    emit pausedChanged();
}

void Backend::seek(double phase) {
    timer.stop();
    nextFrame = 1;
    playbackOriginMs = playbackMs;
    phaseOrigin = current = wrap(phase);
    clock.restart();
    if (!frozen) frameTime = QDateTime::currentDateTimeUtc();
    cachedPose.clear();
    emit phaseChanged();
}

// NOAA fractional-year approximation. Return UTC rotation, subsolar longitude
// and solar declination in degrees, sampled once per frame for all panels.
QVector3D Backend::sunlight(const QDateTime &utc) {
    const double day = utc.time().msecsSinceStartOfDay() / 86400000.;
    const double g = 2*M_PI*(utc.date().dayOfYear()-1 + day-.5)/utc.date().daysInYear();
    const double minutes = 229.18*(.000075+.001868*cos(g)-.032077*sin(g)
                                   -.014615*cos(2*g)-.040849*sin(2*g));
    const double tilt = .006918-.399912*cos(g)+.070257*sin(g)-.006758*cos(2*g)
                        +.000907*sin(2*g)-.002697*cos(3*g)+.00148*sin(3*g);
    return QVector3D(day*360, 180-day*360-minutes/4, tilt*180/M_PI);
}

bool Backend::validUtc(const QString &text) const { return Orbit::validUtc(text); }

QVariantMap Backend::pose(const QVariantMap &options, double aspect, double frame) {
    if (poseFrame != frame || poseAspect != aspect || poseOptions != options || cachedPose.isEmpty()) {
        const auto camera = catalog()[options["scene"].toString()].toMap()["camera"].toMap();
        cachedPose = Orbit::resolve(camera,options,frameTime,playbackSeconds(),frame,aspect);
        poseAspect = aspect;
        poseFrame = frame;
        poseOptions = options;
    }
    return cachedPose;
}
