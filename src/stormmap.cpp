#include "stormmap.h"
#include <QDir>
#include <QImageReader>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <QTimeZone>
#include <cmath>
#include <hdf5.h>
#include <hdf5_hl.h>

namespace {
constexpr int hour = 3600000;
constexpr int maxBytes = 4*1024*1024;
const QSize mapSize(720,360);

QString cachePath() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/storms.png";
}

// Only read the three fixed, one-dimensional GLM arrays. Limit allocations
// independently of the compressed file size.
template<class T>
bool readColumn(hid_t file, const char *key, hid_t type, QList<T> &values) {
    H5L_info2_t link{};
    if (H5Lget_info2(file,key,&link,H5P_DEFAULT) < 0 || link.type != H5L_TYPE_HARD)
        return false;
    const hid_t dataset = H5Dopen2(file,key,H5P_DEFAULT);
    if (dataset < 0) return false;
    const hid_t space = H5Dget_space(dataset);
    const hid_t props = H5Dget_create_plist(dataset);
    hsize_t count = 0;
    bool ok = space >= 0 && props >= 0 && H5Sget_simple_extent_ndims(space) == 1 &&
              H5Sget_simple_extent_dims(space,&count,nullptr) == 1 && count <= 50000 &&
              H5Pget_external_count(props) == 0 && H5Pget_layout(props) != H5D_VIRTUAL;
    if (ok && count) {
        values.resize(count);
        ok = H5Dread(dataset,type,H5S_ALL,H5S_ALL,H5P_DEFAULT,values.data()) >= 0;
    }
    if (props >= 0) H5Pclose(props);
    if (space >= 0) H5Sclose(space);
    H5Dclose(dataset);
    return ok;
}
}

bool StormMap::addFlashes(QImage &map, const QByteArray &bytes) {
    if (map.size() != mapSize || map.format() != QImage::Format_Grayscale8 ||
        bytes.size() > maxBytes || !bytes.startsWith("\x89HDF\r\n\x1a\n"))
        return false;
    QList<float> lat, lon;
    QList<short> quality;
    bool ok = false;
    H5E_BEGIN_TRY {
        const hid_t file = H5LTopen_file_image(const_cast<char *>(bytes.constData()),bytes.size(),0);
        if (file >= 0) {
            ok = readColumn(file,"flash_lat",H5T_NATIVE_FLOAT,lat) &&
                 readColumn(file,"flash_lon",H5T_NATIVE_FLOAT,lon) &&
                 readColumn(file,"flash_quality_flag",H5T_NATIVE_SHORT,quality);
            H5Fclose(file);
        }
    } H5E_END_TRY;
    if (!ok || lat.size() != lon.size() || lat.size() != quality.size()) return false;

    // Spread detections into small neighbourhoods. Longitude wraps at the date line.
    for (int i = 0; i < lat.size(); ++i) {
        if (quality[i] || !(std::abs(lat[i]) <= 90 && std::abs(lon[i]) <= 180)) continue;
        int x = int((180+lon[i])*2), y = int((90-lat[i])*2);
        for (int row = qMax(0,y-5); row <= qMin(map.height()-1,y+5); ++row) {
            uchar *line = map.scanLine(row);
            for (int dx = -5; dx <= 5; ++dx) {
                int d2 = dx*dx + (row-y)*(row-y);
                if (d2 >= 25) continue;
                auto &pixel = line[(x+dx+map.width())%map.width()];
                pixel = qMin(255,pixel + 125 - 5*d2);
            }
        }
    }
    return true;
}

QStringList StormMap::samples(const QByteArray &xml, const QString &prefix, const QDateTime &now) {
    // S3 lists the hour chronologically. Sample the latest valid file and
    // two more at least four minutes apart. Ignore old or malformed listings.
    static const QRegularExpression name(
        R"(^OR_GLM-L2-LCFA_G(18|19)_s(\d{13})\d_e\d{14}_c\d{14}\.nc$)");
    QXmlStreamReader reader(xml);
    QStringList candidates, result;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement() && reader.name() == u"Key") {
            const auto key = reader.readElementText();
            if (key.startsWith(prefix) && name.match(key.mid(prefix.size())).hasMatch())
                candidates.append(key);
        }
    }
    if (reader.hasError()) return {};
    int previous = 4000;
    for (auto it = candidates.crbegin(); it != candidates.crend() && result.size() < 3; ++it) {
        const auto stamp = name.match(it->mid(prefix.size())).captured(2);
        const auto time = QTime::fromString(stamp.right(6),"HHmmss");
        if (!time.isValid()) continue;
        const int seconds = time.minute()*60 + time.second();
        const auto observed = QDateTime(QDate(stamp.left(4).toInt(),1,1).addDays(stamp.mid(4,3).toInt()-1),
                                        time,QTimeZone::UTC);
        if (observed.secsTo(now) < 0 || observed.secsTo(now) > 1800 || previous-seconds < 240)
            continue;
        previous = seconds;
        result.append(*it);
    }
    return result;
}

