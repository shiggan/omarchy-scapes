import QtQuick
import QtQuick.Controls

Button {
    id: button
    implicitHeight: theme.style.height
    implicitWidth: Math.max(implicitContentWidth + 2*theme.style.padding + 4, 34)
    leftPadding: theme.style.padding; rightPadding: theme.style.padding
    topPadding: 0; bottomPadding: 0
    topInset: 0; bottomInset: 0
    opacity: enabled ? 1 : .45
    background: Chrome { control: button; primary: button.highlighted; subtle: button.flat }
    contentItem: Label {
        text: button.text
        color: button.highlighted ? theme.accentForeground : theme.foreground
        font.pixelSize: theme.textSize
        font.weight: button.highlighted ? Font.DemiBold : Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
