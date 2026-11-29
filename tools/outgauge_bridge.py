#!/usr/bin/env python3
"""Forward OutGauge telemetry (BeamNG.drive, Live for Speed) to vcan0.

The game sends one UDP packet per frame. The bridge keeps the latest values
and puts them on the bus at the DBC cycle times, so the cluster sees the
same traffic as from the simulator.

    python3 tools/outgauge_bridge.py                 # listens on 0.0.0.0:4444
    python3 tools/outgauge_bridge.py --port 30000 --channel vcan0

BeamNG.drive: Options > Other > OutGauge support, IP of this machine, port 4444.
Live for Speed: in cfg.txt set "OutGauge Mode 1", "OutGauge IP", "OutGauge Port".
"""

import argparse
import socket
import struct
import time

from clusterbus import ClusterBus

# struct OutGaugePack from the LFS InSim documentation. The trailing ID is
# optional, BeamNG always sends it.
PACKET = struct.Struct("<I4sHBBfffffffIIfff16s16s")
PACKET_WITH_ID = struct.Struct("<I4sHBBfffffffIIfff16s16si")

DL_SHIFT = 1 << 0
DL_FULLBEAM = 1 << 1
DL_HANDBRAKE = 1 << 2
DL_TC = 1 << 4
DL_SIGNAL_L = 1 << 5
DL_SIGNAL_R = 1 << 6
DL_OILWARN = 1 << 8
DL_BATTERY = 1 << 9
DL_ABS = 1 << 10

# Stop sending when the game goes quiet, so the cluster shows "no data"
# instead of freezing on the last frame.
SILENCE_TIMEOUT = 1.0


def decode(packet):
    if len(packet) >= PACKET_WITH_ID.size:
        fields = PACKET_WITH_ID.unpack_from(packet)
    elif len(packet) >= PACKET.size:
        fields = PACKET.unpack_from(packet)
    else:
        return None
    (_time, _car, _flags, gear, _plid, speed, rpm, _turbo, eng_temp, fuel,
     oil_pressure, _oil_temp, _dash_lights, show_lights, throttle, brake,
     _clutch, _display1, _display2) = fields[:19]
    return {
        "gear": gear,
        "speed": speed,
        "rpm": rpm,
        "eng_temp": eng_temp,
        "fuel": fuel,
        "oil_pressure": oil_pressure,
        "lights": show_lights,
        "throttle": throttle,
        "brake": brake,
    }


def apply(bus, data):
    gear = data["gear"]  # 0 = R, 1 = N, 2 = first
    if gear == 0:
        lever, engaged = 1, 0
    elif gear == 1:
        lever, engaged = 2, 0
    else:
        lever, engaged = 3, gear - 1

    lights = data["lights"]
    rpm = max(0.0, data["rpm"])
    bus.set(
        EngineSpeed=rpm,
        EngineRunning=int(rpm > 300),
        ThrottlePosition=data["throttle"] * 100,
        VehicleSpeed=abs(data["speed"]) * 3.6,
        GearLever=lever,
        GearActual=min(engaged, 15),
        CoolantTemp=data["eng_temp"],
        CoolantOverheat=int(data["eng_temp"] > 118),
        FuelLevel=data["fuel"] * 100,
        OilPressure=data["oil_pressure"],
        OilPressureLow=int(bool(lights & DL_OILWARN)),
        ChargingFault=int(bool(lights & DL_BATTERY)),
        EscActive=int(bool(lights & (DL_TC | DL_ABS))),
        TurnLeft=int(bool(lights & DL_SIGNAL_L)),
        TurnRight=int(bool(lights & DL_SIGNAL_R)),
        HighBeam=int(bool(lights & DL_FULLBEAM)),
        LowBeam=1,
        ParkingBrake=int(bool(lights & DL_HANDBRAKE)),
        BatteryVoltage=14.0 if rpm > 300 else 12.4,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default="0.0.0.0", help="address to listen on (default: all)")
    parser.add_argument("--port", type=int, default=4444, help="UDP port (default: 4444)")
    parser.add_argument("-c", "--channel", default="vcan0", help="CAN interface (default: vcan0)")
    parser.add_argument("--odometer", type=float, default=48213.7,
                        help="starting odometer in km; OutGauge has none, so it is counted here")
    parser.add_argument("--log", metavar="FILE", help="also write a candump log")
    args = parser.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((args.host, args.port))
    sock.settimeout(0.005)

    bus = ClusterBus(args.channel, log_path=args.log)
    print(f"listening for OutGauge on {args.host}:{args.port}, sending on {args.channel}")

    last_packet = None
    packets = 0
    odometer = args.odometer
    try:
        while True:
            try:
                payload, _ = sock.recvfrom(256)
                data = decode(payload)
                if data:
                    apply(bus, data)
                    now = time.monotonic()
                    if last_packet is None:
                        print("receiving telemetry")
                    else:
                        odometer += abs(data["speed"]) * (now - last_packet) / 1000.0
                    bus.set(Odometer=odometer)
                    last_packet = now
                    packets += 1
            except socket.timeout:
                pass

            now = time.monotonic()
            if last_packet is not None:
                if now - last_packet < SILENCE_TIMEOUT:
                    bus.tick(now)
                else:
                    print(f"telemetry stopped after {packets} packets")
                    last_packet = None
                    packets = 0
    except KeyboardInterrupt:
        pass
    finally:
        bus.close()
        sock.close()


if __name__ == "__main__":
    main()
