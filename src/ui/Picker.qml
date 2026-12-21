import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

ComboBox {
    id: picker
    implicitHeight: theme.style.height
    topInset: 0; bottomInset: 0
    topPadding: 0; bottomPadding: 0
    leftPadding: mirrored ? 30 : theme.style.padding
    rightPadding: mirrored ? theme.style.padding : 30
    font.pixelSize: theme.textSize
    background: Chrome { control: picker }
    contentItem: Label {
        text: picker.displayText
        font: picker.font
        verticalAlignment: Text.AlignVCenter
        color: theme.foreground
        elide: Text.ElideRight
    }
    indicator: Item {
        x: picker.mirrored ? 10 : picker.width - 20
        anchors.verticalCenter: parent.verticalCenter
        width: 10; height: 10
        Repeater {
            model: 2
            Rectangle {
                required property int index
                x: index * 4; y: 4
                width: 6; height: 1.5
                color: theme.foreground
                rotation: index ? -45 : 45
            }
        }
    }
    delegate: ItemDelegate {
        id: option
        required property int index
        required property var modelData
        width: picker.width - 2*theme.style.popupWidth
        height: picker.height
        contentItem: Label {
            text: option.modelData
            color: theme.style.popupText
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            font.pixelSize: theme.textSize
        }
        background: Rectangle {
            color: option.index === picker.highlightedIndex ? theme.style.selected : "transparent"
            radius: Math.min(4, theme.radius)
        }
    }
    popup: Popup {
        y: picker.height + 3
        width: picker.width
        padding: theme.style.popupWidth
        implicitHeight: Math.min(list.contentHeight + 2*theme.style.popupWidth, Math.max(160, picker.height * 7))
        margins: 8
        background: Rectangle {
            color: theme.style.popup
            border.color: theme.style.popupBorder
            border.width: theme.style.popupWidth
            radius: theme.radius
        }
        contentItem: ListView {
            id: list
            clip: true
            model: picker.delegateModel
            currentIndex: picker.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }
    }
}
