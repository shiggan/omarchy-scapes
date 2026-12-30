import QtQuick
import "Layout.js" as Geometry

Item {
    id: stage
    required property var panels
    required property color accent
    required property color maskColor
    required property bool arranging
    required property bool reveal
    property int selected: 0
    readonly property alias composition: scene
    property alias content: scene.data
    readonly property rect canvas: Geometry.bounds(panels)
    readonly property real fit: Math.max(.001, Math.min((width-64)/frame.width, (height-84)/frame.height))
    property rect frame: canvas
    signal moved(int index, int left, int top)
    signal panned(real dx, real dy)
    signal zoomed(real factor)
    clip: true

    Item {
        id: scene
        x: (stage.width-stage.frame.width*stage.fit)/2 + (stage.canvas.x-stage.frame.x)*stage.fit
        y: (stage.height-stage.frame.height*stage.fit)/2 + (stage.canvas.y-stage.frame.y)*stage.fit
        width: stage.canvas.width*stage.fit
        height: stage.canvas.height*stage.fit
    }
    Canvas {
        id: mask
        anchors.fill: scene
        opacity: stage.reveal ? .5 : 1
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = stage.maskColor
            ctx.fillRect(0, 0, width, height)
            for (const p of stage.panels)
                ctx.clearRect((p.x-stage.canvas.x)*stage.fit, (p.y-stage.canvas.y)*stage.fit,
                              p.width*stage.fit, p.height*stage.fit)
        }
        Connections {
            target: stage
            function onPanelsChanged() { mask.requestPaint() }
            function onMaskColorChanged() { mask.requestPaint() }
            function onFitChanged() { mask.requestPaint() }
        }
    }
    Repeater {
        model: stage.panels.length
        Rectangle {
            id: displayBox
            required property int index
            readonly property var panel: stage.panels[index]
            x: scene.x + (panel.x-stage.canvas.x)*stage.fit
            y: scene.y + (panel.y-stage.canvas.y)*stage.fit
            width: panel.width*stage.fit
            height: panel.height*stage.fit
            color: "transparent"
            border.width: stage.arranging && index === stage.selected ? 2 : 1
            border.color: border.width === 2 ? stage.accent : theme.style.normalBorder
            Text {
                visible: stage.arranging
                x: 10; y: 8
                color: theme.foreground
                style: Text.Outline
                styleColor: theme.background
                text: (parent.panel.name || qsTr("Display %1").arg(displayBox.index+1)) + "   " + parent.panel.rotation + "°"
            }
        }
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        property point start
        property var original
        onPressed: mouse => {
            start = Qt.point(mouse.x, mouse.y)
            if (!stage.arranging) return
            const x = (mouse.x-scene.x)/stage.fit + stage.canvas.x
            const y = (mouse.y-scene.y)/stage.fit + stage.canvas.y
            const i = stage.panels.findIndex(p => x>=p.x && x<p.x+p.width && y>=p.y && y<p.y+p.height)
            if (i < 0) { mouse.accepted = false; return }
            stage.selected = i
            original = stage.panels[i]
            stage.frame = stage.canvas
        }
        onPositionChanged: mouse => {
            if (!pressed) return
            if (stage.arranging) {
                stage.moved(stage.selected, Math.round(original.x+(mouse.x-start.x)/stage.fit),
                            Math.round(original.y+(mouse.y-start.y)/stage.fit))
            } else {
                stage.panned((mouse.x-start.x)/scene.width, (mouse.y-start.y)/scene.height)
                start = Qt.point(mouse.x, mouse.y)
            }
        }
        function refit() { stage.frame = Qt.binding(() => stage.canvas) }
        onReleased: refit()
        onCanceled: refit()
        onWheel: wheel => { if (!stage.arranging) stage.zoomed(Math.pow(1.1, wheel.angleDelta.y/120)) }
    }
}
