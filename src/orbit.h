#pragma once
#include <QDateTime>
#include <QVariantMap>

namespace Orbit {
double radiusKm(const QString &name);
bool validUtc(const QString &text);
QVariantMap resolve(const QVariantMap &camera, const QVariantMap &options, QDateTime now, double elapsed,
                    double phase, double aspect);
} // namespace Orbit
