import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes

// The last minute of traffic: received as a filled curve, sent as a line.
ColumnLayout {
    id: graph

    readonly property var traffic: backend.traffic
    readonly property real peak: Math.max(1024, ...traffic.receivingHistory, ...traffic.sendingHistory)
    readonly property int samples: 60

    spacing: 10

    function bytes(value) {
        const units = ["B", "KiB", "MiB", "GiB", "TiB"]
        let unit = 0
        while (value >= 1024 && unit < units.length - 1) {
            value /= 1024
            ++unit
        }
        translator.language // Reads it, so the digits follow a language switch.
        return value.toLocaleString(Qt.locale(), 'f', unit === 0 || value >= 100 ? 0 : 1) + " " + units[unit]
    }

    // The newest sample sits at the right edge, time running left to right.
    function points(history, closed) {
        const step = plot.width / (samples - 1)
        const line = history.map((value, i) =>
            Qt.point(plot.width - (history.length - 1 - i) * step, plot.height - 2 - value / peak * (plot.height - 6)))
        if (closed && line.length > 0) {
            line.unshift(Qt.point(line[0].x, plot.height))
            line.push(Qt.point(plot.width, plot.height))
        }
        return line
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 32

        Repeater {
            model: [
                { arrow: "↓", name: qsTr("Received"), rate: graph.traffic.receiving, total: graph.traffic.received, main: true },
                { arrow: "↑", name: qsTr("Sent"), rate: graph.traffic.sending, total: graph.traffic.sent, main: false }
            ]
            delegate: ColumnLayout {
                required property var modelData
                spacing: 2
                Label {
                    text: modelData.arrow + " " + graph.bytes(modelData.rate) + "/s"
                    color: modelData.main ? theme.accent : theme.foreground
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    font.features: { "tnum": 1 }
                }
                Label {
                    text: modelData.name + "  " + graph.bytes(modelData.total)
                    color: Qt.alpha(theme.foreground, 0.75)
                    font.pixelSize: 12
                }
            }
        }
        Item { Layout.fillWidth: true }
    }

    Item {
        id: plot
        Layout.fillWidth: true
        Layout.preferredHeight: 84
        clip: true

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeWidth: -1
                fillGradient: LinearGradient {
                    y1: 0; y2: plot.height
                    GradientStop { position: 0; color: Qt.alpha(theme.accent, 0.45) }
                    GradientStop { position: 1; color: Qt.alpha(theme.accent, 0.03) }
                }
                PathPolyline { path: graph.points(graph.traffic.receivingHistory, true) }
            }
            ShapePath {
                strokeColor: theme.accent
                strokeWidth: 2
                fillColor: "transparent"
                joinStyle: ShapePath.RoundJoin
                PathPolyline { path: graph.points(graph.traffic.receivingHistory, false) }
            }
            ShapePath {
                strokeColor: Qt.alpha(theme.foreground, 0.8)
                strokeWidth: 1.5
                fillColor: "transparent"
                joinStyle: ShapePath.RoundJoin
                PathPolyline { path: graph.points(graph.traffic.sendingHistory, false) }
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Qt.alpha(theme.foreground, 0.15)
        }
    }
}
