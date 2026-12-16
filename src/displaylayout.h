#pragma once

#include <QVariantList>

// Coordinates describe the visible panels in a common plane, in logical
// pixels by default. A custom layout affects only the scene.
namespace DisplayLayout {
QVariantList detected();
QVariantList measuredRow(int gap);
bool valid(const QVariantList &panels);
QVariantList resolve(const QVariantList &saved, const QVariantList &connected);
} // namespace DisplayLayout
