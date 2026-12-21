import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Label {
    Layout.fillWidth: true
    font.pixelSize: theme.textSize
    color: Qt.tint(theme.background, Qt.alpha(theme.foreground, .74))
    wrapMode: Text.Wrap
    lineHeight: 1.15
}
