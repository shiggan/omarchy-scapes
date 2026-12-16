import QtQuick

ShaderEffect {
    property real phase: scene.phase
    property real aspect: scene.aspect
    property vector4d viewport: scene.viewport
    property real turn: scene.turn
    property real kp: scene.options.kp
    property real particleEnergy: scene.options.particleEnergy
    property real south: scene.options.south
    property real moonlight: scene.options.moonlight
    property real haze: scene.options.haze
    property real elevation: scene.options.elevation
    property real steve: scene.options.steve
    fragmentShader: "sky.frag.qsb"
    blending: false
    onStatusChanged: if (status === ShaderEffect.Error) {
        console.error(log)
        Qt.exit(1)
    }
}
