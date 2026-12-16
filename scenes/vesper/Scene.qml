import QtQuick

ShaderEffect {
    property real phase: scene.phase
    property real aspect: scene.aspect
    property vector4d viewport: scene.viewport
    property real turn: scene.turn
    property real mistPalette: scene.options.mistPalette
    property real density: scene.options.density
    property real curl: scene.options.curl
    property real wisps: scene.options.wisps
    property real drift: scene.options.drift
    property real mistScale: scene.options.mistScale
    property real motes: scene.options.motes
    property real lightX: scene.options.lightX
    property real lightY: scene.options.lightY
    fragmentShader: "sky.frag.qsb"
    blending: false
    onStatusChanged: if (status === ShaderEffect.Error) {
        console.error(log)
        Qt.exit(1)
    }
}
