import QtQuick

// Shared by the editor and standalone preview. The supplied item is the
// complete panorama, including the gaps between display rectangles.
MouseArea {
    id: camera
    objectName: "celestialCamera"
    required property Item composition
    required property var opts
    required property var description
    required property bool interactive
    signal edited(var fields, string gesture)
    readonly property var keys: description.camera || ({})
    readonly property string xKey: keys.x || ""
    readonly property string yKey: keys.y || ""
    readonly property string sizeKey: keys.size || ""
    readonly property string longitudeKey: keys.longitude || ""
    readonly property string latitudeKey: keys.latitude || ""
    readonly property string headingKey: keys.heading || ""
    readonly property string tiltKey: keys.tilt || ""
    readonly property real northOffset: keys.northOffset || 0
    readonly property real aspect: composition.width / Math.max(1,composition.height)
    readonly property var specs: description.parameters
    readonly property real radius: .5 * (opts[sizeKey] || 1) * Math.min(1,aspect)
    property point start
    property int button
    property int mods
    enabled: !!description.camera && interactive
    anchors.fill: parent
    acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
    Shortcut { sequence: "R"; enabled: camera.enabled; onActivated: camera.resetView() }
    Shortcut { sequence: "H"; enabled: camera.enabled; onActivated: camera.horizon() }
    onPressed: mouse => {
        button = mouse.button
        mods = mouse.modifiers
        start = Qt.point(mouse.x,mouse.y)
    }
    onPositionChanged: mouse => {
        if (!pressed) return
        navigate((mouse.x-start.x)/composition.width, (mouse.y-start.y)/composition.height, button, mods)
        start = Qt.point(mouse.x,mouse.y)
    }
    onWheel: wheel => {
        const point = composition.mapFromItem(camera,wheel.x,wheel.y)
        const ticks = wheel.angleDelta.y/120 || wheel.pixelDelta.y/60
        zoom(Math.pow(1.1,ticks),point.x/composition.width,point.y/composition.height)
    }

    function clamp(key, v) { return Math.max(specs[key][1],Math.min(specs[key][2],v)) }
    function wrap(v) { return v-360*Math.floor((v+180)/360) }
    function resetView() {
        const fields = {}
        for (const key of [xKey,yKey,sizeKey,longitudeKey,latitudeKey,tiltKey,headingKey])
            fields[key] = specs[key][0]
        if (keys.sky) Object.assign(fields,{orbitMode:0, inclination:30, orbitPeriod:120, orbitPhase:0, altitude:6000})
        edited(fields,"")
    }
    function horizon() {
        if (keys.sky && opts.orbitMode) {
            const limb = Math.asin(keys.radius/(keys.radius+opts.altitude))*180/Math.PI
            edited({[xKey]:.5,[yKey]:.5,[sizeKey]:clamp(sizeKey,Math.max(2,aspect)),[tiltKey]:Math.min(85,limb)},"")
            return
        }
        edited({[xKey]:.5, [yKey]:.5, [sizeKey]:clamp(sizeKey,Math.max(4.5,aspect*aspect*1.1)/Math.min(1,aspect)), [tiltKey]:74},"")
    }
    function navigate(dx,dy,button,mods) {
        if (button === Qt.RightButton) {
            edited({[xKey]:clamp(xKey,opts[xKey]+dx), [yKey]:clamp(yKey,opts[yKey]+dy)}, "move")
        } else if (button === Qt.MiddleButton || (mods & Qt.ShiftModifier)) {
            edited({[tiltKey]:clamp(tiltKey,opts[tiltKey]-dy*120),
                           [headingKey]:wrap(opts[headingKey]+dx*180)}, "tilt")
        } else {
            // Move the surface with the hand, even when north is sideways.
            const angle = (opts[headingKey]+northOffset)*Math.PI/180
            const speed = 180/Math.PI / radius
            const east = dx*aspect*Math.cos(angle)+dy*Math.sin(angle)
            const north = dx*aspect*Math.sin(angle)-dy*Math.cos(angle)
            const parallel = Math.max(.15,Math.cos(opts[latitudeKey]*Math.PI/180))
            edited({[longitudeKey]:wrap(opts[longitudeKey]-east*speed/parallel),
                           [latitudeKey]:clamp(latitudeKey,opts[latitudeKey]-north*speed)}, "rotate")
        }
    }
    function zoom(factor, px, py) {
        const size = clamp(sizeKey,opts[sizeKey]*factor)
        const ratio = size/opts[sizeKey]
        // Reproject the hit at its new perspective depth. In empty sky
        // just change magnification around the globe's own anchor.
        const t = opts[tiltKey]*Math.PI/180
        const s = Math.sin(t), c = Math.cos(t)
        const x = (px-opts[xKey])*aspect, y = opts[yKey]-py
        if (keys.sky && opts.orbitMode) {
            edited({[sizeKey]:size, [xKey]:clamp(xKey,px-x*ratio/aspect), [yKey]:clamp(yKey,py+y*ratio)}, "zoom")
            return
        }
        const k = s/1.5
        const bx = x/radius, by = y/radius+s
        const a = 1+k*k*(x*x+y*y)
        const b = k*(x*bx+y*by)-c
        const disc = b*b-a*(bx*bx+by*by+c*c-1)
        const fields = {[sizeKey]:size}
        if (disc >= 0) {
            const depth = (-b-Math.sqrt(disc))/a
            const scale = ratio*(1+k*depth)/(1+ratio*k*depth)
            if (scale > 0) {
                fields[xKey] = clamp(xKey,px-x*scale/aspect)
                fields[yKey] = clamp(yKey,py+y*scale)
            }
        }
        edited(fields, "zoom")
    }
}
