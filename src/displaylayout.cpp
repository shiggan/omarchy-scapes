#include "displaylayout.h"
#include <algorithm>
#include <QGuiApplication>
#include <QScreen>
#include <QSet>

QVariantList DisplayLayout::detected() {
    QVariantList result;
    for (auto *screen : QGuiApplication::screens()) {
        const QRect r = screen->geometry();
        result.append(QVariantMap{{"name", screen->name()},
                                  {"x", r.x()},
                                  {"y", r.y()},
                                  {"width", r.width()},
                                  {"height", r.height()},
                                  {"rotation", 0}});
    }
    return result;
}

bool DisplayLayout::valid(const QVariantList &panels) {
    QSet<QString> names;
    for (const auto &entry : panels) {
        const auto panel = entry.toMap();
        const auto name = panel.value("name").toString();
        if (name.isEmpty() || names.contains(name))
            return false;
        names.insert(name);
        for (const QString key : {"x", "y", "width", "height", "rotation"}) {
            const auto value = panel.value(key);
            bool ok;
            const int n = value.toInt(&ok);
            if (!ok || value.toDouble() != n || n < -100000 || n > 100000)
                return false;
            if ((key == "width" || key == "height") && n < 1)
                return false;
            if (key == "rotation" && (n < 0 || n >= 360 || n % 90))
                return false;
        }
    }
    return true;
}

QVariantList DisplayLayout::resolve(const QVariantList &saved, const QVariantList &connected) {
    // A different set of connectors might otherwise overlap or leave holes.
    if (saved.size() != connected.size())
        return connected;
    QVariantList result;
    for (const auto &screen : connected) {
        for (const auto &panel : saved)
            if (panel.toMap().value("name") == screen.toMap().value("name"))
                result.append(panel);
    }
    return result.size() == connected.size() ? result : connected;
}

QVariantList DisplayLayout::measuredRow(int gap) {
    auto screens = QGuiApplication::screens();
    std::stable_sort(screens.begin(), screens.end(), [](QScreen *a, QScreen *b) {
        return a->geometry().left() < b->geometry().left();
    });
    QVariantList result;
    int x = 0;
    for (auto *screen : screens) {
        auto size = screen->physicalSize().toSize();
        if (size.isEmpty())
            size = screen->size() * (25.4 / 96);
        if ((screen->geometry().width() < screen->geometry().height()) != (size.width() < size.height()))
            size.transpose();
        result.append(QVariantMap{{"name", screen->name()}, {"x", x}, {"y", 0},
                                  {"width", size.width()}, {"height", size.height()},
                                  {"rotation", 0}, {"unit", "mm"}});
        x += size.width() + gap;
    }
    return result;
}
