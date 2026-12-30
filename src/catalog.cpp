#include "catalog.h"
#include "orbit.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QUrl>

const Catalog &Catalog::get() {
    static const Catalog catalog = [] {
        Catalog result;
        QDir dir(QCoreApplication::applicationDirPath());
        bool hasSky = false;
        if (!dir.cd("scenes") && !dir.cd("../share/scapes/scenes"))
            qFatal("Cannot locate Scapes scene packages");
        for (const auto &id : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString base = dir.absoluteFilePath(id) + "/";
            QFile manifest(base + "scene.json");
            if (!manifest.open(QIODevice::ReadOnly))
                continue;
            auto scene = QJsonDocument::fromJson(manifest.readAll()).toVariant().toMap();
            scene["url"] = QUrl::fromLocalFile(base).toString();
            auto camera = scene["camera"].toMap();
            if (camera["sky"].toBool()) {
                const auto radius = Orbit::radiusKm(camera["body"].toString());
                if (!radius) qFatal("Unknown camera body");
                camera["radius"] = radius;
                scene["camera"] = camera;
            }
            auto fields = scene.value("parameters").toMap();
            if (!hasSky && scene["camera"].toMap()["sky"].toBool()) {
                QFile shared(dir.absoluteFilePath("shared/sky.json"));
                if (!shared.open(QIODevice::ReadOnly)) qFatal("Missing sky settings");
                const auto sky = QJsonDocument::fromJson(shared.readAll()).toVariant().toMap();
                for (auto it = sky.begin(); it != sky.end(); ++it) {
                    if (fields.contains(it.key())) qFatal("Duplicate sky setting");
                    fields.insert(it.key(), it.value());
                }
                hasSky = true;
            }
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
