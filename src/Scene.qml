import QtQuick
import "Layout.js" as Geometry

Loader {
    id: host
    required property var panel
    required property rect canvas
    required property var options
    property var panels: backend.panels
    property bool compensate: false
    property bool fullSize: false
    readonly property var scene: host
    readonly property real aspect: canvas.width / Math.max(1, canvas.height)
    readonly property vector4d viewport: Geometry.viewport(panel, canvas)
    readonly property real turn: compensate ? panel.rotation : 0
    readonly property real phase: backend.phase
    source: backend.catalog[options.scene].url + "Scene.qml"
    layer.enabled: fullSize && backend.resolution.width > 0 && !backend.catalog[options.scene].still
    layer.textureSize: backend.resolution
    layer.smooth: true
    onStatusChanged: if (status === Loader.Error) Qt.exit(1)
}
