import QtQuick
import "Theme.js" as Theme

// The single most important driver message, picked from the bus state.
Item {
    id: banner

    property var message: null    // { level: "red" | "amber" | "info", title, detail }

    implicitWidth: 480
    implicitHeight: 96
    visible: opacity > 0
    opacity: message ? 1 : 0

    Behavior on opacity { NumberAnimation { duration: 160 } }

    readonly property color tone: !message ? Theme.text
                                : message.level === "red" ? Theme.red
                                : message.level === "amber" ? Theme.amber : Theme.text

    Rectangle {
        anchors.fill: parent
        radius: 6
        color: Qt.rgba(banner.tone.r, banner.tone.g, banner.tone.b, 0.08)
        border.color: Qt.rgba(banner.tone.r, banner.tone.g, banner.tone.b, 0.45)
        border.width: 1
    }

    Rectangle {
        x: 0
        width: 5
        height: parent.height
        radius: 2
        color: banner.tone
    }

    Column {
        anchors.left: parent.left
        anchors.leftMargin: 26
        anchors.right: parent.right
        anchors.rightMargin: 20
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Text {
            width: parent.width
            text: banner.message ? banner.message.title : ""
            color: banner.tone
            elide: Text.ElideRight
            font.family: Theme.font
            font.pixelSize: 27
            font.weight: Font.Medium
        }

        Text {
            width: parent.width
            visible: text !== ""
            text: banner.message && banner.message.detail ? banner.message.detail : ""
            color: Theme.muted
            elide: Text.ElideRight
            font.family: Theme.font
            font.pixelSize: 18
        }
    }
}
