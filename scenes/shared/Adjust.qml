import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: adjust
    required property string caption
    required property string key
    required property real low
    required property real high
    property bool logarithmic: false
    property real step: .01
    Layout.fillWidth: true
    spacing: 1
    RowLayout {
        Label {
            text: adjust.caption
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Label {
            text: Number(editor.options[adjust.key]).toLocaleString(editor.numberLocale, 'f', adjust.step === 1 ? 0 : 2)
            color: theme.foreground
            font.weight: Font.DemiBold
        }
    }
    Slider {
        id: slider
        Layout.fillWidth: true
        implicitHeight: Math.max(24, theme.textSize * 2)
        padding: 0
        from: adjust.logarithmic ? Math.log(adjust.low) : adjust.low
        to: adjust.logarithmic ? Math.log(adjust.high) : adjust.high
        stepSize: adjust.logarithmic ? 0 : adjust.step
        value: adjust.logarithmic ? Math.log(editor.options[adjust.key]) : editor.options[adjust.key]
        Accessible.name: adjust.caption
        onMoved: {
            editor.change({[adjust.key]: adjust.logarithmic ? Math.round(Math.exp(value)) : value})
            if (adjust.key === "phase") backend.seek(value)
        }
        background: Rectangle {
            x: slider.leftPadding
            y: Math.round((slider.height - height)/2)
            width: slider.availableWidth
            height: Math.max(4, Math.round(theme.style.height * .11))
            radius: Math.min(2,theme.radius)
            color: theme.style.selected
            Rectangle {
                height: parent.height
                anchors.left: parent.left
                width: parent.width * slider.position
                radius: parent.radius
                color: theme.foreground
            }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition * (slider.availableWidth-width)
            y: (slider.height-height)/2
            width: Math.max(14, Math.round(theme.style.height * .38))
            height: width; radius: width/2
            color: slider.visualFocus ? theme.accent : theme.foreground
            border.width: slider.visualFocus ? 2 : 0
            border.color: theme.foreground
        }
    }
}
