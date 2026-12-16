import QtQuick


Item {
    readonly property var shortcuts: [
        { keys: "N", action: qsTr("New moon"), phase: 0 },
        { keys: "F", action: qsTr("Full moon"), phase: .5 }
    ]
    Image { id: surface; visible: false; source: "surface.jpg"; mipmap: true }
    Image { id: terrain; visible: false; source: "terrain.png"; mipmap: true }
    ShaderEffect {
        anchors.fill: parent
        property real phase: scene.phase
        property real aspect: scene.aspect
        property vector4d viewport: scene.viewport
        property point center: Qt.point(scene.options.centerX, scene.options.centerY)
        property real angle: scene.options.angle
        property real turn: scene.turn
        property real diameter: scene.options.diameter
        property real earthshine: scene.options.earthshine
        property real stars: scene.options.stars
        property var albedo: surface
        property var relief: terrain
        fragmentShader: "sky.frag.qsb"
        blending: false
        onStatusChanged: if (status === ShaderEffect.Error) {
            console.error(log)
            Qt.exit(1)
        }
    }

}
