#include "backend.h"
#include <QCommandLineParser>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <cmath>

QString Settings::read(const QString &path, const QCommandLineParser &parser) {
    QSettings ini(path, QSettings::IniFormat);
    if (QFileInfo::exists(path) && !QFileInfo(path).isReadable())
        return "Cannot read " + path;
    for (auto key : ini.allKeys())
        if (!QStringList{"duration", "phase", "diameter", "earthshine", "stars", "fps", "resolution"}
                 .contains(key))
            return "Unknown setting: " + key;
    if (ini.status() != QSettings::NoError)
        return "Invalid configuration in " + path;
    auto value = [&](QString key, QString fallback) {
        return parser.isSet(key) ? parser.value(key) : ini.value(key, fallback).toString();
    };
    double rate = fps;
    struct Number {
        QString key;
        double &target;
        double low, high;
    };
    const Number fields[] = {{"duration", duration, 1, 31536000}, {"phase", start, 0, 1},
                             {"diameter", diameter, .05, .98},    {"stars", stars, 0, 3},
                             {"earthshine", earthshine, 0, 1},    {"fps", rate, 1, 60}};
    for (auto field : fields) {
        bool ok;
        double v = value(field.key, QString::number(field.target)).toDouble(&ok);
        if (!ok || !std::isfinite(v) || v < field.low || v > field.high)
            return QString("Expected %1 between %2 and %3").arg(field.key).arg(field.low).arg(field.high);
        field.target = v;
    }
    if (rate != std::floor(rate))
        return "Expected a whole number for fps";
    fps = int(rate);
    QString res = value("resolution", "native").toLower();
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

Backend::Backend(Settings options, bool wallpaper)
    : settings(options), background(wallpaper), current(wrap(options.start)) {
    clock.start();
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    timer.setInterval(qRound(1000.0 / settings.fps));
    connect(&timer, &QTimer::timeout, this, &Backend::tick);
}

double Backend::wrap(double phase) {
    return phase - std::floor(phase);
}

void Backend::tick() {
    current = wrap(settings.start + clock.elapsed() / (1000. * settings.duration));
    emit phaseChanged();
}

// Let the compositor throttle rendering when the surface is hidden.
void Backend::framePresented() {
    if (!frozen && !timer.isActive())
        timer.start();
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
    settings.start = current = wrap(phase);
    clock.restart();
    emit phaseChanged();
}
