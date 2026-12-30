import QtQuick
import "../shared"

Item {
    id: earth
    readonly property var opts: scene.options
    // Decode a smaller mip chain in the editor and on smaller globes.
    readonly property int detail: !scene.fullSize || opts.earthSize*Math.min(width/scene.viewport.z,height/scene.viewport.w) < 1200 ? 4096 : 8192
    readonly property bool live: opts.cloudMode === 3
    // All outputs share one download. Release it when the last view goes away.
    Loader {
        active: earth.live
        sourceComponent: Component {
            QtObject {
                Component.onCompleted: backend.clouds.acquire()
                Component.onDestruction: backend.clouds.release()
            }
        }
    }
    readonly property bool observed: opts.lightning === 2
    Loader {
        active: earth.observed
        sourceComponent: Component {
            QtObject {
                property int hours: earth.opts.hourlyStorms === 1 ? 1 : 3
                onHoursChanged: backend.storms.setInterval(hours)
                Component.onCompleted: backend.storms.acquire(hours)
                Component.onDestruction: backend.storms.release()
            }
        }
    }
    Image {
        id: storms
        visible: false
        source: earth.observed ? backend.storms.url : ""
    }
    Image { id: day; visible: false; source: "day.jpg"; sourceSize.width: earth.detail; mipmap: true }
    Image { id: lights; visible: false; source: "lights.jpg"; sourceSize.width: earth.detail; mipmap: true }
    Image {
        id: clouds
        visible: false
        source: earth.live && backend.clouds.url.toString() ? backend.clouds.url : "clouds.jpg"
        mipmap: true
    }
    CelestialEffect {
        physicalLight: earth.opts.physicalLight || (sunMode === 3 && earth.opts.timeMode !== 0) ? 1 : 0
        property real sunMode: earth.opts.sunMode
        property real sunAngle: sunMode === 3 ? backend.solar.y - longitude :
                                earth.opts.sunAngle - (sunMode === 2 ? 360*scene.phase : 0)
        property real declination: sunMode === 3 ? backend.solar.z : 0
        property real twilight: earth.opts.twilight
        property real cityLights: earth.opts.cityLights
        property real atmosphere: earth.opts.atmosphere
        property real drift: earth.opts.cloudMode === 2 ? scene.phase : 0
        property real opacityCloud: earth.opts.cloudMode === 0 ? 0 : earth.opts.cloudOpacity
        property real observed: earth.observed ? 1 : 0
        property var stormMap: storms.status === Image.Ready ? storms : clouds
        property real flashBrightness: (earth.opts.lightning === 1 || (earth.observed && storms.status === Image.Ready))
                                       && opacityCloud > 0
                                       && earth.opts.flashFrequency > 0 && earth.opts.stormCoverage > 0
                                       ? earth.opts.flashBrightness : 0
        property real flashFrequency: earth.opts.flashFrequency
        property real stormCoverage: earth.opts.stormCoverage
        property real stormTime: flashBrightness > 0 ? scene.seconds % 65536 : 0
        property var surface: day
        property var night: lights
        property var weather: clouds
        fragmentShader: "earth.frag.qsb"
    }
}
