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
    readonly property bool celestial: !!backend.catalog[options.scene].camera?.sky
    readonly property real seconds: !celestial || options.timeMode === 0 ? backend.playbackSeconds :
                                    options.timeMode === 1 ? 0 : backend.playbackSeconds * options.timeScale
    readonly property real phase: !celestial || options.timeMode === 0 ? backend.phase :
                                  (options.phase + seconds / options.duration) % 1
    property var pose
    Binding on pose {
        when: host.celestial
        value: host.celestial ? backend.pose(host.options, host.aspect, host.phase) : null
        restoreMode: Binding.RestoreNone
    }
    source: backend.catalog[options.scene].url + "Scene.qml"
    layer.enabled: fullSize && backend.resolution.width > 0 && !backend.catalog[options.scene].still
    layer.textureSize: backend.resolution
    layer.smooth: true
    onStatusChanged: if (status === Loader.Error) Qt.exit(1)
}
