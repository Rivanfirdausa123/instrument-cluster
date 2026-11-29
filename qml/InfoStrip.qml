import QtQuick
import "Theme.js" as Theme

// Odometer, trip, outside temperature and clock along the bottom edge.
Item {
    id: strip

    property real odometer: 0
    property real trip: 0
    property real outsideTemp: 0
    property bool online: false

    implicitWidth: 560
    implicitHeight: 40

    property string clock: Qt.formatTime(new Date(), "hh:mm")

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: strip.clock = Qt.formatTime(new Date(), "hh:mm")
    }

    function grouped(n) {
        // 48213 -> "48 213", with a thin gap like most cluster displays
        return Math.floor(n).toString().replace(/\B(?=(\d{3})+(?!\d))/g, " ")
    }

    component Field: Row {
        property string label
        property string value
        property string unit
        spacing: 8

        Text {
            anchors.baseline: valueText.baseline
            text: parent.label
            color: Theme.muted
            font.family: Theme.font
            font.pixelSize: 15
            font.letterSpacing: 1.5
        }
        Text {
            id: valueText
            text: parent.value
            color: Theme.text
            font.family: Theme.font
            font.pixelSize: 24
        }
        Text {
            anchors.baseline: valueText.baseline
            text: parent.unit
            color: Theme.muted
            font.family: Theme.font
            font.pixelSize: 17
        }
    }

    Row {
        anchors.centerIn: parent
        spacing: 38

        Field {
            label: "ODO"
            value: strip.online ? strip.grouped(strip.odometer) : "- - -"
            unit: "km"
        }
        Field {
            label: "TRIP"
            value: strip.trip.toFixed(1)
            unit: "km"
        }
        Field {
            label: ""
            value: strip.online ? strip.outsideTemp.toFixed(1) : "- -"
            unit: "°C"
        }
        Field {
            label: ""
            value: strip.clock
            unit: ""
        }
    }
}
