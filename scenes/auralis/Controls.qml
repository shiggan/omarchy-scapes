import QtQuick
import QtQuick.Layouts
import "../shared"
import "qrc:/ui"

ColumnLayout {
    spacing: theme.style.section
    function pan(dx, dy) {
        editor.change({elevation: Math.max(-.25, Math.min(.45, editor.options.elevation + dy))})
    }
    function zoom(factor) {
        editor.change({kp: Math.max(0, Math.min(9, editor.options.kp + Math.sign(factor - 1)))})
    }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("Northern lights"), qsTr("Southern lights")]
        currentIndex: editor.options.south
        onActivated: i => editor.change({south:i})
    }
    Adjust { caption: qsTr("Activity · Kp"); key: "kp"; low: 0; high: 9; step: 1 }
    Note {
        text: qsTr("Kp measures global magnetic disturbance. Higher values bring brighter, faster curtains here.")
    }
    Adjust { caption: qsTr("Particle energy"); key: "particleEnergy"; low: 0; high: 1 }
    Note {
        text: qsTr("Oxygen glows red high up and green lower down. More energetic electrons reach denser air where nitrogen adds pink and violet fringes.")
    }
    Adjust { caption: qsTr("Haze"); key: "haze"; low: 0; high: 1 }
    Adjust { caption: qsTr("Moonlight"); key: "moonlight"; low: 0; high: 1 }
    Picker {
        Layout.fillWidth: true
        model: [qsTr("STEVE off"), qsTr("Occasional STEVE"), qsTr("Show STEVE now")]
        currentIndex: editor.options.steve
        onActivated: i => editor.change({steve:i})
    }
    Note {
        text: qsTr("STEVE is a separate mauve arc, sometimes accompanied by green pickets.")
    }
}
