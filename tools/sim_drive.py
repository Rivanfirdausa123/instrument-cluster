#!/usr/bin/env python3
"""Drive a simulated car and put its CAN traffic on vcan0.

Scripted drives:

    python3 tools/sim_drive.py                     # mixed city / highway loop
    python3 tools/sim_drive.py --route city
    python3 tools/sim_drive.py --faults            # overheating, low fuel, DTCs

Drive it yourself from the terminal:

    python3 tools/sim_drive.py --manual

Write a candump log instead of sending (runs faster than real time):

    python3 tools/sim_drive.py --no-bus --log logs/drive.log --duration 90
"""

import argparse
import math
import random
import time

from clusterbus import ClusterBus

DT = 0.01  # simulation step, seconds

# Six-speed automatic, front wheel drive hatchback
GEAR_RATIOS = [4.17, 2.34, 1.52, 1.14, 0.87, 0.69]
FINAL_DRIVE = 3.36
WHEEL_RADIUS = 0.317  # m
MASS = 1450.0  # kg
PEAK_TORQUE = 250.0  # Nm
IDLE_RPM = 780.0
LIMIT_RPM = 6600.0
SHIFT_TIME = 0.35  # s

# Target speed (km/h), how hard to get there (0..1), seconds to hold it
ROUTES = {
    "city": [
        (0, 0.0, 3), (50, 0.45, 8), (30, 0.5, 4), (0, 0.55, 4),
        (60, 0.55, 10), (0, 0.7, 5),
    ],
    "highway": [
        (0, 0.0, 3), (80, 0.6, 4), (120, 0.75, 14), (135, 1.0, 6),
        (100, 0.4, 8), (60, 0.5, 4), (0, 0.6, 5),
    ],
    "mixed": [
        (0, 0.0, 3), (45, 0.4, 6), (0, 0.5, 4), (70, 0.6, 5),
        (120, 0.9, 10), (90, 0.45, 6), (40, 0.6, 4), (0, 0.8, 5),
    ],
}

# Things that can go wrong in --faults mode, and in manual mode with 'f'
FAULTS = ["P0217", "P0420", "P0300", "P0562", "C0035", "U0121"]


def torque_curve(rpm):
    """Fraction of peak torque, rough naturally aspirated shape."""
    if rpm < 1000:
        return 0.6 + 0.15 * (rpm / 1000)
    if rpm < 2000:
        return 0.75 + 0.25 * ((rpm - 1000) / 1000)
    if rpm < 4800:
        return 1.0
    return max(0.0, 1.0 - 0.35 * ((rpm - 4800) / 1800))


