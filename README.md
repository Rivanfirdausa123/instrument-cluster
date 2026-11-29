# Instrument Cluster

A car instrument cluster written in Qt 6 (QML front end, C++ back end) that
reads its data from a Linux SocketCAN interface. Signals are decoded at
runtime from a DBC file, so the same file drives the cluster, the Python
simulator and the game bridges.

No hardware is needed. Everything runs on a virtual `vcan0` interface, fed by
a driving simulator, a recorded log, or telemetry from BeamNG.drive, Live for
Speed or Euro Truck Simulator 2.

![Driving](docs/driving.png)

![Faults](docs/faults.png)

## What it shows

- Speedometer and tachometer with a red zone, needle damping and a power-on
  sweep
- Selector position (P R N D S) and the engaged gear
- Telltales: indicators, low and high beam, parking brake, seat belt, ABS,
  ESC, check engine, oil pressure, charging, coolant temperature, low fuel
- Fuel and coolant temperature bars
- One driver message at a time, picked by priority (oil pressure first, ESC
  off last)
- Fault memory with the trouble codes sent on the bus
- Odometer, trip, outside temperature, clock, bus frame rate
- "No CAN data" after one second without frames. The cluster keeps
  retrying, so it can be started before `vcan0` exists.

![No signal](docs/no-signal.png)

## How it fits together

```
 tools/sim_drive.py ────────┐
 tools/outgauge_bridge.py ──┤  encoded with cantools
 tools/ets2_bridge.py ──────┼──────────────────────►  vcan0 (SocketCAN)
 canplayer logs/*.log ──────┘  from dbc/cluster.dbc     │
                                                        ▼
              ┌──────────────────────────────────────────────────┐
              │ cluster (C++)                                    │
              │   SocketCanSource   raw CAN_RAW socket           │
              │   QCanBusSource     same through QtSerialBus     │
              │   dbc::Database     decodes with the same DBC    │
              │   Vehicle           signals as QQmlPropertyMap   │
              │   FaultList         list model for the DTCs      │
              └────────────────────────┬─────────────────────────┘
                                       │  Vehicle.bus.EngineSpeed, ...
                                       ▼
                                QML  (qml/*.qml)
```

The back end does not know about speed or RPM. It publishes every signal in
the DBC under its own name, and QML binds to it directly:

```qml
Dial { value: Vehicle.bus.EngineSpeed }
Telltale { on: Vehicle.bus.ParkingBrake }
```

Signals with a value table also get a text entry, e.g. `GearLeverText` is
`"D"` when `GearLever` is 3. A new signal added to the DBC shows up in QML
without touching C++.

## The bus

`dbc/cluster.dbc`: standard 11-bit IDs, 8-byte frames.

| ID | Message | Sender | Cycle | Signals |
| --- | --- | --- | --- | --- |
| 0x0C0 | ENGINE_1 | ECM | 20 ms | EngineSpeed, ThrottlePosition, EngineRunning, alive counter |
| 0x160 | ABS_1 | ABS | 20 ms | VehicleSpeed (Motorola), AbsFault, EscActive, EscOff, LongAcceleration (signed) |
| 0x1A0 | TCM_1 | TCM | 50 ms | GearLever (P/R/N/D/S), GearActual, TransOilTemp |
| 0x2C0 | ENGINE_2 | ECM | 100 ms | CoolantTemp, OilPressure, FuelLevel, BatteryVoltage, warning bits |
| 0x3A0 | BODY_1 | BCM | 100 ms | Indicators, beams, parking brake, seat belt, door, OutsideTemp, Odometer (24-bit Motorola) |
| 0x6F0 | DIAG_DTC | ECM | 200 ms | DtcCount, DtcIndex, DtcCode (SAE J2012), DtcStatus |

Byte order is mixed on purpose, to exercise both paths in the decoder.

Trouble codes go out one per frame, round robin. `DtcCount = 0` means the
fault memory is empty, which is how a "clear codes" reaches the cluster.

## Building

Developed on Ubuntu 22.04 with its Qt 6.2.4 packages. Any Qt 6.2 or newer should do.

```bash
sudo apt install build-essential cmake libgl-dev \
    qt6-base-dev qt6-declarative-dev \
    qml6-module-qtqml qml6-module-qtquick qml6-module-qtquick-window \
    qml6-module-qtquick-shapes qml6-module-qtqml-workerscript \
    can-utils python3-pip

# optional: --plugin support through QtSerialBus
sudo apt install libqt6serialbus6-dev libqt6serialbus6-bin

cmake -S . -B build
cmake --build build -j
ctest --test-dir build
```

