import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A setting and its value. A click copies the value.
Item {
    id: row

    property string label
    property string value
    property bool copyable: true
    property bool copied: false

    Layout.fillWidth: true
    visible: value !== ""
    implicitHeight: Math.max(name.implicitHeight, content.implicitHeight) + 14

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        radius: Math.min(4, theme.radius)
        color: Qt.alpha(theme.foreground, area.containsMouse ? 0.07 : 0)
    }
    RowLayout {
        anchors.fill: parent
        spacing: 12

        Label {
            id: name
            Layout.preferredWidth: 140
            Layout.alignment: Qt.AlignVCenter
            text: row.label
            horizontalAlignment: Text.AlignLeft
            color: Qt.alpha(theme.foreground, 0.75)
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }
        Label {
            id: content
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            text: row.value
            font.family: row.copyable ? "monospace" : Qt.application.font.family
            font.pixelSize: 13
            wrapMode: Text.WrapAnywhere
            horizontalAlignment: Text.AlignLeft
        }
        Label {
            visible: row.copyable
            opacity: area.containsMouse || row.copied ? 1 : 0
            text: row.copied ? qsTr("Copied") : qsTr("Copy")
            color: theme.accent
            font.pixelSize: 12
        }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        enabled: row.copyable
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: row.copy()
    }
    Timer { id: reset; interval: 1500; onTriggered: row.copied = false }

    function copy() {
        backend.copy(value)
        copied = true
        reset.restart()
    }
}
