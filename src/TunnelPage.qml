import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The selected tunnel: its state, its traffic, and its settings.
Flickable {
    id: page

    readonly property var tunnel: backend.selected
    readonly property bool up: tunnel.state === "up"

    signal edit()
    signal remove()

    contentWidth: width
    contentHeight: column.implicitHeight + 64
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    ScrollBar.vertical: ScrollBar {}

    function copyPublicKey() { publicKey.copy() }
    function toggleDetails() { handle.toggle() }

    function handshakeText(key) {
        translator.language
        if (!(key in backend.handshakes))
            return ""
        const at = backend.handshakes[key]
        return at ? Qt.locale().toString(at, Locale.ShortFormat) : qsTr("Never")
    }

    ColumnLayout {
        id: column
        x: Math.max(32, (page.width - width) / 2)
        y: 32
        width: Math.min(page.width - 64, 760)
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            spacing: 24

            Moon {
                Layout.preferredWidth: 88
                Layout.preferredHeight: 88
                tunnelState: page.tunnel.state ?? "down"
                glow: true
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Label {
                    objectName: "tunnelName"
                    Layout.fillWidth: true
                    text: page.tunnel.name ?? ""
                    font.pixelSize: 28
                    minimumPixelSize: 18
                    fontSizeMode: Text.HorizontalFit
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                    horizontalAlignment: Text.AlignLeft
                }
                Label {
                    objectName: "tunnelState"
                    Layout.fillWidth: true
                    text: page.tunnel.state === "up" ? qsTr("Active")
                        : page.tunnel.state === "starting" ? qsTr("Activating…")
                        : page.tunnel.state === "stopping" ? qsTr("Deactivating…") : qsTr("Inactive")
                    color: page.up ? theme.accent : Qt.alpha(theme.foreground, 0.75)
                    font.pixelSize: 15
                    horizontalAlignment: Text.AlignLeft
                }
            }
            AppButton {
                objectName: "toggleButton"
                primary: page.tunnel.state === "down"
                implicitHeight: 44
                implicitWidth: Math.max(130, contentItem.implicitWidth + 36)
                enabled: page.tunnel.state !== "stopping"
                text: page.tunnel.state === "down" ? qsTr("Activate")
                    : page.tunnel.state === "starting" ? qsTr("Cancel") : qsTr("Deactivate")
                onClicked: backend.toggle(page.tunnel.id)
            }
        }

        Card {
            visible: page.up
            // Sending with nothing ever coming back is what a wrong key, a
            // blocked port, or a dead server looks like.
            Label {
                Layout.fillWidth: true
                Layout.bottomMargin: 12
                visible: backend.traffic.known && backend.traffic.received === 0 && backend.traffic.sent > 0
                text: qsTr("Nothing has come back from the peer yet. Check its endpoint and keys.")
                wrapMode: Text.Wrap
                font.pixelSize: 13
                horizontalAlignment: Text.AlignLeft
            }
            TrafficGraph { Layout.fillWidth: true }
        }

        DetailsHandle {
            id: handle
            objectName: "detailsHandle"
            fullHeight: details.implicitHeight
        }

        Item {
            objectName: "details"
            Layout.fillWidth: true
            Layout.preferredHeight: details.implicitHeight * handle.reveal
            visible: handle.reveal > 0
            opacity: handle.reveal
            clip: true

            ColumnLayout {
                id: details
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                spacing: 16

                Card {
                    title: qsTr("Interface")
                    InfoRow { id: publicKey; label: qsTr("Public key"); value: page.tunnel.publicKey ?? "" }
                    InfoRow { label: qsTr("Addresses"); value: page.tunnel.addresses ?? "" }
                    InfoRow { label: qsTr("DNS servers"); value: page.tunnel.dns ?? "" }
                    InfoRow { label: qsTr("Listen port"); value: page.tunnel.listenPort ? String(page.tunnel.listenPort) : "" }
                    InfoRow { label: qsTr("MTU"); value: page.tunnel.mtu ? String(page.tunnel.mtu) : "" }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Connect automatically")
                            color: Qt.alpha(theme.foreground, 0.75)
                            font.pixelSize: 13
                            wrapMode: Text.Wrap
                            horizontalAlignment: Text.AlignLeft
                        }
                        Switch {
                            objectName: "autoconnect"
                            focusPolicy: Qt.NoFocus
                            Accessible.name: qsTr("Connect automatically")
                            checked: page.tunnel.autoconnect ?? false
                            onToggled: {
                                backend.setAutoconnect(page.tunnel.id, checked)
                                // The click broke the binding; the backend has the truth.
                                checked = Qt.binding(() => page.tunnel.autoconnect ?? false)
                            }
                        }
                    }
                }

                Repeater {
                    model: page.tunnel.peers ?? []
                    delegate: Card {
                        id: peer
                        required property var modelData
                        title: qsTr("Peer")
                        InfoRow { label: qsTr("Public key"); value: peer.modelData.publicKey }
                        InfoRow { label: qsTr("Endpoint"); value: peer.modelData.endpoint }
                        InfoRow { label: qsTr("Allowed IPs"); value: peer.modelData.allowedIps }
                        InfoRow {
                            label: qsTr("Preshared key")
                            value: peer.modelData.presharedKey ? qsTr("Enabled") : ""
                            copyable: false
                        }
                        InfoRow {
                            label: qsTr("Keepalive")
                            value: peer.modelData.keepalive ? qsTr("Every %Ln seconds", "", peer.modelData.keepalive) : ""
                            copyable: false
                        }
                        InfoRow {
                            label: qsTr("Latest handshake")
                            value: page.handshakeText(peer.modelData.publicKey)
                            copyable: false
                        }
                        AppButton {
                            Layout.topMargin: 8
                            visible: page.up
                            text: qsTr("Check handshake")
                            onClicked: backend.askHandshakes()
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            AppButton { text: qsTr("Edit"); onClicked: page.edit() }
            AppButton { text: qsTr("Export"); onClicked: backend.chooseExport() }
            Item { Layout.fillWidth: true }
            AppButton { text: qsTr("Delete"); danger: true; onClicked: page.remove() }
        }
    }
}
