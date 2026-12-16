#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QTimer>

class QCommandLineParser;

struct Settings {
    double duration = 600;
    double start = .34;
    double diameter = .64;
    double earthshine = .20;
    double stars = 1;
    int fps = 12;
    QSize resolution;
    QString read(const QString &path, const QCommandLineParser &parser);
};

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(double phase READ phase NOTIFY phaseChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(QSize resolution READ resolution CONSTANT)
    Q_PROPERTY(double diameter READ diameter CONSTANT)
    Q_PROPERTY(double earthshine READ earthshine CONSTANT)
    Q_PROPERTY(double stars READ stars CONSTANT)
    Q_PROPERTY(bool wallpaper READ wallpaper CONSTANT)

  public:
    explicit Backend(Settings options = {}, bool background = false);
    static double wrap(double phase);
    double phase() const { return current; }
    bool paused() const { return frozen; }
    QSize resolution() const { return settings.resolution; }
    double diameter() const { return settings.diameter; }
    double earthshine() const { return settings.earthshine; }
    double stars() const { return settings.stars; }
    bool wallpaper() const { return background; }
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seek(double phase);
    void framePresented();

  signals:
    void phaseChanged();
    void pausedChanged();

  private:
    void tick();
    Settings settings;
    bool background;
    bool frozen = false;
    double current;
    QElapsedTimer clock;
    QTimer timer;
};
