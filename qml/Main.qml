import QtQuick
import QtQuick.Window
import Cluster 1.0
import "Theme.js" as Theme
import "Icons.js" as Icons

Window {
    id: window

    width: 1280
    height: 480
    minimumWidth: 640
    minimumHeight: 240
    visible: true
    color: Theme.background
    title: "Instrument Cluster"

    readonly property var bus: Vehicle.bus
    readonly property real speed: bus.VehicleSpeed
    readonly property bool fuelLow: Vehicle.online && bus.FuelLevel < 12
    readonly property bool overheating: bus.CoolantOverheat || bus.CoolantTemp >= 118

    // Power-on check: needles sweep to the end stop and back, every lamp
    // lights once.
    property bool lampCheck: startupSweep
    property real sweep: 0

    SequentialAnimation {
        running: startupSweep
        NumberAnimation { target: window; property: "sweep"; from: 0; to: 1; duration: 700; easing.type: Easing.OutCubic }
        PauseAnimation { duration: 180 }
        NumberAnimation { target: window; property: "sweep"; to: 0; duration: 700; easing.type: Easing.InOutCubic }
        ScriptAction { script: window.lampCheck = false }
    }

    // Shared 2 Hz flasher for lamps that blink on their own (ESC intervening).
    property bool flash: false
    Timer {
        interval: 250
        repeat: true
        running: true
        onTriggered: window.flash = !window.flash
    }

    function lit(state) {
        return lampCheck || !!state
    }

    readonly property var message: {
        if (lampCheck)
            return null
        if (!Vehicle.online) {
            return {
                level: "info",
                title: "No CAN data",
                detail: Vehicle.linkError !== ""
                        ? Vehicle.interfaceName + ": " + Vehicle.linkError
                        : "Waiting for frames on " + Vehicle.interfaceName
            }
        }
        // With the ignition on and the engine stopped these lamps are lit by
        // design, so they only become messages once the engine runs.
        if (bus.OilPressureLow && bus.EngineRunning)
            return { level: "red", title: "Oil pressure low", detail: "Stop the engine as soon as it is safe" }
        if (overheating)
            return { level: "red", title: "Engine overheating", detail: "Pull over and let the engine cool down" }
        if (bus.ChargingFault && bus.EngineRunning)
            return { level: "red", title: "Charging system fault", detail: "Battery is not being charged" }
        if (bus.ParkingBrake && speed > 5)
            return { level: "red", title: "Parking brake on", detail: "Release the parking brake" }
        if (bus.SeatbeltUnfastened && speed > 15)
            return { level: "red", title: "Fasten seat belt", detail: "" }
        if (bus.DoorOpen)
            return { level: "amber", title: "Door open", detail: speed > 3 ? "Close the door before driving" : "" }
        if (bus.AbsFault)
            return { level: "amber", title: "ABS fault", detail: "Brakes still work, ABS is off" }
        if (bus.CheckEngine)
            return { level: "amber", title: "Check engine", detail: "Have the vehicle inspected soon" }
        if (fuelLow)
            return { level: "amber", title: "Fuel low", detail: Math.round(bus.FuelLevel) + " % left in the tank" }
        if (bus.EscOff)
            return { level: "amber", title: "ESC off", detail: "" }
        return null
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Item {
        id: stage

        width: 1920
        height: 720
        anchors.centerIn: parent
        scale: Math.min(window.width / width, window.height / height)

        // Tachometer
        Dial {
            id: tacho
            x: 70
            y: 60
            width: 600
            height: 600
            minimumValue: 0
            maximumValue: 8000
            majorStep: 1000
            minorDivisions: 2
            labelDivisor: 1000
            redFrom: 6500
            smooth: !window.lampCheck
            value: window.lampCheck ? window.sweep * maximumValue : bus.EngineSpeed

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: -6
                text: "×1000 rpm"
                color: Theme.muted
                font.family: Theme.font
                font.pixelSize: 18
            }

            GearDisplay {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: 14
                lever: Vehicle.online ? bus.GearLeverText : ""
                engaged: bus.GearActual
            }
        }

        SegmentBar {
            x: tacho.x + tacho.width / 2 - width / 2
            y: tacho.y + tacho.height - 92
            icon: Icons.coolant
            lowLabel: "C"
            highLabel: "H"
            fraction: (bus.CoolantTemp - 50) / 80
            warn: window.overheating
            warnColor: Theme.red
        }

        // Speedometer
        Dial {
            id: speedo
            x: 1250
            y: 60
            width: 600
            height: 600
            minimumValue: 0
            maximumValue: 260
            majorStep: 20
            minorDivisions: 2
            smooth: !window.lampCheck
            value: window.lampCheck ? window.sweep * maximumValue : window.speed

            Column {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -6

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: Vehicle.online || window.lampCheck ? Math.round(speedo.shown) : "\u2014"
                    color: Vehicle.online || window.lampCheck ? Theme.text : Theme.dim
                    font.family: Theme.font
                    font.pixelSize: 128
                    font.weight: Font.Medium
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "km/h"
                    color: Theme.muted
                    font.family: Theme.font
                    font.pixelSize: 24
                }
            }
        }

        SegmentBar {
            x: speedo.x + speedo.width / 2 - width / 2
            y: speedo.y + speedo.height - 92
            icon: Icons.fuel
            lowLabel: "E"
            highLabel: "F"
            fraction: bus.FuelLevel / 100
            warn: window.fuelLow
        }

        // Centre column
        Item {
            id: middle
            x: 705
            width: 510
            height: parent.height

            Telltale {
                x: 0
                y: 34
                width: 50
                height: 50
                icon: Icons.turnLeft
                color: Theme.green
                on: window.lit(bus.TurnLeft)
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 36
                spacing: 18

                Telltale { icon: Icons.highBeam; color: Theme.blue; on: window.lit(bus.HighBeam) }
                Telltale { icon: Icons.lowBeam; color: Theme.green; on: window.lit(bus.LowBeam) }
                Telltale { icon: Icons.parkingBrake; color: Theme.red; on: window.lit(bus.ParkingBrake) }
                Telltale { icon: Icons.seatbelt; color: Theme.red; on: window.lit(bus.SeatbeltUnfastened) }
                Telltale { icon: Icons.abs; color: Theme.amber; on: window.lit(bus.AbsFault) }
                Telltale {
                    icon: Icons.esc
                    color: Theme.amber
                    on: window.lit(bus.EscOff || (bus.EscActive && window.flash))
                }
            }

            Telltale {
                x: parent.width - width
                y: 34
                width: 50
                height: 50
                icon: Icons.turnRight
                color: Theme.green
                on: window.lit(bus.TurnRight)
            }

            MessageBanner {
                y: 126
                width: parent.width
                message: window.message
            }

            FaultPanel {
                y: 256
                width: parent.width
                height: 250
                model: Vehicle.faults
                count: Vehicle.faults.count
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 540
                spacing: 34

                Telltale { icon: Icons.checkEngine; color: Theme.amber; on: window.lit(bus.CheckEngine) }
                Telltale { icon: Icons.oilPressure; color: Theme.red; on: window.lit(bus.OilPressureLow) }
                Telltale { icon: Icons.battery; color: Theme.red; on: window.lit(bus.ChargingFault) }
                Telltale { icon: Icons.coolant; color: Theme.red; on: window.lit(window.overheating) }
                Telltale { icon: Icons.fuel; color: Theme.amber; on: window.lit(window.fuelLow) }
            }

            InfoStrip {
                y: 620
                width: parent.width
                odometer: bus.Odometer
                trip: Vehicle.tripKm
                outsideTemp: bus.OutsideTemp
                online: Vehicle.online
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 676
                text: Vehicle.online ? Vehicle.interfaceName + "  ·  " + Vehicle.frameRate + " frames/s"
                                     : Vehicle.interfaceName + "  ·  offline"
                color: Theme.dim
                font.family: Theme.mono
                font.pixelSize: 14
            }
        }
    }
}