class Car:
    def __init__(self, outside_temp=27.5, fuel=64.0):
        self.speed = 0.0  # m/s
        self.accel = 0.0
        self.rpm = 0.0
        self.gear = 1
        self.shift_timer = 0.0
        self.lever = "P"
        self.engine_on = False
        self.throttle = 0.0
        self.brake = 0.0
        self.coolant = outside_temp
        self.fuel = fuel
        self.odometer = 48213.7
        self.outside_temp = outside_temp
        self.overheat = False

    def wheel_rpm(self):
        return self.speed / WHEEL_RADIUS * 60 / (2 * math.pi)

    def step(self, dt):
        driving = self.engine_on and self.lever in ("D", "S", "R")
        ratio = GEAR_RATIOS[self.gear - 1] * FINAL_DRIVE

        # Engine speed follows the wheels in gear, with slip at low speed
        if not self.engine_on:
            target_rpm = 0.0
        elif not driving or self.shift_timer > 0:
            target_rpm = IDLE_RPM + self.throttle * (2600 if not driving else 400)
        else:
            coupled = self.wheel_rpm() * ratio
            launch = IDLE_RPM + self.throttle * 1700
            target_rpm = max(coupled, launch if self.speed < 4 else IDLE_RPM)
        target_rpm = min(target_rpm, LIMIT_RPM)
        self.rpm += (target_rpm - self.rpm) * min(1.0, dt * 9)

        force = 0.0
        if driving and self.shift_timer <= 0:
            torque = PEAK_TORQUE * torque_curve(self.rpm) * self.throttle
            if self.rpm >= LIMIT_RPM - 20:
                torque = 0.0  # limiter cut
            force = torque * ratio * 0.9 / WHEEL_RADIUS
            if self.lever == "R":
                force = -force * 0.5
        drag = 0.4 * self.speed * abs(self.speed) + 180 * (1 if self.speed > 0.05 else 0)
        braking = self.brake * 9.0 * MASS

        if self.speed > 0:
            accel = (force - drag - braking) / MASS
        elif self.speed < 0:
            accel = (force + drag + braking) / MASS
        else:
            accel = force / MASS if abs(force) > braking + 180 else 0.0
        accel = max(-10.0, min(4.5, accel))

        new_speed = self.speed + accel * dt
        if self.speed > 0 > new_speed or self.speed < 0 < new_speed:
            new_speed = 0.0  # brakes stop the car, they do not reverse it
        self.accel = (new_speed - self.speed) / dt
        self.speed = new_speed

        self._shift(dt)

        # Slow stuff, sped up so it shows within a short demo
        if self.engine_on:
            warm = 92.0 if not self.overheat else 124.0
            self.coolant += (warm - self.coolant) * dt * (0.05 if not self.overheat else 0.08)
            self.fuel = max(0.0, self.fuel - dt * (0.002 + 0.04 * self.throttle))
        else:
            self.coolant += (self.outside_temp - self.coolant) * dt * 0.005
        self.odometer += abs(self.speed) * dt / 1000.0

    def _shift(self, dt):
        if self.shift_timer > 0:
            self.shift_timer -= dt
            return
        if self.lever not in ("D", "S"):
            self.gear = 1
            return
        sporty = 1.0 if self.lever == "S" else 0.0
        up_at = 2100 + max(self.throttle, sporty * 0.7) * 3900
        down_at = 1150 + max(self.throttle, sporty * 0.5) * 1700
        coupled = self.wheel_rpm() * GEAR_RATIOS[self.gear - 1] * FINAL_DRIVE
        if coupled > up_at and self.gear < len(GEAR_RATIOS):
            self.gear += 1
            self.shift_timer = SHIFT_TIME
        elif self.gear > 1:
            lower = self.wheel_rpm() * GEAR_RATIOS[self.gear - 2] * FINAL_DRIVE
            if coupled < down_at and lower < up_at * 0.85:
                self.gear -= 1
                self.shift_timer = SHIFT_TIME * 0.7


class Body:
    """Lamps and switches the BCM would report."""

    def __init__(self):
        self.turn = None  # "left", "right" or None
        self.hazard = False
        self.high_beam = False
        self.low_beam = True
        self.parking_brake = True
        self.seatbelt = False
        self.door = False
        self.esc_off = False

    def blink(self, t):
        return (t % 0.7) < 0.36


def publish(bus, car, body, t, warnings):
    blink = body.blink(t)
    kmh = abs(car.speed) * 3.6
    bus.set(
        EngineSpeed=car.rpm,
        ThrottlePosition=car.throttle * 100,
        EngineRunning=int(car.engine_on),
        VehicleSpeed=kmh,
        LongAcceleration=car.accel,
        AbsFault=int(warnings.get("abs", False)),
        EscActive=int(car.brake > 0.85 and kmh > 30),
        EscOff=int(body.esc_off),
        GearLever={"P": 0, "R": 1, "N": 2, "D": 3, "S": 4}[car.lever],
        GearActual=car.gear if car.lever in ("D", "S") and car.shift_timer <= 0 else 0,
        TransOilTemp=car.coolant - 5,
        CoolantTemp=car.coolant,
        OilPressure=0.0 if not car.engine_on else min(5.0, 0.9 + car.rpm / 1500),
        FuelLevel=car.fuel,
        BatteryVoltage=14.1 if car.engine_on else 12.4,
        CheckEngine=int(warnings.get("mil", False)),
        OilPressureLow=int(not car.engine_on or warnings.get("oil", False)),
        CoolantOverheat=int(car.coolant > 118),
        ChargingFault=int(not car.engine_on or warnings.get("charging", False)),
        TurnLeft=int((body.turn == "left" or body.hazard) and blink),
        TurnRight=int((body.turn == "right" or body.hazard) and blink),
        HighBeam=int(body.high_beam),
        LowBeam=int(body.low_beam),
        ParkingBrake=int(body.parking_brake),
        SeatbeltUnfastened=int(not body.seatbelt),
        DoorOpen=int(body.door),
        OutsideTemp=car.outside_temp,
        Odometer=car.odometer,
    )


