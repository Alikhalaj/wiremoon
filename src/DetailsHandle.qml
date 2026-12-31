import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A grip that pulls the details below it open and pushes them closed. A click
// does the same. It moves `reveal`, from 0 (closed) to 1 (open).
Item {
    id: handle

    property bool open: true
    // How tall the details are when open.
    property real fullHeight: 0
    readonly property real reveal: slide.value

    function toggle() {
        slide.animated = true
        open = !open
    }

    Layout.fillWidth: true
    implicitHeight: 40
    Accessible.role: Accessible.Button
    Accessible.name: label.text
    Accessible.onPressAction: toggle()

    QtObject {
        id: slide
        property bool animated: false
        property bool dragging: false
        property real dragged: 0
        property real value: dragging ? dragged : handle.open ? 1 : 0
        Behavior on value {
            enabled: slide.animated
            NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: theme.radius
        color: Qt.alpha(theme.foreground, area.pressed ? 0.12 : area.containsMouse ? 0.07 : 0)
    }
    Column {
        anchors.centerIn: parent
        spacing: 6
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: area.containsMouse || area.pressed ? 56 : 44
            height: 4
            radius: 2
            color: area.containsMouse || area.pressed ? theme.accent : Qt.alpha(theme.foreground, 0.4)
            Behavior on width { NumberAnimation { duration: 120 } }
        }
        Label {
            id: label
            anchors.horizontalCenter: parent.horizontalCenter
            text: handle.open ? qsTr("Hide details") : qsTr("Show details")
            color: Qt.alpha(theme.foreground, 0.75)
            font.pixelSize: 12
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        // The page scrolls, and would take the drag over.
        preventStealing: true
        cursorShape: slide.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor

        property real pressedAt: 0
        property real startedFrom: 0
        // From the window, since the handle itself moves as the page shortens.
        function pointer(mouse) { return mapToItem(null, mouse.x, mouse.y).y }

        onPressed: mouse => {
            pressedAt = pointer(mouse)
            startedFrom = slide.value
        }
        onPositionChanged: mouse => {
            if (!pressed)
                return
            const moved = pointer(mouse) - pressedAt
            if (!slide.dragging && Math.abs(moved) < Application.styleHints.startDragDistance)
                return
            slide.dragged = Math.max(0, Math.min(1, startedFrom + moved / Math.max(1, handle.fullHeight)))
            slide.animated = false
            slide.dragging = true
        }
        onReleased: mouse => {
            if (!slide.dragging) {
                handle.toggle()
                return
            }
            // A short, clear pull is enough: the details can be taller than
            // the screen, so dragging them all the way isn't asked for.
            const moved = pointer(mouse) - pressedAt
            if (Math.abs(moved) >= 32)
                handle.open = moved > 0
            slide.animated = true
            slide.dragging = false
        }
        onCanceled: {
            slide.animated = true
            slide.dragging = false
        }
    }
}
