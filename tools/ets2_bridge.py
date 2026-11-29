#!/usr/bin/env python3
"""Forward Euro Truck Simulator 2 / American Truck Simulator telemetry to vcan0.

ETS2 exposes its data through the SCS Telemetry SDK, which is a plugin DLL
loaded by the game. This bridge reads it from ets2-telemetry-server
(github.com/Funbit/ets2-telemetry-server), which wraps the SDK plugin and
serves the values as JSON over HTTP. The game and the server usually run on
Windows; the bridge can run on the Linux machine with the cluster.

    python3 tools/ets2_bridge.py --server 192.168.1.20
    python3 tools/ets2_bridge.py --server 192.168.1.20 --rate 30
"""

import argparse
import json
import time
import urllib.error
import urllib.request

from clusterbus import ClusterBus

PSI_TO_BAR = 0.0689476


def fetch(url, timeout):
    with urllib.request.urlopen(url, timeout=timeout) as response:
        return json.load(response)


def apply(bus, data):
    truck = data.get("truck", {})
    rpm = float(truck.get("engineRpm", 0.0))
    speed = abs(float(truck.get("speed", 0.0)))
    gear = int(truck.get("displayedGear", truck.get("gear", 0)))

    if gear < 0:
        lever, engaged = 1, 0
    elif gear == 0:
        lever, engaged = 2, 0
    else:
        lever, engaged = 3, gear

    capacity = float(truck.get("fuelCapacity", 0.0)) or 1.0
    fuel = 100.0 * float(truck.get("fuel", 0.0)) / capacity

    bus.set(
        EngineSpeed=rpm,
        EngineRunning=int(bool(truck.get("engineOn", rpm > 300))),
        ThrottlePosition=float(truck.get("gameThrottle", 0.0)) * 100,
        VehicleSpeed=speed,
        GearLever=lever,
        GearActual=min(engaged, 15),
        CoolantTemp=float(truck.get("waterTemperature", 0.0)),
        CoolantOverheat=int(bool(truck.get("waterTemperatureWarningOn", False))),
        OilPressure=float(truck.get("oilPressure", 0.0)) * PSI_TO_BAR,
        OilPressureLow=int(bool(truck.get("oilPressureWarningOn", False))),
        BatteryVoltage=float(truck.get("batteryVoltage", 0.0)),
        ChargingFault=int(bool(truck.get("batteryVoltageWarningOn", False))),
        FuelLevel=fuel,
        TurnLeft=int(bool(truck.get("blinkerLeftOn", False))),
        TurnRight=int(bool(truck.get("blinkerRightOn", False))),
        HighBeam=int(bool(truck.get("lightsBeamHighOn", False))),
        LowBeam=int(bool(truck.get("lightsBeamLowOn", False))),
        ParkingBrake=int(bool(truck.get("parkBrakeOn", False))),
        Odometer=float(truck.get("odometer", 0.0)),
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--server", default="127.0.0.1", help="host running ets2-telemetry-server")
    parser.add_argument("--port", type=int, default=25555, help="server port (default: 25555)")
    parser.add_argument("--rate", type=float, default=20.0, help="polls per second (default: 20)")
    parser.add_argument("-c", "--channel", default="vcan0", help="CAN interface (default: vcan0)")
    parser.add_argument("--log", metavar="FILE", help="also write a candump log")
    args = parser.parse_args()

    url = f"http://{args.server}:{args.port}/api/ets2/telemetry"
    period = 1.0 / max(1.0, args.rate)
    bus = ClusterBus(args.channel, log_path=args.log)
    print(f"polling {url}, sending on {args.channel}")
    print("waiting for the game")

    connected = False
    next_poll = 0.0
    try:
        while True:
            now = time.monotonic()
            if now >= next_poll:
                next_poll = now + period
                try:
                    data = fetch(url, timeout=period * 2)
                    game_running = bool(data.get("game", {}).get("connected", False))
                except (urllib.error.URLError, OSError, ValueError) as exc:
                    if connected:
                        print(f"lost server: {exc}")
                    game_running = False
                    data = None

                if game_running != connected:
                    connected = game_running
                    print("game connected" if connected else "waiting for the game")
                if connected:
                    apply(bus, data)

            # Only talk on the bus while the game is up, so the cluster shows
            # "no data" when it is not.
            if connected:
                bus.tick(now)
            time.sleep(0.002)
    except KeyboardInterrupt:
        pass
    finally:
        bus.close()


if __name__ == "__main__":
    main()
