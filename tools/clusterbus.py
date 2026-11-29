"""Shared bus side for the simulator and the game bridges.

ClusterBus keeps the latest value of every signal in the DBC and sends each
message at the cycle time given by its GenMsgCycleTime attribute, the way
the real ECUs would. Callers only update values; timing is handled here.
"""

import pathlib
import sys

import cantools

DBC_PATH = pathlib.Path(__file__).resolve().parent.parent / "dbc" / "cluster.dbc"
DTC_MESSAGE = "DIAG_DTC"

DTC_STATUS = {"pending": 1, "active": 2, "stored": 3}


def dtc_code(text):
    """'P0217' -> 0x0217, 'C0035' -> 0x4035 (SAE J2012 two-byte form)."""
    systems = "PCBU"
    text = text.strip().upper()
    if len(text) != 5 or text[0] not in systems:
        raise ValueError(f"not a DTC: {text!r}")
    return (systems.index(text[0]) << 14) | (int(text[1]) << 12) | int(text[2:], 16)


class ClusterBus:
    def __init__(self, channel="vcan0", log_path=None, send=True, dbc_path=DBC_PATH):
        self.db = cantools.database.load_file(str(dbc_path))
        self.channel = channel
        self.values = {}
        self.dtcs = []  # list of (code text, status text)

        for msg in self.db.messages:
            for sig in msg.signals:
                low = sig.minimum if sig.minimum is not None else 0
                self.values[sig.name] = max(0, low)

        self._periodic = [m for m in self.db.messages if m.cycle_time]
        self._due = {m.frame_id: 0.0 for m in self._periodic}
        self._counters = {}
        self._dtc_index = 0

        self._bus = None
        if send:
            import can

            try:
                self._bus = can.Bus(interface="socketcan", channel=channel)
            except OSError as exc:
                sys.exit(
                    f"cannot open {channel}: {exc}\n"
                    f"create it first: sudo tools/setup_vcan.sh {channel}"
                )
        self._log = open(log_path, "w") if log_path else None

    def set(self, **signals):
        for name, value in signals.items():
            if name not in self.values:
                raise KeyError(f"{name} is not in {DBC_PATH.name}")
            self.values[name] = value

    def set_dtc(self, code, status="active"):
        for i, (c, _) in enumerate(self.dtcs):
            if c == code:
                self.dtcs[i] = (code, status)
                return
        self.dtcs.append((code, status))

    def clear_dtcs(self):
        self.dtcs.clear()

    def tick(self, now):
        """Send every message that is due at time `now` (seconds)."""
        for msg in self._periodic:
            due = self._due[msg.frame_id]
            if now < due:
                continue
            period = msg.cycle_time / 1000.0
            # After a stall do not burst out the missed frames, just resync.
            self._due[msg.frame_id] = due + period if now - due < period else now + period
            if msg.name == DTC_MESSAGE:
                self._send(msg, self._next_dtc(), now)
            else:
                self._send(msg, self._payload(msg), now)

    def close(self):
        if self._bus is not None:
            self._bus.shutdown()
        if self._log is not None:
            self._log.close()

    def _payload(self, msg):
        data = {}
        for sig in msg.signals:
            if sig.name.endswith("Counter"):
                count = self._counters.get(sig.name, 0)
                self._counters[sig.name] = (count + 1) % 16
                data[sig.name] = count
                continue
            value = self.values[sig.name]
            if sig.minimum is not None:
                value = max(sig.minimum, value)
            if sig.maximum is not None:
                value = min(sig.maximum, value)
            data[sig.name] = value
        return data

    def _next_dtc(self):
        # One code per frame, round robin. An empty list goes out as count 0
        # so the cluster knows the fault memory was cleared.
        if not self.dtcs:
            return {"DtcCount": 0, "DtcIndex": 0, "DtcCode": 0, "DtcStatus": 0}
        count = min(len(self.dtcs), 15)
        self._dtc_index %= count
        code, status = self.dtcs[self._dtc_index]
        frame = {
            "DtcCount": count,
            "DtcIndex": self._dtc_index,
            "DtcCode": dtc_code(code),
            "DtcStatus": DTC_STATUS[status],
        }
        self._dtc_index += 1
        return frame

    def _send(self, msg, values, now):
        data = msg.encode(values)
        if self._bus is not None:
            import can

            frame = can.Message(arbitration_id=msg.frame_id, data=data,
                                is_extended_id=msg.is_extended_frame)
            try:
                self._bus.send(frame)
            except can.CanError as exc:
                print(f"send failed: {exc}", file=sys.stderr)
        if self._log is not None:
            ident = f"{msg.frame_id:08X}" if msg.is_extended_frame else f"{msg.frame_id:03X}"
            self._log.write(f"({now:.6f}) {self.channel} {ident}#{data.hex().upper()}\n")