StormMap::StormMap() {
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    connect(&timer,&QTimer::timeout,this,&StormMap::refresh);
}

void StormMap::acquire(int hours) {
    if (++viewers == 1) setInterval(hours);
}

void StormMap::setInterval(int hours) {
    const int ms = hours == 1 ? hour : 3*hour;
    if (!viewers || interval == ms) return;
    interval = ms;
    if (!network) refresh();
}

void StormMap::release() {
    if (--viewers) return;
    timer.stop();
    delete network;
    network = nullptr;
    pending.clear();
    interval = 0;
    current = QUrl();
    message.clear();
    emit changed();
}

void StormMap::display(const QImage &map) {
    current = QUrl::fromLocalFile(cachePath());
    current.setQuery(map.text("updated"));
    message = tr("GOES samples %1 UTC · %2/6 files").arg(map.text("sample"),map.text("count"));
    emit changed();
}

void StormMap::refresh() {
    started = QDateTime::currentDateTimeUtc();
    QImageReader cache(cachePath(),"png");
    if (cache.size() == mapSize) {
        const auto map = cache.read();
        const auto age = started.toMSecsSinceEpoch()-map.text("updated").toLongLong();
        if (!map.isNull() && age >= 0 && age < interval) {
            timer.start(interval-age);
            display(map);
            return;
        }
    }
    activity = QImage(mapSize,QImage::Format_Grayscale8);
    activity.fill(0);
    received = 0;
    network = new QNetworkAccessManager(this);
    const auto date = started.addSecs(-10*60);
    const auto prefix = QString("GLM-L2-LCFA/%1/%2/%3/").arg(date.date().year())
        .arg(date.date().dayOfYear(),3,10,QChar('0')).arg(date.toString("HH"));
    for (int satellite : {18,19})
        pending.append(QUrl(QString("https://noaa-goes%1.s3.amazonaws.com/?list-type=2&prefix=%2")
                            .arg(satellite).arg(prefix)));
    message = tr("Checking NOAA storm areas…");
    emit changed();
    next();
}

void StormMap::next() {
    if (pending.isEmpty()) { finish(); return; }
    const QUrl url = pending.takeFirst();
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(15000);
    auto *reply = network->get(request);
    reply->setReadBufferSize(maxBytes+1);
    QTimer::singleShot(30000,reply,&QNetworkReply::abort);
    connect(reply,&QNetworkReply::readyRead,reply,[reply] {
        if (reply->bytesAvailable() > maxBytes) reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,reply,url] {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError &&
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200) {
            const auto bytes = reply->read(maxBytes+1);
            if (url.hasQuery() && bytes.size() <= 256*1024) {
                const auto prefix = url.query().section("prefix=",1);
                for (const auto &key : samples(bytes,prefix,started))
                    pending.append(url.resolved(QUrl(key)));
            } else if (!url.hasQuery() && addFlashes(activity,bytes)) {
                ++received;
                const auto stamp = url.path().section("_s",1).left(13);
                if (stamp > activity.text("stamp")) activity.setText("stamp",stamp);
            }
        }
        next();
    });
}

void StormMap::finish() {
    network->deleteLater();
    network = nullptr;
    timer.start(interval);
    if (received && QDir().mkpath(QFileInfo(cachePath()).absolutePath())) {
        const auto stamp = activity.text("stamp");
        activity.setText("sample",stamp.mid(7,2)+":"+stamp.mid(9,2));
        activity.setText("updated",QString::number(started.toMSecsSinceEpoch()));
        activity.setText("count",QString::number(received));
        QSaveFile file(cachePath());
        if (file.open(QIODevice::WriteOnly) && activity.save(&file,"PNG") && file.commit()) {
            display(activity);
            return;
        }
    }
    current = QUrl();
    message = tr("No recent storm data · flashes paused");
    emit changed();
}
