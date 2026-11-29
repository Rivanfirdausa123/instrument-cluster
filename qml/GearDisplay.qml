import QtQuick
import "Theme.js" as Theme

// Selector position with the engaged gear next to it in D and S, and the
// P R N D S strip underneath.
Item {
    id: gear

    property string lever: ""     // "P", "R", "N", "D", "S" or "" when unknown
    property int engaged: 0

    implicitWidth: 260
    implicitHeight: 200

    readonly property bool driving: lever === "D" || lever === "S"

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top

        Text {
            id: letter
            text: gear.lever !== "" ? gear.lever : "\u2014"
            color: gear.lever === "" ? Theme.dim : gear.lever === "R" ? Theme.amber : Theme.text
            font.family: Theme.font
            font.pixelSize: 132
            font.weight: Font.Medium
        }

        Text {
            visible: gear.driving && gear.engaged > 0
            anchors.baseline: letter.baseline
            leftPadding: 6
            text: gear.engaged
            color: Theme.muted
            font.family: Theme.font
            font.pixelSize: 58
            font.weight: Font.Medium
        }
    }

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        spacing: 18

        Repeater {
            model: ["P", "R", "N", "D", "S"]
            Text {
                text: modelData
                color: modelData === gear.lever ? Theme.needle : Theme.dim
                font.family: Theme.font
                font.pixelSize: 24
                font.bold: modelData === gear.lever
            }
        }
    }
}
