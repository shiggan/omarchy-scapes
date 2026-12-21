// Theme watching follows Omacut (MIT, David Heinemeier Hansson).
#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {

// Without Omarchy: a dark surface and Omarchy's fallback yellow.
const QHash<QString, QColor> &fallbackColors() {
    static const QHash<QString, QColor> colors{
        {"accent", QColor("#FFD60A")},  {"background", QColor("#0e0e10")}, {"foreground", QColor("#e6e6e9")},
        {"selection", QColor("#3a3a40")}, {"muted", QColor("#5c5c66")},    {"red", QColor("#f7768e")},
        {"green", QColor("#9ece6a")},   {"yellow", QColor("#e0af68")},     {"orange", QColor("#ff9e64")},
        {"blue", QColor("#7aa2f7")},    {"magenta", QColor("#bb9af7")},    {"cyan", QColor("#7dcfff")},
    };
    return colors;
}

// Older and hand-made themes name some colors differently. Each key takes the
// first of its other names the theme has, in the order omarchy-theme-color
// (Omarchy's full resolver) tries them.
const QList<QStringList> &aliases() {
    static const QList<QStringList> aliases{
        {"background", "bg", "color0"}, {"foreground", "fg", "color7"}, {"red", "color1"},
        {"green", "color2"}, {"yellow", "color3"}, {"blue", "color4"}, {"magenta", "color5", "purple"},
        {"cyan", "color6"}, {"muted", "color8", "dark_foreground"},
        {"selection", "selection_background", "color8", "background"}, {"orange", "yellow"},
    };
    return aliases;
}

double luminance(const QColor &c) {
    auto linear = [](double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); };
    return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
}

} // namespace

Theme::Theme(const QString &directory, QObject *parent, const QString &hyprctl, const QString &hyprlandEvents)
    : QObject(parent),
      m_directory(directory.isEmpty() ? QDir::homePath() + "/.local/state/omarchy/current" : directory) {
    m_shellConfig = (directory.isEmpty() ? QDir::homePath() + "/.config/omarchy" : directory) + "/shell.toml";
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(80);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_debounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_debounce.start(); });
    connect(&m_debounce, &QTimer::timeout, this, &Theme::reload);

    // Corners follow Hyprland's effective rounding, which themes and personal
    // overrides can both set, so ask hyprctl rather than reading its config.
    // Without Hyprland the corners stay sharp, like Omarchy's default.
    const bool hyprland = directory.isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
    m_hyprctl = !hyprctl.isEmpty() ? hyprctl : hyprland ? QStandardPaths::findExecutable("hyprctl") : QString();
    m_roundingTimeout.setSingleShot(true);
    m_roundingTimeout.setInterval(500);
    connect(&m_roundingTimeout, &QTimer::timeout, &m_roundingProcess, &QProcess::kill);
    connect(&m_roundingProcess, &QProcess::errorOccurred, this, [this] { m_roundingTimeout.stop(); });
    connect(&m_roundingProcess, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_roundingTimeout.stop();
        const auto value = QJsonDocument::fromJson(m_roundingProcess.readAllStandardOutput()).object().value("int");
        if (code == 0 && status == QProcess::NormalExit && value.isDouble() && value.toInt(-1) >= 0
            && value.toInt() != m_radius) {
            m_radius = value.toInt();
            emit changed();
        }
        if (m_roundingAgain) {
            m_roundingAgain = false;
            refreshRounding();
        }
    });

    // Hyprland announces a reload on its event socket once the new values are
    // in effect (a theme switch, the user's own config), so ask again then
    // rather than polling.
    const QString events = !hyprlandEvents.isEmpty() ? hyprlandEvents
                         : hyprland ? qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/"
                                          + qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket2.sock"
                                    : QString();
    connect(&m_events, &QLocalSocket::readyRead, this, [this] {
        while (m_events.canReadLine())
            if (m_events.readLine().startsWith("configreloaded>>"))
                refreshRounding();
    });
    // Asked again on every connection, since a reload may have come between.
    connect(&m_events, &QLocalSocket::connected, this, [this] {
        m_reconnect.setInterval(1000);
        refreshRounding();
    });
    // A socket that can't be reached or drops is tried again, less often each time.
    m_reconnect.setSingleShot(true);
    m_reconnect.setInterval(1000);
    connect(&m_events, &QLocalSocket::disconnected, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_events, &QLocalSocket::errorOccurred, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_reconnect, &QTimer::timeout, this, [this, events] {
        m_reconnect.setInterval(std::min(m_reconnect.interval() * 2, 60000));
        m_events.abort();
        m_events.connectToServer(events, QIODevice::ReadOnly);
    });
    if (!events.isEmpty())
        m_events.connectToServer(events, QIODevice::ReadOnly);
    refreshRounding();
    reload();
}

