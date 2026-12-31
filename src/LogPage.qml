import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// What NetworkManager says about the tunnels, as it says it.
Item {
    id: page

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Log")
                font.pixelSize: 24
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignLeft
            }
            AppButton {
                text: qsTr("Copy all")
                enabled: backend.log.length > 0
                onClicked: backend.copy(backend.log.map(line => line.date + " " + line.time + " " + line.level + " " + line.text).join("\n"))
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: theme.radius
            color: Qt.alpha(theme.foreground, 0.045)
            border.color: Qt.alpha(theme.foreground, 0.1)

            ListView {
                id: list
                objectName: "logList"
                // Follows new lines until the user scrolls up to read.
                property bool atNewest: true
                // Log lines read left to right in every language.
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true
                anchors.fill: parent
                anchors.margins: 12
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: backend.log
                onMovementEnded: atNewest = atYEnd
                onCountChanged: if (atNewest) Qt.callLater(positionViewAtEnd)
                ScrollBar.vertical: ScrollBar {}
                delegate: RowLayout {
                    required property var modelData
                    width: ListView.view.width - 12
                    spacing: 16
                    Label {
                        Layout.alignment: Qt.AlignTop
                        text: modelData.date + " " + modelData.time
                        font.family: "monospace"
                        font.pixelSize: 12
                        color: Qt.alpha(theme.foreground, 0.55)
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.bottomMargin: 6
                        text: modelData.text
                        textFormat: Text.PlainText
                        font.family: "monospace"
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        color: modelData.level === "warn" || modelData.level === "error" ? theme.accent : theme.foreground
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: backend.log.length === 0
                text: qsTr("Nothing about tunnels in the log yet")
                color: Qt.alpha(theme.foreground, 0.75)
            }
        }
    }
}
