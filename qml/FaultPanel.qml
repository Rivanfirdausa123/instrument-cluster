import QtQuick
import "Theme.js" as Theme

// Trouble codes received on DIAG_DTC.
Item {
    id: panel

    property var model
    property int count: 0

    implicitWidth: 480
    implicitHeight: 220

    Text {
        id: heading
        anchors.left: parent.left
        anchors.top: parent.top
        text: "FAULT MEMORY"
        color: Theme.muted
        font.family: Theme.font
        font.pixelSize: 16
        font.letterSpacing: 2
    }

    Text {
        anchors.right: parent.right
        anchors.baseline: heading.baseline
        text: panel.count === 0 ? "" : panel.count + (panel.count === 1 ? " code" : " codes")
        color: Theme.muted
        font.family: Theme.font
        font.pixelSize: 16
    }

    Rectangle {
        id: rule
        anchors.top: heading.bottom
        anchors.topMargin: 10
        width: parent.width
        height: 1
        color: Theme.panelEdge
    }

    Text {
        anchors.top: rule.bottom
        anchors.topMargin: 22
        anchors.horizontalCenter: parent.horizontalCenter
        visible: panel.count === 0
        text: "No stored faults"
        color: Theme.dim
        font.family: Theme.font
        font.pixelSize: 20
    }

    ListView {
        id: list
        anchors.top: rule.bottom
        anchors.topMargin: 8
        anchors.bottom: parent.bottom
        width: parent.width
        clip: true
        interactive: false
        model: panel.model
        spacing: 2

        delegate: Item {
            width: list.width
            height: 46

            readonly property color tone: model.status === "active" ? Theme.amber
                                        : model.status === "pending" ? Theme.text : Theme.muted

            Text {
                id: codeText
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 96
                text: model.code
                color: tone
                font.family: Theme.mono
                font.pixelSize: 21
                font.bold: true
            }

            Text {
                anchors.left: codeText.right
                anchors.right: statusText.left
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: model.description
                elide: Text.ElideRight
                color: Theme.text
                opacity: model.status === "stored" ? 0.6 : 1
                font.family: Theme.font
                font.pixelSize: 19
            }

            Text {
                id: statusText
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: model.status.toUpperCase()
                color: tone
                font.family: Theme.font
                font.pixelSize: 13
                font.letterSpacing: 1.5
            }
        }
    }
}
