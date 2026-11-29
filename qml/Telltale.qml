import QtQuick
import QtQuick.Shapes
import "Theme.js" as Theme

// One warning lamp. Off lamps stay as a faint outline, like an unlit
// symbol behind the dial glass.
Item {
    id: lamp

    property var icon: ({})
    property color color: Theme.amber
    property bool on: false

    readonly property color ink: on ? color : Theme.lampOff

    implicitWidth: 46
    implicitHeight: 46

    Item {
        width: 48
        height: 48
        scale: lamp.width / 48
        transformOrigin: Item.TopLeft

        Shape {
            anchors.fill: parent

            ShapePath {
                fillColor: lamp.ink
                fillRule: ShapePath.OddEvenFill
                strokeColor: "transparent"
                PathSvg { path: lamp.icon.fill || "M0 0" }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: Theme.background
                strokeWidth: 7
                capStyle: ShapePath.RoundCap
                PathSvg { path: lamp.icon.cut || "M0 0" }
            }
            ShapePath {
                fillColor: "transparent"
                strokeColor: lamp.ink
                strokeWidth: lamp.icon.strokeWidth || 3.2
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: lamp.icon.stroke || "M0 0" }
            }
        }

        Text {
            anchors.centerIn: parent
            visible: !!lamp.icon.text
            text: lamp.icon.text || ""
            color: lamp.ink
            font.family: Theme.font
            font.pixelSize: lamp.icon.textSize || 14
            font.bold: true
        }
    }
}
