import QtQuick
import QtQuick.Layouts
import "../shared"
import "qrc:/ui"

CelestialControls {
    sceneId: "moonscape"
    ActionButton {
        Layout.fillWidth: true
        objectName: "half"
        text: qsTr("Top half")
        onClicked: editor.change({orbitMode:0, centerX:.5, centerY:1, moonTilt:0, diameter: Math.min(32, Math.max(1,aspect))})
    }
    Adjust { visible: !editor.options.physicalLight; caption: qsTr("Starting phase"); key: "phase"; low: 0; high: 1 }
    Adjust { caption: qsTr("Earthshine"); key: "earthshine"; low: 0; high: 1 }
}