Theme::~Theme() {
    // Nothing reconnects or asks again while the members go.
    m_events.disconnect();
    m_roundingProcess.disconnect();
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingProcess.kill();
        m_roundingProcess.waitForFinished(1000);
    }
}

void Theme::refreshRounding() {
    if (m_hyprctl.isEmpty())
        return;
    // A query still running may have read the value from before the reload.
    if (m_roundingProcess.state() != QProcess::NotRunning) {
        m_roundingAgain = true;
        return;
    }
    m_roundingProcess.start(m_hyprctl, {"-j", "getoption", "decoration:rounding"});
    m_roundingTimeout.start();
}

// Every `key = "#rrggbb"` in a colors.toml, quoted or bare, with or without a
// trailing comment, and whether the theme is light: its `mode`, a light.mode
// file beside it, or failing both a light background, as Omarchy decides it.
Theme::Palette Theme::readThemeColors(const QString &path) {
    Palette palette;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return palette;
    static const QRegularExpression entry(R"re(^\s*([a-z0-9_]+)\s*=\s*(["']?)(#[0-9a-fA-F]{6}|light|dark)\2\s*(#.*)?$)re");
    QHash<QString, QString> modes;
    while (!file.atEnd()) {
        const auto match = entry.match(QString::fromUtf8(file.readLine()).trimmed());
        if (!match.hasMatch())
            continue;
        const QString key = match.captured(1), value = match.captured(3);
        if (value.startsWith('#'))
            palette.colors.insert(key, QColor(value));
        else
            modes.insert(key, value);
    }
    for (const QStringList &names : aliases())
        for (const QString &name : names.mid(1))
            if (!palette.colors.contains(names.first()) && palette.colors.contains(name))
                palette.colors.insert(names.first(), palette.colors.value(name));

    QString mode = modes.value("mode", modes.value("theme_type"));
    if (mode.isEmpty() && QFileInfo::exists(QFileInfo(path).absolutePath() + "/light.mode"))
        mode = "light";
    if (mode.isEmpty() && palette.colors.contains("background")) {
        const QColor background = palette.colors.value("background");
        mode = background.red() + background.green() + background.blue() > 382 ? "light" : "dark";
    }
    palette.light = mode == "light";
    return palette;
}

QColor Theme::color(const QString &key) const {
    if (const auto it = m_colors.constFind(key); it != m_colors.constEnd())
        return *it;
    return fallbackColors().value(key, fallbackColors().value("foreground"));
}

QVariantMap Theme::colors() const {
    QVariantMap colors;
    for (auto it = fallbackColors().begin(); it != fallbackColors().end(); ++it)
        colors.insert(it.key(), it.value());
    for (auto it = m_colors.begin(); it != m_colors.end(); ++it)
        colors.insert(it.key(), it.value());
    return colors;
}

// Black or white, whichever reads on the accent (WCAG relative luminance).
QColor Theme::accentForeground() const {
    return luminance(accent()) > .179 ? QColor("black") : QColor("white");
}

void Theme::reload() {
    const auto paths = m_watcher.files() + m_watcher.directories();
    if (!paths.isEmpty())
        m_watcher.removePaths(paths);

    // A theme switch replaces symlinks and files, so watch the parents too and
    // re-arm after every change. Watching the nearest existing ancestor means
    // installing Omarchy later works without restarting the app.
    QString ancestor = m_directory;
    while (!QFileInfo::exists(ancestor) && ancestor != "/")
        ancestor = QFileInfo(ancestor).absolutePath();
    QStringList candidates{ancestor, QFileInfo(ancestor).absolutePath(), m_directory,
                           m_directory + "/theme", m_directory + "/theme/colors.toml",
                           m_directory + "/theme/shell.toml", QFileInfo(m_shellConfig).absolutePath(), m_shellConfig};
    candidates.removeDuplicates();
    for (const auto &path : candidates)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);

    const Palette palette = readThemeColors(m_directory + "/theme/colors.toml");
    const bool light = palette.colors.isEmpty() ? false : palette.light;
    // Like Omarchy's Commons/Color.qml, overlay individual user keys on
    // the theme. A quoted colour can contain # before a trailing comment.
    QHash<QString, QString> shell;
    static const QRegularExpression group(R"(^\[([\w-]+)\]\s*(?:#.*)?$)");
    static const QRegularExpression entry(R"re(^([\w-]+)\s*=\s*(?:["']([^"']+)["']|([^#]+?))\s*(?:#.*)?$)re");
    for (const auto &path : {m_directory + "/theme/shell.toml", m_shellConfig}) {
        QFile input(path);
        if (!input.open(QIODevice::ReadOnly))
            continue;
        QString section;
        while (!input.atEnd()) {
            const auto line = QString::fromUtf8(input.readLine()).trimmed();
            if (line.startsWith('[')) {
                section = group.match(line).captured(1);
                continue;
            }
            const auto match = entry.match(line);
            if (!section.isEmpty() && match.hasMatch())
                shell.insert(section + "." + match.captured(1), match.captured(2) + match.captured(3));
        }
    }
    if (palette.colors != m_colors || light != m_light || shell != m_shell) {
        m_shell = shell;
        m_colors = palette.colors;
        m_light = light;
        emit changed();
    }
}

