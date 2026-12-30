#include "orbit.h"
#include <QMatrix4x4>
#include <astronomy.h>
#include <cmath>

namespace {
struct Body {
    astro_body_t id;
    double radius;
};
// Column order also defines the material palette in sky.glsl.
constexpr Body bodies[] = {{BODY_SUN, 695700},     {BODY_MOON, 1737.4},  {BODY_EARTH, 6371},
                           {BODY_MERCURY, 2439.7}, {BODY_VENUS, 6051.8}, {BODY_MARS, 3389.5},
                           {BODY_JUPITER, 69911},  {BODY_SATURN, 58232}, {BODY_URANUS, 25362},
                           {BODY_NEPTUNE, 24622}};

QMatrix4x4 basis(QVector3D x, QVector3D y, QVector3D z) {
    QMatrix4x4 m;
    m.setColumn(0, QVector4D(x, 0));
    m.setColumn(1, QVector4D(y, 0));
    m.setColumn(2, QVector4D(z, 0));
    return m;
}

// Columns are east, north, prime meridian in J2000 equatorial coordinates.
QMatrix4x4 orientation(astro_body_t id, astro_time_t time) {
    if (id == BODY_EARTH) {
        auto r = Astronomy_Rotation_EQD_EQJ(&time);
        auto axis = [&](int i) { return QVector3D(r.rot[i][0], r.rot[i][1], r.rot[i][2]); };
        auto m = basis(axis(1), axis(2), axis(0));
        m.rotate(15 * Astronomy_SiderealTime(&time), 0, 1, 0);
        return m;
    }
    const auto a = Astronomy_RotationAxis(id, &time);
    const QVector3D pole(a.north.x, a.north.y, a.north.z);
    const double ra = qDegreesToRadians(a.ra * 15);
    const QVector3D node(-sin(ra), cos(ra), 0);
    auto m = basis(QVector3D::crossProduct(pole, node), pole, node);
    m.rotate(fmod(a.spin, 360.), 0, 1, 0);
    return m;
}
} // namespace

double Orbit::radiusKm(const QString &name) {
    const auto id = Astronomy_BodyCode(name.toLatin1().constData());
    for (const auto &b : bodies)
        if (b.id == id)
            return b.radius;
    return 0;
}

bool Orbit::validUtc(const QString &text) {
    auto date = QDateTime::fromString(text, Qt::ISODate);
    return text.endsWith('Z') && date.isValid() && date.date().year() >= 1900 && date.date().year() <= 2100;
}

QVariantMap Orbit::resolve(const QVariantMap &camera, const QVariantMap &o, QDateTime now, double elapsed,
                           double phase, double aspect) {
    auto get = [&](QString key) { return o.value(key).toDouble(); };
    auto field = [&](QString k) { return get(camera.value(k).toString()); };
    auto name = camera.value("body").toString();
    const auto id = Astronomy_BodyCode(name.toLatin1().constData());
    const double radius = radiusKm(name);
    if (!radius)
        return {};
    const auto epoch = QDateTime::fromString(o.value("utc").toString(), Qt::ISODate);
    if (get("timeMode") == 1)
        now = epoch;
    if (get("timeMode") == 2)
        now = epoch.addMSecs(qRound64(elapsed * 1000 * get("timeScale")));
    const auto last = QDateTime::fromString("2100-12-31T23:59:59Z", Qt::ISODate);
    now = qBound(QDateTime::fromString("1900-01-01T00:00:00Z", Qt::ISODate), now, last);
    const double seconds = epoch.msecsTo(now) / 1000.;
    const double days = (now.toMSecsSinceEpoch() - 946728000000LL) / 86400000.;
    auto time = Astronomy_TimeFromDays(days);
    const auto body = orientation(id, time);
    const double height = 1 + get("altitude") / radius;
    const int mode = int(get("orbitMode"));
    double lon = field("longitude"), lat = field("latitude");
    QMatrix4x4 meridian = body;
    if (mode == 2) {
        // Inertial circular orbit, ascending node at camera longitude.
        QMatrix4x4 plane;
        plane.rotate(lon, 0, 0, 1);
        plane.rotate(-lat, 0, 1, 0);
        plane.rotate(get("inclination"), 1, 0, 0);
        plane.rotate(get("orbitPhase") + 360 * fmod(seconds / (60 * get("orbitPeriod")), 1.), 0, 0, 1);
        const auto local = body.transposed().mapVector(plane.mapVector({1, 0, 0}));
        lon = qRadiansToDegrees(atan2(local.x(), local.z()));
        lat = qRadiansToDegrees(asin(qBound(-1.f, local.y(), 1.f)));
    }
    if (mode == 0 && field("spin") != 0) {
        // The legacy spin animates the texture under a stationary view.
        meridian = orientation(
            id, Astronomy_TimeFromDays((epoch.toMSecsSinceEpoch() - 946728000000LL) / 86400000.));
        meridian.rotate(lon, 0, 1, 0);
        lon -= field("spin") == 1 ? phase * 360 : now.time().msecsSinceStartOfDay() / 240000.;
    } else
        meridian.rotate(lon, 0, 1, 0);
    auto view = meridian;
    view.rotate(-lat, 1, 0, 0);
    const auto radial = view.mapVector({0, 0, 1});
    view.rotate(field("heading") + camera.value("northOffset").toDouble(), 0, 0, 1);
    view.rotate(field("tilt"), 1, 0, 0);
    const double scale = .5 * field("size") * qMin(1., aspect);
    const double focal = mode ? scale : 1.5 / qMax(.6, sin(qDegreesToRadians(field("tilt"))));
    const QVector3D observer =
        mode ? radial * height : radial + view.mapVector({0, 0, 1}) * (focal / scale);
    const auto origin = Astronomy_HelioVector(id, time);
    QMatrix4x4 objects[3];
    for (auto &m : objects)
        m.fill(0);
    QVector3D sun;
    for (int i = 0; i < 10; ++i) {
        auto b = bodies[i];
        if ((i > 0 && get("skyMode") != 2) || b.id == id || (i == 1 && !get("satellites")) ||
            (i >= 2 && !get("planets")))
            continue;
        const auto v = Astronomy_HelioVector(b.id, time);
        QVector3D relative =
            QVector3D(v.x - origin.x, v.y - origin.y, v.z - origin.z) * (KM_PER_AU / radius);
        if (i == 0)
            sun = meridian.transposed().mapVector(relative.normalized());
        objects[i / 4].setColumn(i % 4, QVector4D(relative - observer, b.radius / radius));
    }
    return {
        {"cameraToWorld", view},
        {"bodyToWorld", body},
        {"worldToEarth", get("skyMode") == 2 ? orientation(BODY_EARTH, time).transposed() : QMatrix4x4()},
        {"worldToMoon", get("skyMode") == 2 ? orientation(BODY_MOON, time).transposed() : QMatrix4x4()},
        {"observer", observer},
        {"direction", view.mapVector({0, 0, -1})},
        {"up", view.mapVector({0, 1, 0})},
        {"focal", focal},
        {"fov", qRadiansToDegrees(2 * atan(.5 / focal))},
        {"distance", mode ? height : 0.},
        {"longitude", lon},
        {"latitude", lat},
        {"sun", sun},
        {"utc", now},
        {"nearby", objects[0]},
        {"outer", objects[1]},
        {"ice", objects[2]}};
}
