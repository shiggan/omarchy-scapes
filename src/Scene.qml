import QtQuick
import "Layout.js" as Geometry

Item {
    id: root
    required property var panel
    required property rect canvas
    required property var options
    property bool compensate: false
    property bool fullSize: false

    Image { id: surface; visible: false; source: "qrc:/surface.jpg"; mipmap: true }
    Image { id: terrain; visible: false; source: "qrc:/terrain.png"; mipmap: true }
    ShaderEffect {
        anchors.fill: parent
        property real phase: backend.phase
        property real aspect: root.canvas.width / Math.max(1, root.canvas.height)
        property vector4d viewport: Geometry.viewport(root.panel, root.canvas)
        property point center: Qt.point(root.options.centerX, root.options.centerY)
        property real angle: root.options.angle
        property real turn: root.compensate ? root.panel.rotation : 0
        property real diameter: root.options.diameter
        property real earthshine: root.options.earthshine
        property real stars: root.options.stars
        property var albedo: surface
        property var relief: terrain
        fragmentShader: "qrc:/src/sky.frag.qsb"
        blending: false
        layer.enabled: root.fullSize && backend.resolution.width > 0
        layer.textureSize: backend.resolution
        layer.smooth: true
        onStatusChanged: if (status === ShaderEffect.Error) {
            console.error(log)
            Qt.exit(1)
        }
    }

}
