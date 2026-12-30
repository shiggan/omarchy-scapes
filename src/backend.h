#pragma once
#include "catalog.h"
#include "cloudmap.h"
#include "stormmap.h"
#include <QVector3D>
#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QSize>
#include <QTimer>
#include <QVariantMap>

class QCommandLineParser;

struct Settings {
    double duration = 600;
    double start = .34;
    QString scene = Catalog::get().initial;
    QVariantMap parameters = Catalog::get().defaults;
    int fps = 12;
    QVariantList layout;
    QSize resolution;
    QVariantMap values() const;
    QString parse(const QVariantMap &values);
    QString read(const QString &path, const QCommandLineParser &parser);
};

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap options READ options NOTIFY optionsChanged)
    Q_PROPERTY(QVariantList detected READ detected NOTIFY displaysChanged)
    Q_PROPERTY(QVariantList panels READ panels NOTIFY displaysChanged)
    Q_PROPERTY(double phase READ phase NOTIFY phaseChanged)
    Q_PROPERTY(double playbackSeconds READ playbackSeconds NOTIFY phaseChanged)
    Q_PROPERTY(CloudMap *clouds READ clouds CONSTANT)
    Q_PROPERTY(StormMap *storms READ storms CONSTANT)
    Q_PROPERTY(QVector3D solar READ solar NOTIFY phaseChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY pausedChanged)
    Q_PROPERTY(QSize resolution READ resolution NOTIFY optionsChanged)
    Q_PROPERTY(QVariantMap catalog READ catalog CONSTANT)
    Q_PROPERTY(bool wallpaper READ wallpaper CONSTANT)

  public:
    explicit Backend(Settings options = {}, bool background = false, QString path = {});
    QVariantMap options() const { return settings.values(); }
    QVariantList detected() const;
    Q_INVOKABLE QVariantList measuredRow(int gap) const;
    QVariantList panels() const;
    Q_INVOKABLE QString save(const QVariantMap &options, const QVariantList &layout);
    Q_INVOKABLE void setTiming(double duration, int fps);
    static double wrap(double phase);
    double phase() const { return current; }
    double playbackSeconds() const { return playbackMs / 1000.; }
    CloudMap *clouds() { return &cloudMap; }
    StormMap *storms() { return &stormMap; }
    QVector3D solar() const { return sunlight(frameTime); }
    static QVector3D sunlight(const QDateTime &utc);
    bool paused() const { return frozen; }
    QSize resolution() const { return settings.resolution; }
    QVariantMap catalog() const { return Catalog::get().scenes; }
    bool wallpaper() const { return background; }
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seek(double phase);
    Q_INVOKABLE QVariantMap pose(const QVariantMap &options, double aspect, double frame);
    Q_INVOKABLE bool validUtc(const QString &text) const;
    void framePresented();
    void apply(Settings next);

  signals:
    void displaysChanged();
    void optionsChanged();
    void saved();
    void phaseChanged();
    void pausedChanged();

  private:
    void tick();
    QVariantMap poseOptions, cachedPose;
    double poseAspect = 0, poseFrame = -1;
    CloudMap cloudMap;
    StormMap stormMap;
    QDateTime frameTime = QDateTime::currentDateTimeUtc();
    QString configPath;
    Settings settings;
    bool background;
    bool frozen = false;
    double current;
    double phaseOrigin;
    qint64 playbackMs = 0;
    qint64 playbackOriginMs = 0;
    qint64 nextFrame = 1;
    QElapsedTimer clock;
    QTimer timer;
};
