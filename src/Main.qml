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
    color: theme.background
    font.family: "monospace"
    font.pixelSize: theme.textSize
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    readonly property bool animated: !backend.catalog[backend.options.scene].still
    readonly property var activeScene: renderer.item
    readonly property var shortcuts: activeScene?.shortcuts || []
    Shortcut { sequence: "?"; enabled: !backend.wallpaper; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !backend.wallpaper; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; enabled: !backend.wallpaper && win.animated; onActivated: backend.togglePause() }
    Shortcut { sequence: "Left"; enabled: !backend.wallpaper && win.animated; onActivated: backend.seek(backend.phase - .125) }
    Shortcut { sequence: "Right"; enabled: !backend.wallpaper && win.animated; onActivated: backend.seek(backend.phase + .125) }
    Instantiator {
        model: win.shortcuts
        delegate: Shortcut {
            required property var modelData
            sequence: modelData.keys
            enabled: !backend.wallpaper
            onActivated: backend.seek(modelData.phase)
        }
    }

    property string outputName
    readonly property var output: backend.wallpaper
        ? backend.panels.find(p => p.name === outputName) : null
    Scene {
        id: renderer
        objectName: "renderer"
        anchors.fill: parent
        options: backend.options
        panel: win.output || {x: 0, y: 0, width: width, height: height, rotation: 0}
        canvas: win.output ? Geometry.bounds(backend.panels) : Qt.rect(0, 0, width, height)
        compensate: backend.wallpaper
        fullSize: true
    }

    CelestialCamera {
        id: navigation
        composition: renderer
        opts: renderer.options
        description: backend.catalog[backend.options.scene]
        interactive: !backend.wallpaper && !help.visible
        onEdited: fields => renderer.options = Object.assign({},renderer.options,fields)
    }
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        Overlay.modal: Rectangle { color: Qt.alpha(theme.background, .72) }
        padding: theme.style.panel
        background: Rectangle {
            color: theme.style.popup
            border.color: theme.style.popupBorder
            border.width: theme.style.popupWidth
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: (win.animated ? [
                    { keys: "Space", action: qsTr("Pause or resume") },
                    { keys: "←  →", action: qsTr("Step through phases") }
                ] : []).concat(win.shortcuts, navigation.description.camera ? [
                    { keys: "H", action: qsTr("Horizon") },
                    { keys: "R", action: qsTr("Reset view") }
                ] : [], [
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ])
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: theme.textSize * 6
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
