import QtQuick
import QtQuick.Layouts
import "qrc:/ui"

ColumnLayout {
    required property string sceneId
    // Keep the outgoing controls bound to their own keys during scene changes.
    readonly property var fields: backend.catalog[sceneId].camera
    readonly property var camera: editor.camera
    readonly property real aspect: camera.aspect
    spacing: theme.style.section
    RowLayout {
        ActionButton { Layout.fillWidth: true; text: qsTr("Reset view"); onClicked: camera.resetView() }
        ActionButton { objectName: "horizon"; Layout.fillWidth: true; text: qsTr("Horizon"); onClicked: camera.horizon() }
    }
    Adjust { caption: qsTr("Zoom"); key: fields.size; low: .05; high: 32 }
    Adjust { caption: qsTr("Tilt (°)"); key: fields.tilt; low: 0; high: 85; step: 1 }
    Adjust { caption: qsTr("Heading (°)"); key: fields.heading; low: -180; high: 180; step: 1 }
    Adjust { caption: qsTr("Longitude (°)"); key: fields.longitude; low: -180; high: 180; step: 1 }
    Adjust { caption: qsTr("Latitude (°)"); key: fields.latitude; low: -90; high: 90; step: 1 }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Original camera"), qsTr("Fixed region · perspective"), qsTr("Free orbit")]
        currentIndex: editor.options.orbitMode
        onActivated: i => editor.change({orbitMode:i})
    }
    Note {
        visible: editor.options.orbitMode !== 0
        text: qsTr("Zoom changes the field of view. Altitude moves the observer and changes parallax.")
    }
    Adjust { visible: editor.options.orbitMode !== 0; caption: qsTr("Altitude (km)"); key: "altitude"; logarithmic: true; low: 10; high: 500000; step: 1 }
    ColumnLayout {
        visible: editor.options.orbitMode === 2
        Adjust { caption: qsTr("Inclination (°)"); key: "inclination"; low: -90; high: 90; step: 1 }
        Adjust { caption: qsTr("Starting orbit angle (°)"); key: "orbitPhase"; low: -180; high: 180; step: 1 }
        Adjust { caption: qsTr("Period (minutes)"); key: "orbitPeriod"; logarithmic: true; low: 1; high: 43200; step: 1 }
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Sky off"), qsTr("Procedural sky"), qsTr("Astronomical sky")]
        currentIndex: editor.options.skyMode
        onActivated: i => editor.change({skyMode:i})
    }
    Adjust { visible: editor.options.skyMode !== 0; caption: qsTr("Stars"); key: fields.brightness; low: 0; high: 3 }
    ColumnLayout {
        visible: editor.options.skyMode === 2
        Adjust { caption: qsTr("Limiting magnitude"); key: "magnitude"; low: 0; high: 6.5; step: .1 }
        Adjust { caption: qsTr("Milky Way"); key: "milkyWay"; low: 0; high: 2 }
        Picker {
            Layout.fillWidth: true
            model: [qsTr("Hide planets"), qsTr("Show planets")]
            currentIndex: editor.options.planets
            onActivated: i => editor.change({planets:i})
        }
        Picker {
            Layout.fillWidth: true
            model: [qsTr("Hide satellites"), qsTr("Show satellites")]
            currentIndex: editor.options.satellites
            onActivated: i => editor.change({satellites:i})
        }
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Artistic lighting"), qsTr("Physical sunlight")]
        currentIndex: editor.options.physicalLight
        onActivated: i => editor.change({physicalLight:i})
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Real-time UTC"), qsTr("Fixed UTC"), qsTr("Accelerated UTC")]
        currentIndex: editor.options.timeMode
        onActivated: i => editor.change({timeMode:i})
    }
    ColumnLayout {
        visible: editor.options.timeMode !== 0 || editor.options.orbitMode === 2
        Note { text: qsTr("UTC epoch · 1900–2100") }
        Field {
            id: epoch
            Layout.fillWidth: true
            text: editor.options.utc
            onEditingFinished: {
                if (backend.validUtc(text)) editor.change({utc:text})
                else text = Qt.binding(() => editor.options.utc)
            }
        }
        Note { visible: !backend.validUtc(epoch.text); text: qsTr("Use UTC format 2025-01-01T00:00:00Z") }
        Adjust { visible: editor.options.timeMode === 2; caption: qsTr("Time multiplier"); key: "timeScale"; logarithmic: true; low: 1; high: 86400; step: 1 }
    }
}
