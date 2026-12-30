import QtQuick
import "../shared"

Item {
    readonly property var shortcuts: [
        { keys: "N", action: qsTr("New moon"), phase: 0 },
        { keys: "F", action: qsTr("Full moon"), phase: .5 }
    ]
    Image { id: surface; visible: false; source: "surface.jpg"; mipmap: true }
    Image { id: terrain; visible: false; source: "terrain.png"; mipmap: true }
    CelestialEffect {
        property real phase: scene.phase
        property real earthshine: scene.options.earthshine
        property var albedo: surface
        property var relief: terrain
        fragmentShader: "sky.frag.qsb"
    }
}
