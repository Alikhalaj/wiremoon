import QtQuick
import QtQuick.Controls

// A button in one of three weights: quiet, primary, or dangerous.
AbstractButton {
    id: button

    property bool primary: false
    property bool danger: false
    readonly property color dangerColor: theme.light ? "#C62828" : "#FF6B6B"
    readonly property color ink: danger ? dangerColor : theme.foreground

    implicitHeight: 36
    implicitWidth: Math.max(64, label.implicitWidth + 28)
    focusPolicy: Qt.NoFocus
    opacity: enabled ? 1 : 0.45

    background: Rectangle {
        radius: theme.radius
        color: button.primary
               ? (button.down ? Qt.darker(theme.accent, 1.2) : button.hovered ? Qt.lighter(theme.accent, 1.1) : theme.accent)
               : Qt.alpha(button.ink, button.down ? 0.22 : button.hovered ? 0.15 : 0.07)
        Behavior on color { ColorAnimation { duration: 120 } }
    }
    contentItem: Label {
        id: label
        text: button.text
        color: button.primary ? theme.accentForeground : button.ink
        font.pixelSize: 13
        font.weight: button.primary ? Font.DemiBold : Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
