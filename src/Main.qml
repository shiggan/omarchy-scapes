import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1152
    height: 720
    minimumWidth: 480
    minimumHeight: 320
    visible: false
    title: "Moonscape"
    color: "#030509"
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    Shortcut { sequence: "?"; enabled: !backend.wallpaper; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !backend.wallpaper; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; enabled: !backend.wallpaper; onActivated: backend.togglePause() }
    Shortcut { sequence: "Left"; enabled: !backend.wallpaper; onActivated: backend.seek(backend.phase - .125) }
    Shortcut { sequence: "Right"; enabled: !backend.wallpaper; onActivated: backend.seek(backend.phase + .125) }
    Shortcut { sequence: "N"; enabled: !backend.wallpaper; onActivated: backend.seek(0) }
    Shortcut { sequence: "F"; enabled: !backend.wallpaper; onActivated: backend.seek(.5) }

    Image { id: surface; visible: false; source: "qrc:/surface.jpg"; mipmap: true }
    Image { id: terrain; visible: false; source: "qrc:/terrain.png"; mipmap: true }
    ShaderEffect {
        anchors.fill: parent
        property real phase: backend.phase
        property real aspect: width / Math.max(1, height)
        property real diameter: backend.diameter
        property real earthshine: backend.earthshine
        property real stars: backend.stars
        property var albedo: surface
        property var relief: terrain
        fragmentShader: "qrc:/src/sky.frag.qsb"
        blending: false
        layer.enabled: backend.resolution.width > 0
        layer.textureSize: backend.resolution
        layer.smooth: true
        onStatusChanged: if (status === ShaderEffect.Error) {
            console.error(log)
            Qt.exit(1)
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Pause or resume") },
                    { keys: "←  →", action: qsTr("Step through phases") },
                    { keys: "N", action: qsTr("New moon") },
                    { keys: "F", action: qsTr("Full moon") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