Python tools:

```bash
pip install -r tools/requirements.txt
```

On Ubuntu 24.04 and later pip refuses system-wide installs; use a virtual
environment (`python3 -m venv .venv && . .venv/bin/activate`) first.

## Running

Create the virtual bus once per boot:

```bash
sudo tools/setup_vcan.sh
```

Start the cluster:

```bash
./build/cluster                 # listens on vcan0
./build/cluster -i can0 -f      # real interface, full screen
./build/cluster --plugin socketcan -i vcan0   # read through QCanBus instead
```

Then pick a data source in another terminal.

### Simulator

```bash
python3 tools/sim_drive.py                    # city and highway loop
python3 tools/sim_drive.py --route highway
python3 tools/sim_drive.py --faults           # overheating, low fuel, DTCs
python3 tools/sim_drive.py --manual           # drive it from the keyboard
```

The simulator models a 1.4 t hatchback with a six-speed automatic: a torque
curve, gear ratios, drag, shift points that depend on pedal position, and a
start-up sequence (door, belt, engine, parking brake, selector). In
`--manual` mode the arrow keys work the pedals and the indicators, and the
other keys toggle lamps, inject random trouble codes or clear them. The
key list is shown in the terminal.

### Recorded logs

Two simulator runs are included in candump format: `logs/mixed_drive.log`
(75 s, city and highway) and `logs/faults_drive.log` (45 s, overheating and
trouble codes).

```bash
canplayer -I logs/mixed_drive.log -l i       # loop forever
```

To record your own: `candump -L vcan0 > my_drive.log`, or let the simulator
write one without a bus: `python3 tools/sim_drive.py --no-bus --log out.log --duration 60`.

### can-utils

```bash
candump vcan0 | python3 -m cantools decode dbc/cluster.dbc   # live decode
cansend vcan0 3A0#1100000000000000                           # left indicator, park brake
cangen vcan0 -g 1 -I r -L 8                                  # random frames as a stress test
```

### Games

**BeamNG.drive / Live for Speed (OutGauge)**

Enable OutGauge in the game and point it at the machine running the bridge
(port 4444 by default). In BeamNG this is under Options, Other, in LFS it
is the `OutGauge` lines in `cfg.txt`.

```bash
python3 tools/outgauge_bridge.py --port 4444
```

OutGauge has no odometer, so the bridge counts distance itself from
`--odometer` onwards.

**Euro Truck Simulator 2 / American Truck Simulator**

The SCS Telemetry SDK is a plugin loaded by the game. The bridge reads it
through [ets2-telemetry-server](https://github.com/Funbit/ets2-telemetry-server),
which runs next to the game and serves the values as JSON:

```bash
python3 tools/ets2_bridge.py --server 192.168.1.20
```

Both bridges send at the DBC cycle times, not at the game's frame rate,
and go quiet when the game stops sending.

## Layout

```
dbc/cluster.dbc            bus definition, shared by C++ and Python
src/
  main.cpp                 command line, QML engine
  can/dbc.*                DBC parser and signal decoder, no Qt
  can/can_source.h         interface for frame sources
  can/socketcan_source.*   CAN_RAW socket + QSocketNotifier
  can/qcanbus_source.*     same through QtSerialBus
  cluster/vehicle.*        decodes frames, publishes signals, bus timeout, trip
  cluster/fault_list.*     DTC list model and descriptions
qml/
  Main.qml                 layout, driver messages, lamp check
  Dial.qml                 round gauge
  Telltale.qml, Icons.js   lamps, drawn as paths on a 48 x 48 grid
  GearDisplay.qml, SegmentBar.qml, FaultPanel.qml, MessageBanner.qml, InfoStrip.qml
tools/
  clusterbus.py            DBC-driven periodic sender used by all tools
  sim_drive.py             driving simulator
  outgauge_bridge.py       BeamNG / LFS
  ets2_bridge.py           ETS2 / ATS
  setup_vcan.sh
tests/dbc_test.cpp         decoder checked against frames encoded by cantools
logs/                      sample candump logs
```

## Limitations

- Multiplexed DBC signals are not supported.
- The trip meter resets when the cluster restarts.
- DTC descriptions cover the generic SAE codes the simulator uses plus a few
  common ones; anything else shows as "Manufacturer specific fault".

## License

MIT, see [LICENSE](LICENSE).
