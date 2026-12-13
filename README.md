# instrument-cluster

A car instrument cluster in Qt 6 (QML for the screen, C++ underneath) that
gets its data from SocketCAN. I built it to learn how a cluster actually
consumes the bus: raw frames come in, get decoded with a DBC file, and the
gauges just bind to signal names.

You don't need any hardware. It runs on a virtual `vcan0` interface, and the
data comes from a small driving simulator, a recorded log, or a game
(BeamNG.drive, Live for Speed, Euro Truck Simulator 2).

![Driving](docs/driving.png)

## What's on screen

Speedometer and tachometer, the selector position and the gear actually
engaged, fuel and coolant bars, odometer and trip, outside temperature and a
clock. The usual telltales are there too: indicators, beams, parking brake,
seat belt, ABS, ESC, check engine, oil pressure, charging, coolant and low
fuel.

When something is wrong the cluster shows one message at a time, the most
important first, and stored trouble codes show up in a fault list.

![Faults](docs/faults.png)

If no frames arrive for a second it says "No CAN data" and keeps waiting, so
you can start it before `vcan0` even exists.

![No signal](docs/no-signal.png)

## How the data gets there

All the tools (simulator, game bridges) encode frames with cantools from
`dbc/cluster.dbc` and send them to `vcan0`. The cluster reads them with a raw
`CAN_RAW` socket, or through QtSerialBus if you pass `--plugin`, and decodes
them with its own DBC parser using the same file.

The C++ side doesn't know what speed or RPM is. Every signal in the DBC is
published to QML under its own name, so the QML is just:

```qml
Dial { value: Vehicle.bus.EngineSpeed }
Telltale { on: Vehicle.bus.ParkingBrake }
```

Signals with a value table also get a text version, so `GearLeverText` is
`"D"` when `GearLever` is 3. If you add a signal to the DBC you can use it in
QML straight away, no C++ changes.

The messages on the bus:

| ID | Message | Cycle | What's in it |
| --- | --- | --- | --- |
| 0x0C0 | ENGINE_1 | 20 ms | engine speed, throttle, running flag |
| 0x160 | ABS_1 | 20 ms | vehicle speed, ABS/ESC state |
| 0x1A0 | TCM_1 | 50 ms | selector, actual gear |
| 0x2C0 | ENGINE_2 | 100 ms | coolant, oil pressure, fuel, battery |
| 0x3A0 | BODY_1 | 100 ms | lamps, belt, door, outside temp, odometer |
| 0x6F0 | DIAG_DTC | 200 ms | trouble codes, one per frame |

Some signals are Motorola byte order and some Intel, on purpose, so the
decoder has to handle both. Sending `DtcCount = 0` clears the fault list.

## Building

I use Ubuntu 22.04 with the Qt 6.2.4 from apt. Newer Qt 6 versions should
work too.

```bash
sudo apt install build-essential cmake libgl-dev \
    qt6-base-dev qt6-declarative-dev \
    qml6-module-qtqml qml6-module-qtquick qml6-module-qtquick-window \
    qml6-module-qtquick-shapes qml6-module-qtqml-workerscript \
    can-utils python3-pip

# only needed for --plugin
sudo apt install libqt6serialbus6-dev libqt6serialbus6-bin

cmake -S . -B build
cmake --build build -j
ctest --test-dir build

pip install -r tools/requirements.txt
```

On Ubuntu 24.04 pip won't install system-wide, so make a venv first
(`python3 -m venv .venv && . .venv/bin/activate`).

## Running it

Set up the virtual bus (once after every reboot) and start the cluster:

```bash
sudo tools/setup_vcan.sh
./build/cluster
```

`-i can0` uses a different interface and `-f` goes full screen.

Then, in another terminal, give it something to show. The simulator drives a
city and highway loop with an automatic gearbox:

```bash
python3 tools/sim_drive.py
python3 tools/sim_drive.py --faults    # overheating, low fuel, trouble codes
python3 tools/sim_drive.py --manual    # drive it yourself with the keyboard
```

Or play back one of the logs in `logs/`:

```bash
canplayer -I logs/mixed_drive.log -l i
```

can-utils work as usual if you want to poke at the bus by hand:

```bash
candump vcan0 | python3 -m cantools decode dbc/cluster.dbc
cansend vcan0 3A0#1100000000000000    # left indicator + parking brake
```

### From a game

BeamNG.drive and Live for Speed can send OutGauge packets over UDP. Turn it
on in the game, point it at this machine on port 4444, and run:

```bash
python3 tools/outgauge_bridge.py
```

For ETS2 and ATS the bridge reads from
[ets2-telemetry-server](https://github.com/Funbit/ets2-telemetry-server),
which runs next to the game:

```bash
python3 tools/ets2_bridge.py --server 192.168.1.20
```

## Known gaps

Multiplexed DBC signals aren't supported, the trip meter resets when you
restart the cluster, and only the common trouble codes have a description.

## License

MIT