class Route:
    """Turns a list of (target speed, effort, hold) into pedal positions."""

    def __init__(self, legs):
        self.legs = legs
        self.leg = 0
        self.hold = None
        self.integral = 0.0

    def pedals(self, car, dt):
        target, effort, hold = self.legs[self.leg]
        kmh = car.speed * 3.6
        error = target - kmh

        if abs(error) < 4 or (target == 0 and kmh < 0.5):
            self.hold = hold if self.hold is None else self.hold - dt
            if self.hold <= 0:
                self.leg = (self.leg + 1) % len(self.legs)
                self.hold = None

        if target == 0 and kmh < 0.5:
            self.integral = 0.0
            return 0.0, 0.4
        if error < -4 or target == 0:
            self.integral = max(0.0, self.integral - dt * 0.2)
            return 0.0, min(0.9, effort * min(1.0, -error / 30) + 0.1)

        # PI controller on the throttle, limited by how hard this leg drives
        if abs(error) < 12:  # no wind-up while still accelerating
            self.integral = max(0.0, min(0.6, self.integral + error * dt * 0.01))
        throttle = self.integral + error * 0.03 * (0.5 + effort)
        return max(0.0, min(max(effort, 0.25), throttle)), 0.0

    @property
    def target(self):
        return self.legs[self.leg][0]


def scripted(bus, args):
    car = Car(fuel=11.5 if args.faults else 64.0)
    body = Body()
    route = Route(ROUTES[args.route])
    warnings = {}
    t = 0.0
    started = None
    next_print = 0.0

    def clock():
        return t if args.no_bus else time.monotonic() - started

    started = time.monotonic()
    while args.duration <= 0 or t < args.duration:
        # Start-up sequence: door, belt, engine, brake, selector
        if t < 1.0:
            body.door = True
        elif t < 1.6:
            body.door = False
        if 2.0 <= t and not car.engine_on:
            car.engine_on = True
        if t >= 3.0:
            body.seatbelt = True
        if t >= 3.5 and body.parking_brake:
            body.parking_brake = False
        if t >= 4.0 and car.lever == "P":
            car.lever = "D"

        if car.lever == "D":
            car.throttle, car.brake = route.pedals(car, DT)
        else:
            car.throttle, car.brake = 0.0, 0.3

        # Indicate a few seconds before every change of target speed
        leg_target = route.target
        body.turn = None
        if route.hold is not None and route.hold < 2.5 and leg_target >= 70:
            body.turn = "left"
        body.high_beam = car.speed * 3.6 > 110

        if args.faults:
            if t > 15 and not car.overheat:
                car.overheat = True
            if car.coolant > 112:
                bus.set_dtc("P0217", "active")
                warnings["mil"] = True
            if t > 8:
                bus.set_dtc("P0420", "stored")
            if t > 25:
                bus.set_dtc("C0035", "active")
                warnings["abs"] = True

        car.step(DT)
        publish(bus, car, body, t, warnings)
        bus.tick(t)
        t += DT

        if not args.no_bus:
            if t >= next_print:
                print(f"\r{t:6.1f}s  {car.speed * 3.6:5.1f} km/h  {car.rpm:5.0f} rpm  "
                      f"{car.lever}{car.gear}  coolant {car.coolant:5.1f}  fuel {car.fuel:4.1f}%",
                      end="", flush=True)
                next_print = t + 0.2
            delay = t - clock()
            if delay > 0:
                time.sleep(delay)
    if not args.no_bus:
        print()


