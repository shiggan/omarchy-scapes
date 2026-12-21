import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

TextField {
    id: field
    implicitHeight: theme.style.height
    padding: 8
    topPadding: 2; bottomPadding: 2
    Material.roundedScale: theme.radius
    color: theme.foreground
    font.pixelSize: theme.textSize
    selectByMouse: true
    selectionColor: theme.style.selection
    selectedTextColor: theme.foreground
    background: Chrome {
        control: field
        focused: field.activeFocus
        pressed: false
        radius: Math.min(4, theme.radius)
    }
}
