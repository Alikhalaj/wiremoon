import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A titled group of settings.
Rectangle {
    id: card

    property string title
    default property alias content: column.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 32
    radius: theme.radius
    color: Qt.alpha(theme.foreground, 0.045)
    border.color: Qt.alpha(theme.foreground, 0.1)

    ColumnLayout {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        spacing: 0

        Label {
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            visible: card.title !== ""
            text: card.title
            color: theme.accent
            font.pixelSize: 13
            horizontalAlignment: Text.AlignLeft
            font.weight: Font.DemiBold
        }
    }
}
