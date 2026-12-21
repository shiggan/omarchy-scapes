import QtQuick
import QtQuick.Layouts
import "../shared"
import "qrc:/ui"

ColumnLayout {
    spacing: theme.style.section
    function pan(dx, dy) {
        editor.change({centerX: Math.max(-10, Math.min(10, editor.options.centerX+dx)),
                       centerY: Math.max(-10, Math.min(10, editor.options.centerY+dy))})
    }
    function zoom(factor) {
        editor.change({diameter: Math.max(.05, Math.min(32, editor.options.diameter*factor))})
    }
    RowLayout {
        ActionButton { Layout.fillWidth: true; text: qsTr("Centre"); onClicked: editor.change({centerX:.5, centerY:.5, diameter:.64, angle:0}) }
        ActionButton {
            Layout.fillWidth: true
            objectName: "half"
            text: qsTr("Top half")
            onClicked: editor.change({centerX:.5, centerY:1, diameter: Math.min(32, editor.canvas.width/Math.min(editor.canvas.width,editor.canvas.height))})
        }
    }
    Adjust { caption: qsTr("Diameter"); key: "diameter"; low: .05; high: Math.max(5, editor.options.diameter) }
    Adjust { caption: qsTr("Rotation (°)"); key: "angle"; low: -360; high: 360; step: 1 }
    Adjust { caption: qsTr("Starting phase"); key: "phase"; low: 0; high: 1 }
    Adjust { caption: qsTr("Earthshine"); key: "earthshine"; low: 0; high: 1 }
    Adjust { caption: qsTr("Stars"); key: "stars"; low: 0; high: 3 }
}
