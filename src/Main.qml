import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1000
    height: 720
    minimumWidth: 720
    minimumHeight: 480
    visible: true
    title: "Wiremoon"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    // What fills the right side: 0 the selected tunnel, 1 the editor, 2 the log.
    property int mode: 0
    onModeChanged: {
        backend.following = mode === 2
        // A hidden editor would keep the keyboard, and swallow the shortcuts.
        if (mode !== 1)
            content.forceActiveFocus()
    }

    readonly property bool asking: help.visible || deleteDialog.visible || discardDialog.visible
    // Single keys belong to the text while the editor is open.
    readonly property bool free: mode !== 1 && !asking
    readonly property bool hasTunnel: backend.selectedId !== ""

    // What to do once the editor's changes are saved or given up.
    property var afterEditor: null

    function leaveEditor(then) {
        if (mode === 1 && editor.dirty) {
            afterEditor = then
            discardDialog.open()
        } else {
            if (mode === 1)
                editor.reset()
            then()
        }
    }
    function select(id) {
        if (mode === 1 && id === backend.selectedId)
            return
        leaveEditor(() => { backend.selectedId = id; mode = 0 })
    }
    function selectBy(step) {
        const next = backend.selectedIndex + step
        if (next >= 0 && next < backend.tunnels.length)
            select(backend.tunnels[next].id)
    }
    function edit(id) {
        leaveEditor(() => { mode = 1; editor.begin(id) })
    }
    function toggleLog() {
        leaveEditor(() => { mode = mode === 2 ? 0 : 2 })
    }

    onClosing: close => {
        if (mode === 1 && editor.dirty) {
            close.accepted = false
            leaveEditor(() => Qt.quit())
        }
    }

    Shortcut { sequence: "?"; enabled: win.free; onActivated: help.open() }
    Shortcut { sequence: "Q"; enabled: win.free; onActivated: Qt.quit() }
    Shortcut { sequence: "Up"; enabled: win.free; onActivated: win.selectBy(-1) }
    Shortcut { sequence: "Down"; enabled: win.free; onActivated: win.selectBy(1) }
    Shortcut { sequence: "Space"; enabled: win.free && win.hasTunnel; onActivated: backend.toggle(backend.selectedId) }
    Shortcut { sequence: "N"; enabled: win.free; onActivated: win.edit("") }
    Shortcut { sequence: "I"; enabled: win.free; onActivated: backend.chooseImport() }
    Shortcut { sequence: "E"; enabled: win.free && win.hasTunnel; onActivated: win.edit(backend.selectedId) }
    Shortcut { sequence: "X"; enabled: win.free && win.hasTunnel; onActivated: backend.chooseExport() }
    Shortcut { sequence: "C"; enabled: win.free && win.mode === 0 && win.hasTunnel; onActivated: details.copyPublicKey() }
    Shortcut { sequence: "D"; enabled: win.free && win.mode === 0 && win.hasTunnel; onActivated: details.toggleDetails() }
    Shortcut { sequence: "L"; enabled: win.free; onActivated: win.toggleLog() }
    Shortcut { sequence: "Delete"; enabled: win.free && win.mode === 0 && win.hasTunnel; onActivated: deleteDialog.open() }
    Shortcut { sequence: "Ctrl+S"; enabled: win.mode === 1 && !win.asking; onActivated: editor.save() }
    Shortcut { sequence: "Ctrl+Q"; enabled: !win.asking; onActivated: win.close() }
    Shortcut {
        sequence: "Escape"
        enabled: win.mode !== 0 && !win.asking
        onActivated: win.leaveEditor(() => { win.mode = 0 })
    }

    Item {
        id: content
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                Layout.preferredWidth: 248
                Layout.fillHeight: true
                color: Qt.alpha(theme.foreground, 0.045)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        Layout.margins: 8
                        text: qsTr("Tunnels")
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignLeft
                    }
                    ListView {
                        id: list
                        objectName: "tunnelList"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        boundsBehavior: Flickable.StopAtBounds
                        model: backend.tunnels
                        currentIndex: backend.selectedIndex
                        ScrollBar.vertical: ScrollBar {}

                        delegate: Rectangle {
                            id: entry
                            required property var modelData
                            readonly property bool current: modelData.id === backend.selectedId
                            objectName: "tunnel-" + modelData.name
                            width: ListView.view.width
                            height: 48
                            radius: theme.radius
                            color: Qt.alpha(theme.foreground, current ? 0.14 : pointer.containsMouse ? 0.07 : 0)
                            Accessible.role: Accessible.ListItem
                            Accessible.name: modelData.name

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 12
                                Moon {
                                    Layout.preferredWidth: 18
                                    Layout.preferredHeight: 18
                                    tunnelState: entry.modelData.state
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: entry.modelData.name
                                    font.pixelSize: 14
                                    font.weight: entry.current ? Font.DemiBold : Font.Normal
                                    elide: Text.ElideRight
                                    horizontalAlignment: Text.AlignLeft
                                }
                            }
                            MouseArea {
                                id: pointer
                                anchors.fill: parent
                                hoverEnabled: true
                                onClicked: win.select(entry.modelData.id)
                                onDoubleClicked: if (win.mode !== 1) backend.toggle(entry.modelData.id)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        AppButton {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("Import")
                            onClicked: backend.chooseImport()
                        }
                        AppButton {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("New")
                            onClicked: win.edit("")
                        }
                    }
                    AppButton {
                        Layout.fillWidth: true
                        text: win.mode === 2 ? qsTr("Close log") : qsTr("Log")
                        onClicked: win.toggleLog()
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: win.mode

                Item {
                    TunnelPage {
                        id: details
                        anchors.fill: parent
                        visible: win.hasTunnel
                        onEdit: win.edit(backend.selectedId)
                        onRemove: deleteDialog.open()
                    }
                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 64, 380)
                        visible: backend.loaded && !win.hasTunnel
                        spacing: 12
                        Moon {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 88
                            Layout.preferredHeight: 88
                            Layout.bottomMargin: 12
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("No tunnels yet")
                            font.pixelSize: 22
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignHCenter
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Import a .conf file, drop one here, or write a new tunnel.")
                            color: Qt.alpha(theme.foreground, 0.75)
                            wrapMode: Text.Wrap
                            horizontalAlignment: Text.AlignHCenter
                        }
                        AppButton {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 12
                            text: qsTr("Import tunnels")
                            primary: true
                            onClicked: backend.chooseImport()
                        }
                    }
                }
                EditorPage {
                    id: editor
                    onDone: win.leaveEditor(() => { win.mode = 0 })
                }
                LogPage {}
            }
        }

        // Messages: an error stays until it's dismissed, the rest leave.
        Rectangle {
            id: banner
            objectName: "banner"
            property bool isError: false
            property alias text: message.text

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            width: Math.min(parent.width - 48, 600)
            height: bannerRow.implicitHeight + 24
            visible: false
            radius: theme.radius
            color: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.12))
            border.color: isError ? dismiss.dangerColor : theme.accent

            RowLayout {
                id: bannerRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.margins: 16
                spacing: 16
                Label {
                    id: message
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 8
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }
                AppButton {
                    id: dismiss
                    text: qsTr("Dismiss")
                    onClicked: banner.visible = false
                }
            }
            Timer { id: bannerTimer; interval: 8000; onTriggered: banner.visible = false }
        }

        DropArea {
            id: drop
            anchors.fill: parent
            onEntered: drag => drag.accepted = drag.hasUrls
            onDropped: drop => backend.importFiles(drop.urls)
            Rectangle {
                anchors.fill: parent
                visible: drop.containsDrag
                color: Qt.alpha(theme.background, 0.85)
                border.color: theme.accent
                border.width: 2
                Label {
                    anchors.centerIn: parent
                    text: qsTr("Drop to import")
                    font.pixelSize: 24
                    font.weight: Font.Bold
                }
            }
        }
    }

    Connections {
        target: backend
        function onNotice(message, error) {
            banner.text = message
            banner.isError = error
            banner.visible = true
            if (error)
                bannerTimer.stop()
            else
                bannerTimer.restart()
        }
    }

    AskDialog {
        id: deleteDialog
        objectName: "deleteDialog"
        rightToLeft: win.rightToLeft
        heading: qsTr("Delete %1?").arg(backend.selected.name ?? "")
        message: qsTr("Its private key goes with it. Export the tunnel first if you may need it again.")
        action: qsTr("Delete")
        onConfirmed: backend.remove(backend.selectedId)
    }
    AskDialog {
        id: discardDialog
        objectName: "discardDialog"
        rightToLeft: win.rightToLeft
        heading: qsTr("Discard your changes?")
        message: qsTr("This tunnel has changes that aren't saved.")
        action: qsTr("Discard")
        onConfirmed: {
            const then = win.afterEditor
            editor.reset()
            then()
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 28
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
        background: Rectangle {
            color: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.06))
            border.color: Qt.alpha(theme.foreground, 0.2)
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 10
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Shortcut { sequence: "?"; enabled: help.opened; onActivated: help.close() }

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Activate or deactivate") },
                    { keys: "↑ ↓", action: qsTr("Select a tunnel") },
                    { keys: "N", action: qsTr("New tunnel") },
                    { keys: "I", action: qsTr("Import tunnels") },
                    { keys: "E", action: qsTr("Edit tunnel") },
                    { keys: "X", action: qsTr("Export tunnel") },
                    { keys: "C", action: qsTr("Copy the public key") },
                    { keys: "Delete", action: qsTr("Delete tunnel") },
                    { keys: "D", action: qsTr("Show or hide the details") },
                    { keys: "L", action: qsTr("Show or hide the log") },
                    { keys: "Ctrl+S", action: qsTr("Save in the editor") },
                    { keys: "Esc", action: qsTr("Back") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24
                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                        horizontalAlignment: Text.AlignLeft
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
