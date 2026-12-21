import QtQuick

Rectangle {
    required property var control
    property bool primary: false
    property bool subtle: false
    property bool selected: false
    property bool pressed: control.down
    property bool focused: control.visualFocus
    readonly property string token: focused ? "focus" : control.hovered ? "hover-cursor"
                                          : selected ? "selected" : "normal"
    radius: theme.radius
    color: primary ? Qt.tint(theme.accent, Qt.alpha(theme.accentForeground, pressed ? .22 : control.hovered ? .10 : 0))
                   : pressed ? theme.style.pressed : subtle && token === "normal" ? "transparent" : theme.style[token]
    border.width: (primary || subtle) && token === "normal" ? 0 : theme.style[token + "Width"]
    border.color: theme.style[token + "Border"]
}
