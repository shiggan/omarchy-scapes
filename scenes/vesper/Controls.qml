import QtQuick
import QtQuick.Layouts
import "../shared"
import "qrc:/ui"

ColumnLayout {
    spacing: theme.style.section
    function pan(dx, dy) {
        editor.change({lightX: Math.max(0,Math.min(1,editor.options.lightX+dx)),
                       lightY: Math.max(0,Math.min(1,editor.options.lightY+dy))})
    }
    function zoom(factor) {
        editor.change({mistScale: Math.max(.3, Math.min(4, editor.options.mistScale*factor))})
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Moonstone"), qsTr("Embers"), qsTr("Sea glass"), qsTr("Orchid")]
        currentIndex: editor.options.mistPalette
        onActivated: i => editor.change({mistPalette:i})
    }
    RowLayout {
        ActionButton {
            Layout.fillWidth: true
            text: qsTr("Silk")
            onClicked: editor.change({density:.48, wisps:.94, curl:.42, drift:.43, mistScale:1.25, motes:.16})
        }
        ActionButton {
            Layout.fillWidth: true
            text: qsTr("Fog")
            onClicked: editor.change({density:.86, wisps:.12, curl:.3, drift:.2, mistScale:1.55, motes:0})
        }
        ActionButton {
            Layout.fillWidth: true
            text: qsTr("Eddy")
            onClicked: editor.change({density:.57, wisps:.72, curl:.92, drift:-.68, mistScale:.74, motes:.88})
        }
    }
    Adjust { caption: qsTr("Density"); key: "density"; low: 0; high: 1 }
    Adjust { caption: qsTr("Wisps"); key: "wisps"; low: 0; high: 1 }
    Adjust { caption: qsTr("Swirl"); key: "curl"; low: 0; high: 1 }
    Adjust { caption: qsTr("Drift · left to right"); key: "drift"; low: -1; high: 1 }
    Adjust { caption: qsTr("Scale"); key: "mistScale"; low: .3; high: 4 }
    Adjust { caption: qsTr("Floating motes"); key: "motes"; low: 0; high: 1 }
    ActionButton { flat: true; text: qsTr("Centre light"); onClicked: editor.change({lightX:.5,lightY:.5}) }
}
