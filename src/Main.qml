import "Layout.js" as Geometry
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
    title: backend.catalog[backend.options.scene].name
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

    property string outputName
    readonly property var output: backend.wallpaper
        ? backend.panels.find(p => p.name === outputName) : null
    Scene {
        anchors.fill: parent
        options: backend.options
        panel: win.output || {x: 0, y: 0, width: width, height: height, rotation: 0}
        canvas: win.output ? Geometry.bounds(backend.panels) : Qt.rect(0, 0, width, height)
        compensate: backend.wallpaper
        fullSize: true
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
