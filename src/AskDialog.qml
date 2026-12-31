import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Asks before something that can't be undone. Escape, or a click outside,
// is the answer that loses nothing; Enter confirms.
Popup {
    id: dialog

    property string heading
    property string message
    property string action
    // A popup doesn't inherit the window's mirroring.
    property bool rightToLeft: false

    signal confirmed()

    function confirm() {
        close()
        confirmed()
    }

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 24
    // Material's own backdrop is light gray here, even on a dark theme.
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    background: Rectangle {
        color: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.06))
        border.color: Qt.alpha(theme.foreground, 0.2)
        radius: theme.radius
    }

    ColumnLayout {
        spacing: 12
        LayoutMirroring.enabled: dialog.rightToLeft
        LayoutMirroring.childrenInherit: true

        Shortcut { sequences: ["Return", "Enter"]; enabled: dialog.opened; onActivated: dialog.confirm() }

        Label {
            Layout.preferredWidth: 360
            text: dialog.heading
            textFormat: Text.PlainText
            font.pixelSize: 18
            font.weight: Font.Bold
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
        }
        Label {
            Layout.preferredWidth: 360
            text: dialog.message
            wrapMode: Text.Wrap
            color: Qt.alpha(theme.foreground, 0.75)
            horizontalAlignment: Text.AlignLeft
        }
        RowLayout {
            Layout.topMargin: 12
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            AppButton { text: qsTr("Cancel"); onClicked: dialog.close() }
            AppButton { text: dialog.action; danger: true; onClicked: dialog.confirm() }
        }
    }
}