// Defaults follow Omarchy's Commons/Style.qml. Keep these in the desktop
// client so a theme change doesn't require a running Quickshell instance.
int Theme::textSize() const {
    const int body = m_shell.value("font.body").toInt();
    const int base = m_shell.value("font.base-size").toInt();
    return body > 0 ? body : base > 0 ? base : 12;
}

QVariantMap Theme::style() const {
    QVariantMap result;
    auto number = [&](const QString &key, double fallback) {
        bool ok;
        const auto value = m_shell.value(key).toDouble(&ok);
        return ok && std::isfinite(value) && value >= 0 ? value : fallback;
    };
    const double base = std::max(1., number("font.base-size", 12));
    const bool scaled = !QStringList{"false", "no", "0", "off"}.contains(
        m_shell.value("spacing.scale-with-font").toLower());
    const double scale = number("spacing.scale", 1) * (scaled ? base / 12 : 1);
    auto space = [&](QString key, double fallback) {
        return qRound(number("spacing." + key, scale * fallback));
    };
    result["heading"] = qRound(number("font.heading", base * 4 / 3));
    result["gap"] = space("control-gap", 8);
    result["padding"] = space("control-padding-x", 10);
    result["panel"] = space("panel-padding", 18);
    result["section"] = space("panel-gap", 14);
    result["height"] = std::max(textSize() + 6, space("control-height", 28));
    auto resolve = [&](QString value, QColor fallback) {
        if (value == "urgent") return color("red");
        if (value == "text") return foreground();
        if (value == "hyprland.active-border") {
            const auto border = QColor::fromString(m_shell.value(value));
            return border.isValid() ? border : accent();
        }
        // Omarchy appends alpha to RGB. QColor expects it before RGB.
        if (value.startsWith('#') && value.size() == 9)
            value = "#" + value.right(2) + value.mid(1, 6);
        if (value == "accent" || value == "foreground" || value == "background") return color(value);
        const auto c = QColor::fromString(value);
        return c.isValid() ? c : fallback;
    };
    auto alpha = [](QColor c, double a) {
        c.setAlphaF(c.alphaF() * std::clamp(a, 0., 1.));
        return c;
    };
    auto state = [&](QString name, double fill, double border, int width) {
        const QString prefix = "controls." + name + "-";
        const bool inheritHover = name == "pressed" || name == "focus";
        const auto fallback = inheritHover ? resolve(m_shell.value("controls.hover-cursor-color"), foreground())
                                           : foreground();
        const auto tone = resolve(m_shell.value(prefix + "color"), fallback);
        result[name] = alpha(tone, number(prefix + "fill-alpha", fill));
        result[name + "Border"] = alpha(resolve(m_shell.value(prefix + "border"), tone),
                                        number(prefix + "border-alpha", border));
        result[name + "Width"] = qRound(number(prefix + "border-width", width));
    };
    state("normal", .04, .4, 1);
    state("hover-cursor", .08, .25, result["normalWidth"].toInt());
    state("focus", number("controls.hover-cursor-fill-alpha", .08),
          number("controls.hover-cursor-border-alpha", .25), result["hover-cursorWidth"].toInt());
    state("selected", .18, 1, 0);
    state("pressed", .22, 0, 0);
    state("selection", .35, 0, 0);
    result["popup"] = alpha(resolve(m_shell.value("popups.background"), background()),
                            number("popups.background-alpha", 1));
    result["popupText"] = resolve(m_shell.value("popups.text"), foreground());
    result["popupBorder"] = alpha(resolve(m_shell.value("popups.border"), accent()),
                                  number("popups.border-alpha", 1));
    result["popupWidth"] = qRound(number("popups.border-width", 1));
    return result;
}
