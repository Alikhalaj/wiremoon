import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A tunnel's name and configuration as text, for a new one or a change.
Item {
    id: page

    property string tunnelId
    property string savedName
    property string savedText
    property string error
    readonly property bool dirty: nameField.text !== savedName || editor.text !== savedText

    signal done()

    function begin(id) {
        tunnelId = id
        savedName = id === "" ? backend.freeName("wg0") : backend.selected.name
        savedText = id === "" ? backend.newConfig() : backend.configText(id)
        nameField.text = savedName
        editor.text = savedText
        error = ""
        editor.forceActiveFocus()
        editor.cursorPosition = id === "" ? editor.length : 0
    }
    function save() {
        error = backend.save(tunnelId, nameField.text.trim(), editor.text)
        if (error === "") {
            reset()
            done()
        }
    }
    // The text holds a private key, so it doesn't stay behind.
    function reset() {
        savedName = nameField.text = ""
        savedText = editor.text = ""
    }
    function paint() {
        backend.highlight(editor.textDocument, theme.accent, Qt.alpha(theme.foreground, 0.75),
                          Qt.alpha(theme.foreground, 0.45))
    }
    Component.onCompleted: paint()
    Connections { target: theme; function onChanged() { page.paint() } }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        spacing: 16

        Label {
            Layout.fillWidth: true
            text: page.tunnelId === "" ? qsTr("New tunnel") : qsTr("Edit tunnel")
            font.pixelSize: 24
            font.weight: Font.Bold
            horizontalAlignment: Text.AlignLeft
        }
        TextField {
            id: nameField
            objectName: "nameField"
            Layout.fillWidth: true
            Layout.topMargin: 4
            placeholderText: qsTr("Name")
            selectByMouse: true
            KeyNavigation.tab: editor
        }
        InfoRow {
            label: qsTr("Public key")
            value: backend.publicKeyIn(editor.text)
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: theme.radius
            color: Qt.alpha(theme.foreground, 0.045)
            border.color: editor.activeFocus ? theme.accent : Qt.alpha(theme.foreground, 0.15)

            ScrollView {
                anchors.fill: parent
                anchors.margins: 1
                clip: true
                TextArea {
                    id: editor
                    objectName: "editor"
                    // Configurations read left to right in every language.
                    LayoutMirroring.enabled: false
                    horizontalAlignment: Text.AlignLeft
                    leftPadding: 16
                    rightPadding: 16
                    topPadding: 16
                    bottomPadding: 16
                    background: null
                    Accessible.name: qsTr("Configuration")
                    font.family: "monospace"
                    font.pixelSize: 14
                    wrapMode: TextEdit.WrapAnywhere
                    textFormat: TextEdit.PlainText
                    selectByMouse: true
                    KeyNavigation.priority: KeyNavigation.BeforeItem
                    KeyNavigation.tab: nameField
                }
            }
        }
        Label {
            objectName: "editorError"
            Layout.fillWidth: true
            visible: text !== ""
            text: page.error
            color: theme.light ? "#C62828" : "#FF6B6B"
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignLeft
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Label {
                Layout.fillWidth: true
                text: page.tunnelId !== "" && backend.selected.state === "up" ? qsTr("Saving reconnects this tunnel.") : ""
                color: Qt.alpha(theme.foreground, 0.75)
                font.pixelSize: 13
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignLeft
            }
            AppButton { text: qsTr("Cancel"); onClicked: page.done() }
            AppButton { text: qsTr("Save"); primary: true; onClicked: page.save() }
        }
    }
}
