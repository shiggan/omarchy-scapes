import QtQuick
import "Files.js" as Files
import "qrc:/Layout.js" as Geometry

Item {
    id: root
    readonly property var opts: scene.options
    readonly property var files: Files.files(opts.assignments)
    readonly property bool output: scene.compensate
    readonly property rect bounds: !output && opts.individual && scene.fullSize
        ? Geometry.bounds(scene.panels) : scene.canvas
    readonly property bool swap: scene.turn % 180 !== 0

    // Rotate the entire crop back to the output's native orientation.
    Item {
        id: frame
        anchors.centerIn: parent
        width: root.swap ? root.height : root.width
        height: root.swap ? root.width : root.height
        rotation: -scene.turn
        clip: true

        Item {
            id: desktop
            width: frame.width / scene.viewport.z
            height: frame.height / scene.viewport.w
            x: -scene.viewport.x * width
            y: -scene.viewport.y * height
            Repeater {
                model: !root.opts.individual ? [scene.canvas] : root.output ? [scene.panel] : scene.panels
                delegate: Rectangle {
                    id: box
                    required property var modelData
                    readonly property string file: root.opts.individual ? root.files[modelData.name] || "" : root.opts.picture
                    x: (modelData.x-root.bounds.x)*desktop.width/root.bounds.width
                    y: (modelData.y-root.bounds.y)*desktop.height/root.bounds.height
                    width: modelData.width*desktop.width/root.bounds.width
                    height: modelData.height*desktop.height/root.bounds.height
                    color: !root.output && (!file || photo.status === Image.Error) ? theme.background : "#06080d"
                    clip: true
                    Image {
                        id: photo
                        source: Files.local(box.file)
                        asynchronous: true
                        autoTransform: true
                        mipmap: true
                        readonly property real sx: box.width/Math.max(1, implicitWidth)
                        readonly property real sy: box.height/Math.max(1, implicitHeight)
                        readonly property real factor: (root.opts.pictureFit ? Math.min(sx,sy) : Math.max(sx,sy))*root.opts.pictureZoom
                        width: implicitWidth*factor
                        height: implicitHeight*factor
                        x: (box.width-width)*root.opts.pictureX
                        y: (box.height-height)*root.opts.pictureY
                    }
                    Text {
                        visible: !root.output && (photo.status === Image.Null || photo.status === Image.Error)
                        anchors.centerIn: parent
                        color: theme.foreground
                        text: photo.status === Image.Error ? qsTr("Could not load picture") : qsTr("Choose a picture")
                    }
                }
            }
        }
    }
}
