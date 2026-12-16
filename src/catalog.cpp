#include "catalog.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QUrl>

const Catalog &Catalog::get() {
    static const Catalog catalog = [] {
        Catalog result;
        QDir dir(QCoreApplication::applicationDirPath());
        if (!dir.cd("scenes") && !dir.cd("../share/scapes/scenes"))
            qFatal("Cannot locate Scapes scene packages");
        for (const auto &id : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString base = dir.absoluteFilePath(id) + "/";
            QFile manifest(base + "scene.json");
            if (!manifest.open(QIODevice::ReadOnly))
                continue;
            auto scene = QJsonDocument::fromJson(manifest.readAll()).toVariant().toMap();
            scene["url"] = QUrl::fromLocalFile(base).toString();
            const auto fields = scene.value("parameters").toMap();
            for (auto it = fields.begin(); it != fields.end(); ++it) {
                const auto spec = it.value().toList();
                if (result.parameters.contains(it.key()) || (spec.size() != 1 && spec.size() != 3))
                    qFatal("Invalid or duplicate scene setting %s", qPrintable(it.key()));
                result.parameters.insert(it.key(), spec);
                result.defaults.insert(it.key(), spec.first());
            }
            if (result.initial.isEmpty() || scene.value("default").toBool())
                result.initial = id;
            result.scenes.insert(id, scene);
        }
        if (result.scenes.isEmpty())
            qFatal("No Scapes scene packages installed");
        return result;
    }();
    return catalog;
}
