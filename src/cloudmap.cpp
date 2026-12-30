#include "cloudmap.h"
#include <QBuffer>
#include <QDir>
#include <QImageReader>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr int interval = 3 * 60 * 60 * 1000;
constexpr int limit = 4 * 1024 * 1024;
QString cachePath() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/clouds.jpg";
}
}

bool CloudMap::valid(const QByteArray &bytes) {
    if (bytes.size() > limit || !bytes.endsWith("\xff\xd9"))
        return false;
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "jpeg");
    reader.setAutoDetectImageFormat(false);
    return reader.size() == QSize(4096,2048) && !reader.read().isNull();
}

void CloudMap::showCache() {
    current = QUrl::fromLocalFile(cachePath());
    current.setQuery(QString::number(QFileInfo(cachePath()).lastModified().toMSecsSinceEpoch()));
    message = tr("Cloud map saved %1").arg(QFileInfo(cachePath()).lastModified().toString("ddd HH:mm"));
    emit changed();
}

void CloudMap::acquire() {
    if (++viewers != 1)
        return;
    if (!network) {
        network = new QNetworkAccessManager(this);
        timer.setSingleShot(true);
        timer.setTimerType(Qt::PreciseTimer);
        connect(&timer, &QTimer::timeout, this, &CloudMap::refresh);
    }
    QFile cache(cachePath());
    if (cache.open(QIODevice::ReadOnly) && valid(cache.read(limit+1))) {
        showCache();
        const auto age = cache.fileTime(QFile::FileModificationTime).msecsTo(QDateTime::currentDateTime());
        if (age >= 0 && age < interval) {
            timer.start(interval-age);
            return;
        }
    }
    refresh();
}

void CloudMap::release() {
    if (--viewers)
        return;
    timer.stop();
    if (reply)
        reply->abort();
    current = QUrl();
    message.clear();
    emit changed();
}

void CloudMap::refresh() {
    QNetworkRequest request(QUrl("https://clouds.matteason.co.uk/images/4096x2048/clouds.jpg"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(30000);
    reply = network->get(request);
    QTimer::singleShot(45000, reply, &QNetworkReply::abort);
    reply->setReadBufferSize(limit+1);
    connect(reply, &QNetworkReply::readyRead, this, [this] {
        data += reply->read(limit+1-data.size());
        if (data.size() > limit)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this] {
        auto *result = reply;
        reply = nullptr;
        result->deleteLater();
        const QByteArray bytes = std::exchange(data, {});
        if (!viewers)
            return;
        timer.start(interval);
        if (result->error() == QNetworkReply::NoError &&
            result->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200 &&
            valid(bytes) && QDir().mkpath(QFileInfo(cachePath()).absolutePath())) {
            QSaveFile file(cachePath());
            if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()) {
                showCache();
                return;
            }
        }
        message = current.isEmpty() ? tr("Update failed · using bundled clouds") :
                                      tr("Update failed · using cached clouds");
        emit changed();
    });
    message = tr("Updating cloud map…");
    emit changed();
}
