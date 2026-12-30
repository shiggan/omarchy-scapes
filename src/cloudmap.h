#pragma once
#include <QNetworkAccessManager>
#include <QTimer>
#include <QUrl>

class CloudMap : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl url READ url NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
  public:
    QUrl url() const { return current; }
    QString status() const { return message; }
    Q_INVOKABLE void acquire();
    Q_INVOKABLE void release();
    static bool valid(const QByteArray &bytes);

  signals:
    void changed();

  private:
    void refresh();
    void showCache();
    int viewers = 0;
    QNetworkAccessManager *network = nullptr;
    QNetworkReply *reply = nullptr;
    QTimer timer;
    QUrl current;
    QString message;
    QByteArray data;
};
