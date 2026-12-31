import QtQuick
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "Model.js" as Model

// Wiremoon in the bar: its tunnels are NetworkManager profiles, so this
// switches them with nmcli whether or not the app is open.
BarWidget {
  id: root
  moduleName: "alikhalaj.wiremoon"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  property var tunnels: []
  property bool popupOpen: false
  property string error: ""

  // The switch in flight: its tunnel, where it is going, and the runs left.
  property var pending: null
  property var steps: []

  // Traffic of the active tunnel, read only while the card is open.
  property var lastSample: null
  property var rates: null

  readonly property var activeTunnel: tunnels.find(function(tunnel) { return tunnel.state === "up" }) || null
  readonly property bool changing: pending !== null
    || tunnels.some(function(tunnel) { return tunnel.state === "starting" || tunnel.state === "stopping" })
  readonly property string device: activeTunnel ? activeTunnel.device : ""

  readonly property var nmcliEnvironment: ({ LC_ALL: "C.UTF-8" })

  function close() { popupOpen = false }

  function openApp() {
    close()
    // Anchored, or a terminal with "wiremoon" in its title would match too.
    if (bar) bar.run("omarchy-launch-or-focus '^wiremoon$' 'uwsm-app -- wiremoon'")
  }

  function refresh() {
    if (listProcess.running) refreshTimer.restart()
    else listProcess.running = true
  }

  function toggle(tunnel) {
    if (pending || tunnel.state === "stopping") return
    error = ""
    var on = tunnel.state === "down"
    pending = { uuid: tunnel.uuid, name: tunnel.name, on: on }
    steps = Model.switchCommands(tunnels, tunnel.uuid, on)
    nextStep()
  }

  function nextStep() {
    switchProcess.command = steps[0]
    steps = steps.slice(1)
    switchProcess.running = true
  }

  function shownState(tunnel) {
    if (pending && pending.uuid === tunnel.uuid) return pending.on ? "starting" : "stopping"
    return tunnel.state
  }

  function describe(tunnel) {
    var state = shownState(tunnel)
    if (state !== "up" || !rates || !activeTunnel || tunnel.uuid !== activeTunnel.uuid)
      return strings.t("state." + state)
    return strings.t("state.traffic").arg(rateText(rates.received)).arg(rateText(rates.sent))
  }

  function rateText(bytesPerSecond) {
    var rate = Model.scaled(bytesPerSecond)
    return Commons.I18n.formatNumber(rate.value, rate.decimals) + " " + rate.unit
  }

  function sampleTraffic() {
    receivedFile.reload()
    sentFile.reload()
    var now = {
      device: device,
      time: Date.now(),
      received: parseInt(receivedFile.text(), 10),
      sent: parseInt(sentFile.text(), 10)
    }
    if (isNaN(now.received) || isNaN(now.sent)) { lastSample = null; rates = null; return }
    rates = Model.rates(lastSample, now)
    lastSample = now
  }

  onPopupOpenChanged: {
    if (popupOpen) refresh()
    else { error = ""; lastSample = null; rates = null }
  }
  onDeviceChanged: { lastSample = null; rates = null }

  Commons.Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  Process {
    id: listProcess
    running: true
    command: ["nmcli", "-t", "-f", "UUID,TYPE,STATE,DEVICE,NAME", "connection", "show"]
    environment: root.nmcliEnvironment
    stdout: StdioCollector { id: listOutput }
    onExited: function(exitCode) {
      if (exitCode === 0) root.tunnels = Model.parseTunnels(listOutput.text)
      else root.error = strings.t("error.list")
      // Held until the list is fresh, so the switch doesn't flick back.
      if (root.steps.length === 0 && !switchProcess.running && !refreshTimer.running) root.pending = null
    }
  }

  Process {
    id: switchProcess
    environment: root.nmcliEnvironment
    stderr: StdioCollector { id: switchErrors }
    onExited: function(exitCode) {
      if (exitCode === 0 && root.steps.length > 0) {
        Qt.callLater(root.nextStep)
        return
      }
      if (exitCode !== 0) {
        root.steps = []
        root.error = strings.t("error.toggle").arg(root.pending.name) + "\n" + Model.clean(switchErrors.text)
      }
      refreshTimer.restart()
    }
  }

  // Sleeps until NetworkManager reports a change, so what Wiremoon does shows
  // up here without polling.
  Process {
    id: monitorProcess
    running: true
    command: ["nmcli", "monitor"]
    environment: root.nmcliEnvironment
    stdout: SplitParser { onRead: refreshTimer.restart() }
    onExited: monitorRestart.start()
  }

  Timer { id: refreshTimer; interval: 150; onTriggered: root.refresh() }
  Timer { id: monitorRestart; interval: 30000; onTriggered: monitorProcess.running = true }
  Timer {
    interval: 1000
    repeat: true
    triggeredOnStart: true
    running: root.popupOpen && root.device !== ""
    onTriggered: root.sampleTraffic()
  }

  FileView {
    id: receivedFile
    path: root.popupOpen && root.device ? "/sys/class/net/" + root.device + "/statistics/rx_bytes" : ""
    blockAllReads: true
    printErrors: false
  }
  FileView {
    id: sentFile
    path: root.popupOpen && root.device ? "/sys/class/net/" + root.device + "/statistics/tx_bytes" : ""
    blockAllReads: true
    printErrors: false
  }

  WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    // Wiremoon's moon: new when down, full when up, a crescent in between.
    text: root.changing ? "󰽧" : root.activeTunnel ? "󰽢" : "󰽤"
    active: root.error !== ""
    tooltipText: root.activeTunnel ? strings.t("tooltip.on").arg(root.activeTunnel.name) : strings.t("tooltip.off")
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.RightButton) root.openApp()
      else root.popupOpen = !root.popupOpen
    }
  }

  PopupCard {
    id: popup
    anchorItem: root
    bar: root.bar
    owner: root
    open: root.popupOpen
    contentWidth: popup.fittedContentWidth(Style.space(320))
    contentHeight: popup.fittedContentHeight(column.implicitHeight, Style.space(480))

    Flickable {
      anchors.fill: parent
      contentHeight: column.implicitHeight
      interactive: contentHeight > height
      clip: interactive
      boundsBehavior: Flickable.StopAtBounds

      Column {
        id: column
        width: parent.width
        spacing: Style.space(8)

        Text {
          textFormat: Text.PlainText
          width: parent.width
          horizontalAlignment: Text.AlignLeft
          text: strings.t("title")
          color: Commons.Color.popups.text
          font.family: Style.font.family
          font.pixelSize: Style.font.subtitle
          font.bold: true
        }

        Repeater {
          model: root.tunnels

          Toggle {
            required property var modelData
            width: column.width
            label: modelData.name
            description: root.describe(modelData)
            checked: root.shownState(modelData) === "up" || root.shownState(modelData) === "starting"
            foreground: Commons.Color.popups.text
            onClicked: root.toggle(modelData)
          }
        }

        Text {
          textFormat: Text.PlainText
          visible: root.tunnels.length === 0
          width: parent.width
          horizontalAlignment: Text.AlignLeft
          wrapMode: Text.Wrap
          text: strings.t("empty")
          color: Commons.Color.popups.text
          font.family: Style.font.family
          font.pixelSize: Style.font.body
        }

        Text {
          textFormat: Text.PlainText
          visible: root.error !== ""
          width: parent.width
          horizontalAlignment: Text.AlignLeft
          wrapMode: Text.Wrap
          text: root.error
          color: Commons.Color.urgent
          font.family: Style.font.family
          font.pixelSize: Style.font.caption
        }

        Button {
          width: parent.width
          text: strings.t("open")
          bordered: true
          foreground: Commons.Color.popups.text
          onClicked: root.openApp()
        }
      }
    }
  }
}
