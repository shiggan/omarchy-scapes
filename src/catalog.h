#pragma once
#include <QVariantMap>

struct Catalog {
    QString initial;
    QVariantMap scenes;
    QVariantMap parameters;
    QVariantMap defaults;
    static const Catalog &get();
};
