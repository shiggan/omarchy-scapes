#pragma once
#include <QVariantMap>

struct Catalog {
    QVariantMap scenes;
    QVariantMap parameters;
    QVariantMap defaults;
    static const Catalog &get();
};
