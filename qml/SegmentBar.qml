import QtQuick
import "Theme.js" as Theme

// Segmented level bar for fuel and coolant temperature.
Item {
    id: bar

    property real fraction: 0
    property int segments: 10
    property string lowLabel: ""
    property string highLabel: ""
    property var icon: ({})
    property color fillColor: Theme.text
    property color warnColor: Theme.amber
    property bool warn: false

    implicitWidth: 300
    implicitHeight: 34

    readonly property int lit: Math.round(Math.max(0, Math.min(1, fraction)) * segments)

    Telltale {
        id: symbol
        width: 26
        height: 26
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: row.top
        anchors.bottomMargin: 8
        icon: bar.icon
        on: true
        color: bar.warn ? bar.warnColor : Theme.muted
    }

    Text {
        anchors.right: row.left
        anchors.rightMargin: 10
        anchors.verticalCenter: row.verticalCenter
        text: bar.lowLabel
        color: Theme.muted
        font.family: Theme.font
        font.pixelSize: 18
    }

    Row {
        id: row
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        spacing: 4

        Repeater {
            model: bar.segments
            Rectangle {
                width: 16
                height: 10
                radius: 1
                color: index < bar.lit ? (bar.warn ? bar.warnColor : bar.fillColor) : Theme.dim
                opacity: index < bar.lit ? 1 : 0.6
            }
        }
    }

    Text {
        anchors.left: row.right
        anchors.leftMargin: 10
        anchors.verticalCenter: row.verticalCenter
        text: bar.highLabel
        color: Theme.muted
        font.family: Theme.font
        font.pixelSize: 18
    }
}
