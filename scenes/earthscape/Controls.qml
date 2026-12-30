import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../shared"
import "qrc:/ui"

CelestialControls {
    sceneId: "earthscape"
    ActionButton {
        Layout.fillWidth: true
        text: qsTr("Pacific orbit")
        onClicked: {
            const size = Math.min(30, Math.max(4, aspect*aspect/2) / Math.min(1,aspect))
            editor.change({earthX:.5, earthY:.16+size*.5*Math.min(1,aspect), earthSize:size,
                           earthTilt:0, earthHeading:0, longitude:153, latitude:-26,
                           orbitMode:0, sunMode:1, sunAngle:85, earthSpin:0})
        }
    }
    Picker {
        Layout.fillWidth: true
        visible: editor.options.orbitMode === 0
        model: [qsTr("Fixed region"), qsTr("Rotate per cycle"), qsTr("Rotate every 24 hours")]
        currentIndex: editor.options.earthSpin
        onActivated: i => editor.change({earthSpin:i})
    }
    Picker {
        Layout.fillWidth: true
        visible: !editor.options.physicalLight
        model: [qsTr("Full daylight"), qsTr("Fixed shadow"), qsTr("Moving shadow"), qsTr("Real sunlight")]
        currentIndex: editor.options.sunMode
        onActivated: i => editor.change({sunMode:i})
    }
    Adjust { visible: !editor.options.physicalLight && [1,2].includes(editor.options.sunMode); caption: qsTr("Sun angle (°)"); key: "sunAngle"; low: -180; high: 180; step: 1 }
    Adjust { visible: !!editor.options.physicalLight || editor.options.sunMode !== 0; caption: qsTr("Twilight width"); key: "twilight"; low: .01; high: .5 }
    Adjust { visible: !!editor.options.physicalLight || editor.options.sunMode !== 0; caption: qsTr("City lights"); key: "cityLights"; low: 0; high: 2 }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("No clouds"), qsTr("Bundled clouds"), qsTr("Drifting clouds"), qsTr("Live clouds · online")]
        currentIndex: editor.options.cloudMode
        onActivated: i => editor.change({cloudMode:i})
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: qsTr("Live downloads a global map from clouds.matteason.co.uk every 3 hours. The provider sees your IP address. Contains modified EUMETSAT data.")
    }
    Label {
        Layout.fillWidth: true
        visible: editor.options.cloudMode === 3
        wrapMode: Text.Wrap
        text: backend.clouds.status
    }
    Adjust { visible: editor.options.cloudMode !== 0; caption: qsTr("Cloud opacity"); key: "cloudOpacity"; low: 0; high: 1 }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Lightning off"), qsTr("Atmospheric lightning"), qsTr("NOAA storm areas · online")]
        currentIndex: editor.options.lightning
        onActivated: i => editor.change({lightning:i})
    }
    ColumnLayout {
        visible: editor.options.lightning > 0
        Picker {
            Layout.fillWidth: true
            visible: editor.options.lightning === 2
            model: [qsTr("Refresh every 3 hours"), qsTr("Refresh hourly")]
            currentIndex: editor.options.hourlyStorms
            onActivated: i => editor.change({hourlyStorms:i})
        }
        Label {
            Layout.fillWidth: true
            visible: editor.options.lightning === 2
            wrapMode: Text.Wrap
            text: qsTr("Downloads GOES samples from NOAA on AWS. Flashes are simulated around recent detections in the Americas and Pacific.") + "\n" + backend.storms.status
        }
        spacing: theme.style.section
        Label {
            Layout.fillWidth: true
            visible: editor.options.lightning === 1 || editor.options.cloudMode === 0 || editor.options.cloudOpacity === 0
            wrapMode: Text.Wrap
            text: editor.options.cloudMode === 0 || editor.options.cloudOpacity === 0
                  ? qsTr("Enable visible clouds to see lightning.")
                  : qsTr("Simulated flashes follow the clouds and are brightest at night.")
        }
        Adjust { caption: qsTr("Flash brightness"); key: "flashBrightness"; low: 0; high: 1 }
        Adjust { caption: qsTr("Flash frequency"); key: "flashFrequency"; low: 0; high: 1 }
        Adjust { caption: qsTr("Storm coverage"); key: "stormCoverage"; low: 0; high: 1 }
    }
    Adjust { caption: qsTr("Atmosphere"); key: "atmosphere"; low: 0; high: 2 }
}
