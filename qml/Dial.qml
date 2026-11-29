import QtQuick
import QtQuick.Shapes
import "Theme.js" as Theme

// Round gauge with ticks, numbers, a red zone and a needle that leaves a
// faint trail behind it. Anything declared inside a Dial is centred on it.
Item {
    id: dial

    property real minimumValue: 0
    property real maximumValue: 100
    property real value: 0
    property real majorStep: 10
    property int minorDivisions: 2
    property real labelDivisor: 1
    property real redFrom: -1
    property real startAngle: 135
    property real sweepAngle: 270
    property bool smooth: true

    default property alias content: center.data

    readonly property real r: Math.min(width, height) / 2
    readonly property real range: maximumValue - minimumValue
    readonly property real shown: Math.max(minimumValue, Math.min(maximumValue, needleValue))
    property real needleValue: value

    Behavior on needleValue {
        enabled: dial.smooth
        NumberAnimation { duration: 110; easing.type: Easing.OutQuad }
    }

    function angleFor(v) {
        return startAngle + sweepAngle * (v - minimumValue) / range
    }

    // Face
    Shape {
        anchors.fill: parent

        ShapePath {
            strokeColor: Theme.bezel
            strokeWidth: 2
            fillGradient: RadialGradient {
                centerX: dial.r; centerY: dial.r
                focalX: dial.r; focalY: dial.r * 0.8
                centerRadius: dial.r
                focalRadius: 0
                GradientStop { position: 0.0; color: Theme.faceCenter }
                GradientStop { position: 1.0; color: Theme.faceEdge }
            }
            PathAngleArc {
                centerX: dial.r; centerY: dial.r
                radiusX: dial.r - 2; radiusY: dial.r - 2
                startAngle: 0; sweepAngle: 360
            }
        }

        // Track and trail sit just inside the ticks
        ShapePath {
            strokeColor: Theme.track
            strokeWidth: 10
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap
            PathAngleArc {
                centerX: dial.r; centerY: dial.r
                radiusX: dial.r - 64; radiusY: dial.r - 64
                startAngle: dial.startAngle; sweepAngle: dial.sweepAngle
            }
        }
        ShapePath {
            strokeColor: Qt.rgba(1, 0.353, 0.122, 0.55)
            strokeWidth: 10
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap
            PathAngleArc {
                centerX: dial.r; centerY: dial.r
                radiusX: dial.r - 64; radiusY: dial.r - 64
                startAngle: dial.startAngle
                sweepAngle: Math.max(0.01, dial.sweepAngle * (dial.shown - dial.minimumValue) / dial.range)
            }
        }

        // Red zone on the outside of the ticks
        ShapePath {
            strokeColor: dial.redFrom >= 0 ? Theme.red : "transparent"
            strokeWidth: 7
            fillColor: "transparent"
            capStyle: ShapePath.FlatCap
            PathAngleArc {
                centerX: dial.r; centerY: dial.r
                radiusX: dial.r - 18; radiusY: dial.r - 18
                startAngle: dial.angleFor(Math.max(dial.redFrom, dial.minimumValue))
                sweepAngle: dial.redFrom >= 0 ? dial.angleFor(dial.maximumValue) - startAngle : 0
            }
        }
    }

    // Ticks
    Repeater {
        model: Math.round(dial.range / dial.majorStep * dial.minorDivisions) + 1

        Item {
            readonly property bool major: index % dial.minorDivisions === 0
            readonly property real tickValue: dial.minimumValue + index * dial.majorStep / dial.minorDivisions
            readonly property bool hot: dial.redFrom >= 0 && tickValue >= dial.redFrom

            anchors.fill: parent
            rotation: dial.angleFor(tickValue)

            Rectangle {
                x: parent.width - 24 - width
                anchors.verticalCenter: parent.verticalCenter
                width: major ? 26 : 14
                height: major ? 4 : 2
                antialiasing: true
                color: hot ? Theme.red : (major ? Theme.tick : Theme.tickMinor)
            }
        }
    }

    // Numbers
    Repeater {
        model: Math.round(dial.range / dial.majorStep) + 1

        Text {
            readonly property real labelValue: dial.minimumValue + index * dial.majorStep
            readonly property real a: dial.angleFor(labelValue) * Math.PI / 180
            readonly property real d: dial.r - 92

            x: dial.r + d * Math.cos(a) - width / 2
            y: dial.r + d * Math.sin(a) - height / 2
            text: Math.round(labelValue / dial.labelDivisor)
            color: dial.redFrom >= 0 && labelValue >= dial.redFrom ? Theme.red : Theme.text
            font.family: Theme.font
            font.pixelSize: 30
            font.weight: Font.Medium
        }
    }

    Item {
        id: center
        anchors.centerIn: parent
        width: dial.r * 1.1
        height: dial.r * 1.1
    }

    // Needle, drawn pointing right and rotated into place
    Item {
        anchors.fill: parent
        rotation: dial.angleFor(dial.shown)

        Shape {
            anchors.fill: parent
            ShapePath {
                strokeColor: "transparent"
                fillGradient: LinearGradient {
                    x1: dial.r; y1: 0
                    x2: dial.width - 30; y2: 0
                    GradientStop { position: 0.0; color: Qt.darker(Theme.needle, 1.6) }
                    GradientStop { position: 0.45; color: Theme.needle }
                    GradientStop { position: 1.0; color: Qt.lighter(Theme.needle, 1.25) }
                }
                startX: dial.r + dial.r * 0.42; startY: dial.r - 5
                PathLine { x: dial.width - 30; y: dial.r - 1.5 }
                PathLine { x: dial.width - 30; y: dial.r + 1.5 }
                PathLine { x: dial.r + dial.r * 0.42; y: dial.r + 5 }
                PathLine { x: dial.r + dial.r * 0.42; y: dial.r - 5 }
            }
        }
    }
}
