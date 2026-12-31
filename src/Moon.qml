import QtQuick
import QtQuick.Shapes

// A tunnel's state as a moon: new when it's down, full when it's up.
Item {
    id: moon

    property string tunnelState: "down"
    property real phase: tunnelState === "up" ? 1 : tunnelState === "down" ? 0 : 0.35
    readonly property real r: Math.min(width, height) / 2
    property bool glow: false

    Behavior on phase { NumberAnimation { duration: 700; easing.type: Easing.InOutCubic } }

    // The halo reaches past the disc without taking room in a layout.
    Shape {
        visible: moon.glow
        anchors.centerIn: parent
        width: moon.r * 3.4
        height: width
        opacity: moon.phase * 0.4
        ShapePath {
            strokeWidth: -1
            fillGradient: RadialGradient {
                centerX: moon.r * 1.7; centerY: moon.r * 1.7; centerRadius: moon.r * 1.7
                focalX: centerX; focalY: centerY
                GradientStop { position: 0.55; color: theme.accent }
                GradientStop { position: 1; color: Qt.alpha(theme.accent, 0) }
            }
            PathRectangle { width: moon.r * 3.4; height: moon.r * 3.4 }
        }
    }

    Shape {
        anchors.centerIn: parent
        width: moon.r * 2
        height: width
        preferredRendererType: Shape.CurveRenderer

        // The dark side.
        ShapePath {
            strokeColor: Qt.alpha(theme.foreground, 0.35)
            strokeWidth: Math.max(1, moon.r / 40)
            fillColor: Qt.alpha(theme.foreground, 0.08)
            PathAngleArc {
                centerX: moon.r; centerY: moon.r
                radiusX: moon.r - 1; radiusY: moon.r - 1
                sweepAngle: 360
            }
        }
        // The lit side: half the rim, closed by the terminator, which is an
        // ellipse that narrows to a line at half moon and widens again.
        ShapePath {
            strokeWidth: -1
            fillColor: moon.phase > 0.01 ? theme.accent : "transparent"
            startX: moon.r; startY: 0
            PathArc {
                x: moon.r; y: moon.r * 2
                radiusX: moon.r; radiusY: moon.r
            }
            PathArc {
                x: moon.r; y: 0
                radiusX: Math.max(0.01, Math.abs(1 - 2 * moon.phase) * moon.r); radiusY: moon.r
                direction: moon.phase < 0.5 ? PathArc.Counterclockwise : PathArc.Clockwise
            }
        }
    }

    // Craters, only where there is room to see them.
    Repeater {
        model: moon.r > 24 ? [[0.62, 0.30, 0.17], [1.25, 0.55, 0.26], [0.55, 1.05, 0.30], [1.30, 1.30, 0.20], [0.85, 1.55, 0.12]] : []
        delegate: Rectangle {
            required property var modelData
            x: moon.width / 2 - moon.r + modelData[0] * moon.r - width / 2
            y: moon.height / 2 - moon.r + modelData[1] * moon.r - height / 2
            width: modelData[2] * moon.r * 1.4
            height: width
            radius: width / 2
            color: theme.accentForeground
            opacity: 0.13 * moon.phase
        }
    }
}
