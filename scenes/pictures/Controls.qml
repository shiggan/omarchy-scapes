import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../shared"
import "qrc:/ui"
import "Files.js" as Files

ColumnLayout {
    spacing: theme.style.section
    id: controls
    readonly property var files: Files.files(editor.options.assignments)
    function validate() {
        const missing = editor.options.individual
            ? editor.panels.some(p => !Files.local(files[p.name]))
            : !Files.local(editor.options.picture)
        return missing ? qsTr("Choose a picture for every display before saving.") : ""
    }
    function pan(dx,dy) {
        editor.change({pictureX:Math.max(0, Math.min(1,editor.options.pictureX-dx)),
                       pictureY:Math.max(0, Math.min(1,editor.options.pictureY-dy))})
    }
    function zoom(factor) {
        editor.change({pictureZoom:Math.max(1,Math.min(6,editor.options.pictureZoom*factor))})
    }
    property string output
    Connections {
        target: filePicker
        function onOpenSelected(url) {
            if (!controls.output) editor.change({picture:url.toString()})
            else editor.change({assignments: JSON.stringify(Object.assign({},controls.files,{[controls.output]:url.toString()}))})
        }
        function onFailed(message) {
            editor.error = true
            editor.message = message
        }
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Span all displays"), qsTr("One per display")]
        currentIndex: editor.options.individual
        onActivated: i => editor.change({individual:i})
    }
    Repeater {
        model: editor.options.individual ? editor.panels.map(p => p.name) : [""]
        delegate: ColumnLayout {
            required property string modelData
            readonly property string path: modelData ? controls.files[modelData] || "" : editor.options.picture
            Layout.fillWidth: true
            ActionButton {
                Layout.fillWidth: true
                text: parent.modelData || qsTr("Choose panorama")
                onClicked: { controls.output = parent.modelData; filePicker.openPicture() }
            }
            Label {
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                text: parent.path.split("/").pop() || qsTr("Choose a picture")
            }
        }
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Fill and crop"), qsTr("Fit entire picture")]
        currentIndex: editor.options.pictureFit
        onActivated: i => editor.change({pictureFit:i, pictureZoom:1, pictureX:.5, pictureY:.5})
    }
    Adjust { caption: qsTr("Zoom"); key: "pictureZoom"; low: 1; high: 6 }
    Adjust { caption: qsTr("Horizontal crop"); key: "pictureX"; low: 0; high: 1 }
    Adjust { caption: qsTr("Vertical crop"); key: "pictureY"; low: 0; high: 1 }
    ActionButton { flat: true; text: qsTr("Reset framing"); onClicked: editor.change({pictureZoom:1,pictureX:.5,pictureY:.5}) }
}