def manual(bus, args):
    import curses

    def loop(screen):
        curses.curs_set(0)
        screen.nodelay(True)
        car = Car()
        body = Body()
        car.engine_on = True
        body.seatbelt = True
        pedal = 0.0  # -1 full brake .. +1 full throttle
        warnings = {}
        start = time.monotonic()
        t = 0.0
        next_draw = 0.0
        message = ""

        while True:
            key = screen.getch()
            while key != -1:
                if key in (ord("q"), 27):
                    return
                if key == curses.KEY_UP:
                    pedal = min(1.0, round(pedal + 0.1, 2))
                elif key == curses.KEY_DOWN:
                    pedal = max(-1.0, round(pedal - 0.1, 2))
                elif key == ord(" "):
                    pedal = 0.0
                elif key == ord("b"):
                    pedal = -1.0
                elif key == curses.KEY_LEFT:
                    body.turn = None if body.turn == "left" else "left"
                elif key == curses.KEY_RIGHT:
                    body.turn = None if body.turn == "right" else "right"
                elif key == ord("w"):
                    body.hazard = not body.hazard
                elif key == ord("h"):
                    body.high_beam = not body.high_beam
                elif key == ord("l"):
                    body.low_beam = not body.low_beam
                elif key == ord("p"):
                    body.parking_brake = not body.parking_brake
                elif key == ord("s"):
                    body.seatbelt = not body.seatbelt
                elif key == ord("d"):
                    body.door = not body.door
                elif key == ord("e"):
                    body.esc_off = not body.esc_off
                elif key == ord("o"):
                    car.overheat = not car.overheat
                elif key == ord("g"):
                    car.fuel = 8.0 if car.fuel > 12 else 64.0
                elif key == ord("k"):
                    car.engine_on = not car.engine_on
                elif key in map(ord, "PRNDS"):
                    car.lever = chr(key)
                elif key == ord("f"):
                    code = random.choice(FAULTS)
                    bus.set_dtc(code, random.choice(["active", "pending", "stored"]))
                    warnings["mil"] = True
                    message = f"stored {code}"
                elif key == ord("c"):
                    bus.clear_dtcs()
                    warnings.clear()
                    message = "fault memory cleared"
                key = screen.getch()

            car.throttle, car.brake = max(0.0, pedal), max(0.0, -pedal)
            car.step(DT)
            publish(bus, car, body, t, warnings)
            bus.tick(t)
            t += DT

            if t >= next_draw:
                next_draw = t + 0.1
                draw(screen, car, body, pedal, bus, message)
            delay = t - (time.monotonic() - start)
            if delay > 0:
                time.sleep(delay)

    curses.wrapper(loop)


def draw(screen, car, body, pedal, bus, message):
    screen.erase()
    bar = int(abs(pedal) * 20)
    pedal_text = ("THROTTLE " if pedal >= 0 else "BRAKE    ") + "#" * bar + "." * (20 - bar)
    lines = [
        f"Manual drive on {bus.channel}",
        "",
        f"  speed  {abs(car.speed) * 3.6:6.1f} km/h      rpm   {car.rpm:5.0f}",
        f"  lever  {car.lever}   gear {car.gear}           coolant {car.coolant:5.1f} C   fuel {car.fuel:4.1f} %",
        f"  {pedal_text}",
        "",
        f"  turn {body.turn or '-':5}  hazard {'on ' if body.hazard else 'off'}  "
        f"high beam {'on ' if body.high_beam else 'off'}  park brake {'on ' if body.parking_brake else 'off'}",
        f"  DTCs: {', '.join(f'{c} ({s})' for c, s in bus.dtcs) or 'none'}",
        "",
        "  up/down  throttle / brake     space  coast     b  full brake",
        "  P R N D S  selector           left/right  indicators   w  hazards",
        "  h  high beam   l  low beam    p  parking brake   s  seat belt   d  door",
        "  e  ESC off     o  overheat    g  low fuel   k  engine on/off",
        "  f  random fault   c  clear faults   q  quit",
        "",
        f"  {message}",
    ]
    height, width = screen.getmaxyx()
    for row, text in enumerate(lines[: height - 1]):
        screen.addnstr(row, 0, text, width - 1)
    screen.refresh()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-c", "--channel", default="vcan0", help="CAN interface (default: vcan0)")
    parser.add_argument("--route", choices=sorted(ROUTES), default="mixed", help="scripted route")
    parser.add_argument("--faults", action="store_true", help="overheat, low fuel and a few DTCs")
    parser.add_argument("--manual", action="store_true", help="drive with the keyboard")
    parser.add_argument("--duration", type=float, default=0, help="stop after N seconds (0 = forever)")
    parser.add_argument("--log", metavar="FILE", help="also write a candump log for canplayer")
    parser.add_argument("--no-bus", action="store_true", help="only write the log, as fast as possible")
    args = parser.parse_args()

    if args.no_bus and not args.log:
        parser.error("--no-bus needs --log")
    if args.no_bus and args.duration <= 0:
        parser.error("--no-bus needs --duration")
    if args.manual and args.no_bus:
        parser.error("--manual needs a bus")

    bus = ClusterBus(args.channel, log_path=args.log, send=not args.no_bus)
    try:
        if args.manual:
            manual(bus, args)
        else:
            scripted(bus, args)
    except KeyboardInterrupt:
        print()
    finally:
        bus.close()


if __name__ == "__main__":
    main()
