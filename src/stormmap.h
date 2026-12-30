#pragma once

#include <QDateTime>
#include <QImage>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QUrl>

class StormMap : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl url READ url NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
  public:
    StormMap();
    QUrl url() const { return current; }
    QString status() const { return message; }
    Q_INVOKABLE void acquire(int hours);
    Q_INVOKABLE void setInterval(int hours);
    Q_INVOKABLE void release();
    static QStringList samples(const QByteArray &xml, const QString &prefix, const QDateTime &now);
    static bool addFlashes(QImage &map, const QByteArray &bytes);

  signals:
    void changed();

  private:
    void refresh();
    void next();
    void finish();
    void display(const QImage &map);
    int viewers = 0;
    int interval = 0;
    int received = 0;
    QTimer timer;
    QNetworkAccessManager *network = nullptr;
    QList<QUrl> pending;
    QDateTime started;
    QImage activity;
    QUrl current;
    QString message;
};
