import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ColumnLayout {
    id: adjust
    required property string caption
    required property string key
    required property real low
    required property real high
    property real step: .01
    Layout.fillWidth: true
    spacing: 0
    RowLayout {
        Label { text: adjust.caption; Layout.fillWidth: true }
        Label { text: Number(editor.options[adjust.key]).toFixed(adjust.step === 1 ? 0 : 2); color: theme.accent }
    }
    Slider {
        Layout.fillWidth: true
        from: parent.low; to: parent.high; stepSize: parent.step
        value: editor.options[parent.key]
        onMoved: {
            editor.change({[parent.key]: value})
            if (parent.key === "phase") backend.seek(value)
            if (parent.key === "fps") backend.setTiming(editor.options.duration, value)
        }
    }
}

