import QtQuick

ShaderEffect {
    id: effect
    anchors.fill: parent
    readonly property var opts: scene.options
    readonly property var keys: backend.catalog[opts.scene].camera
    readonly property var pose: scene.pose
    property real aspect: scene.aspect
    property vector4d viewport: scene.viewport
    property real turn: scene.turn
    property point center: Qt.point(opts[keys.x], opts[keys.y])
    property real diameter: opts[keys.size]
    property real heading: opts[keys.heading] + (keys.northOffset || 0)
    property real tilt: opts[keys.tilt]
    property real longitude: pose.longitude
    property real latitude: pose.latitude
    property matrix4x4 cameraToWorld: pose.cameraToWorld
    property matrix4x4 nearby: pose.nearby
    property matrix4x4 outerBodies: pose.outer
    property matrix4x4 ice: pose.ice
    property vector3d solarDirection: pose.sun
    property real physicalLight: opts.physicalLight
    property real orbitDistance: pose.distance
    property real focal: pose.focal
    property real magnitude: opts.magnitude
    property real stars: opts[keys.brightness]
    property real milkyWay: opts.milkyWay
    property real skyMode: opts.skyMode === 2 && atlas.status !== Image.Ready ? 1 : opts.skyMode
    property matrix4x4 worldToEarth: pose.worldToEarth
    property matrix4x4 worldToMoon: pose.worldToMoon
    property var earthMap: planet
    property var moonMap: satellite
    Image {
        id: planet
        visible: false
        sourceSize.width: 1024
        mipmap: true
        source: effect.skyMode === 2 && effect.opts.planets && effect.keys.body !== "Earth" ? "../earthscape/day.jpg" : ""
    }
    Image {
        id: satellite
        visible: false
        sourceSize.width: 1024
        mipmap: true
        source: effect.skyMode === 2 && effect.opts.satellites && effect.keys.body !== "Moon" ? "../moonscape/surface.jpg" : ""
    }
    property var starMap: atlas
    Image {
        id: atlas
        visible: false
        smooth: false
        source: effect.opts.skyMode === 2 ? "stars.png" : ""
    }
    blending: false
    onStatusChanged: if (status === ShaderEffect.Error) {
        console.error(log)
        Qt.exit(1)
    }
}
