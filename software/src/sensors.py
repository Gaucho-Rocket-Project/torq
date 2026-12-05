"""DAQ readings forwarded by the GSE board: DAQ_SENSORS and DAQ_LOAD_CELL, 1 Hz.

What the messages carry (protocols/gse.xml, doc/sensor-telemetry.md,
doc/load-cell.md):

  DAQ_SENSORS     4 thermocouples (m°C) + cold junctions, MAX31856 fault
                  registers, 4 pressure loop currents (µA) + ADC counts,
                  accelerometer XYZ (milli-g), validity masks, ``logging``.
  DAQ_LOAD_CELL   ADS1256 raw counts, input µV, force in mN (only valid once
                  calibrated in loadcell.ini on the DAQ's SD card), errno,
                  flags: bit 0 raw/input valid, 1 force valid, 2 saturated,
                  3 enabled.

Invalid values become None here and are shown as "-", never as 0. Both are
live snapshots (latest sample, not averages); the full-rate data is on the
DAQ's SD card.

Pressure in psi needs each transducer's range, which nobody has configured
yet (apps/daq/README.md: "No pressure range is assumed by the firmware"). As
in gse-simple, ranges are set in the app (psi at 4 mA and at 20 mA); until a
channel has one it shows mA only. The conversion is the DAQ README's:
psi = min + (µA - 4000) * (max - min) / 16000.

No Qt.
"""
from __future__ import annotations

import csv
import math
import os
import time
from collections import deque
from dataclasses import asdict, dataclass, field
from datetime import datetime
from typing import Callable

N_P = 4
N_T = 4
STALE_S = 3.0                 # Jacob's app clears the readings after 3 s without data
HISTORY_S = 120.0             # chart window
LOOP_MIN_UA = 4000
LOOP_MAX_UA = 20000
UNDER_UA = 3800               # below: open loop / no sensor
OVER_UA = 20500               # above: over range / sensor fault
NEAR_MAX = 0.90

TC_FAULT_BITS = [(0x80, "CJ range"), (0x40, "TC range"), (0x20, "CJ high"),
                 (0x10, "CJ low"), (0x08, "TC high"), (0x04, "TC low"),
                 (0x02, "over/under voltage"), (0x01, "open circuit")]

LOAD_RAW_VALID = 0x01
LOAD_FORCE_VALID = 0x02
LOAD_SATURATED = 0x04
LOAD_ENABLED = 0x08


def ua_to_psi(ua: float, lo: float, hi: float) -> float:
    return lo + (ua - LOOP_MIN_UA) * (hi - lo) / (LOOP_MAX_UA - LOOP_MIN_UA)


def c_to_f(c: float) -> float:
    return c * 9 / 5 + 32


def fault_text(code: int) -> str:
    names = [n for bit, n in TC_FAULT_BITS if code & bit]
    return ", ".join(names) if names else "none"


def _bit(mask: int, i: int) -> bool:
    return bool(mask >> i & 1)


# ------------------------------------------------------------------ snapshots
@dataclass
class SensorSnapshot:
    sequence: int
    time_boot_ms: int
    temp_c: list                      # None where not valid
    cj_c: list
    tc_enabled: list
    tc_fault: list                    # None where the register wasn't read
    pressure_ua: list
    pressure_raw: list
    accel_mg: list | None             # None if not valid
    accel_overrun: bool
    logging: bool
    received_at: float = 0.0

    @classmethod
    def from_message(cls, m, received_at: float) -> "SensorSnapshot":
        tc_ok = [_bit(m.tc_valid_mask, i) for i in range(N_T)]
        cj_ok = [_bit(m.cj_valid_mask, i) for i in range(N_T)]
        p_ok = [_bit(m.pressure_valid_mask, i) for i in range(N_P)]
        return cls(
            sequence=m.sequence,
            time_boot_ms=m.time_boot_ms,
            temp_c=[m.temperature_mc[i] / 1000 if tc_ok[i] else None for i in range(N_T)],
            cj_c=[m.cold_junction_mc[i] / 1000 if cj_ok[i] else None for i in range(N_T)],
            tc_enabled=[_bit(m.tc_enabled_mask, i) for i in range(N_T)],
            tc_fault=[m.tc_fault[i] if _bit(m.fault_valid_mask, i) else None for i in range(N_T)],
            pressure_ua=[m.pressure_ua[i] if p_ok[i] else None for i in range(N_P)],
            pressure_raw=[m.pressure_raw[i] if p_ok[i] else None for i in range(N_P)],
            accel_mg=list(m.acceleration_mg) if m.acceleration_flags & 1 else None,
            accel_overrun=bool(m.acceleration_flags & 2),
            logging=bool(m.logging),
            received_at=received_at,
        )


@dataclass
class LoadSnapshot:
    sequence: int
    time_boot_ms: int
    sample_time_ms: int
    raw: int | None
    input_uv: int | None
    force_n: float | None
    flags: int
    error: int
    received_at: float = 0.0

    @property
    def enabled(self) -> bool:
        return bool(self.flags & LOAD_ENABLED)

    @property
    def saturated(self) -> bool:
        return bool(self.flags & LOAD_SATURATED)

    @classmethod
    def from_message(cls, m, received_at: float) -> "LoadSnapshot":
        raw_ok = bool(m.flags & LOAD_RAW_VALID)
        return cls(
            sequence=m.sequence,
            time_boot_ms=m.time_boot_ms,
            sample_time_ms=m.sample_time_ms,
            raw=m.raw if raw_ok else None,
            input_uv=m.input_uv if raw_ok else None,
            force_n=m.force_mn / 1000 if m.flags & LOAD_FORCE_VALID else None,
            flags=m.flags,
            error=m.error,
            received_at=received_at,
        )


# ------------------------------------------------------------------- settings
@dataclass
class PressureChannel:
    name: str = ""
    min_psi: float | None = None      # psi at 4 mA; None = range not set
    max_psi: float | None = None      # psi at 20 mA

    @property
    def has_range(self) -> bool:
        return self.min_psi is not None and self.max_psi is not None


@dataclass
class SensorSettings:
    """Channel names, pressure ranges and display unit (editable in the app)."""
    pressure: list = field(default_factory=lambda: [PressureChannel() for _ in range(N_P)])
    tc_names: list = field(default_factory=lambda: [""] * N_T)
    load_name: str = ""
    temp_unit: str = "C"

    def validate(self) -> list[str]:
        errs = []
        if len(self.pressure) != N_P or len(self.tc_names) != N_T:
            errs.append("wrong number of channels")
        for i, ch in enumerate(self.pressure):
            if (ch.min_psi is None) != (ch.max_psi is None):
                errs.append(f"P{i}: fill in both psi values, or leave both empty")
            elif ch.has_range:
                if not (math.isfinite(ch.min_psi) and math.isfinite(ch.max_psi)):
                    errs.append(f"P{i}: range must be numbers")
                elif ch.max_psi <= ch.min_psi:
                    errs.append(f"P{i}: psi at 20 mA must be greater than psi at 4 mA")
        if self.temp_unit not in ("C", "F"):
            errs.append("temperature unit must be C or F")
        return errs

    def to_dict(self) -> dict:
        return {"pressure": [asdict(p) for p in self.pressure], "tc_names": list(self.tc_names),
                "load_name": self.load_name, "temp_unit": self.temp_unit}

    @classmethod
    def from_dict(cls, d) -> "SensorSettings":
        if not isinstance(d, dict):
            return cls()
        s = cls(
            pressure=[PressureChannel(str(p.get("name", "")),
                                      None if p.get("min_psi") is None else float(p["min_psi"]),
                                      None if p.get("max_psi") is None else float(p["max_psi"]))
                      for p in d.get("pressure", [])],
            tc_names=[str(n) for n in d.get("tc_names", [])],
            load_name=str(d.get("load_name", "")),
            temp_unit=str(d.get("temp_unit", "C")),
        )
        return s if not s.validate() else cls()

    def p_label(self, i: int) -> str:
        name = self.pressure[i].name.strip()
        return f"P{i} {name}" if name else f"P{i}"

    def tc_label(self, i: int) -> str:
        name = self.tc_names[i].strip()
        return f"TC{i + 1} {name}" if name else f"TC{i + 1}"

    def load_label(self) -> str:
        name = self.load_name.strip()
        return f"Load cell {name}" if name else "Load cell"


# ---------------------------------------------------------------------- state
class SensorState:
    """Latest readings, chart history and per-channel status."""

    def __init__(self, settings: SensorSettings | None = None,
                 clock: Callable[[], float] = time.monotonic) -> None:
        self.settings = settings or SensorSettings()
        self.clock = clock
        self.reset()

    def reset(self) -> None:
        self.latest: SensorSnapshot | None = None
        self.latest_load: LoadSnapshot | None = None
        self.history: deque = deque()                 # SensorSnapshot, oldest first
        self.load_history: deque = deque()
        self.received = 0
        self.load_received = 0
        self.missed = 0                               # sequence gaps
        self.restarts = 0                             # sequence went backwards: DAQ reboot
        self._last_seq: int | None = None

    # ----------------------------------------------------------------- input
    def _trim(self, hist: deque, now: float) -> None:
        while hist and hist[0].received_at < now - HISTORY_S:
            hist.popleft()

    def handle_sensors(self, msg) -> SensorSnapshot:
        now = self.clock()
        snap = SensorSnapshot.from_message(msg, now)
        if self._last_seq is not None:
            step = (snap.sequence - self._last_seq) & 0xFFFFFFFF
            if step == 0:
                pass                                  # a repeat
            elif step < 1000:
                self.missed += step - 1
            else:
                self.restarts += 1
        self._last_seq = snap.sequence
        self.latest = snap
        self.received += 1
        self.history.append(snap)
        self._trim(self.history, now)
        return snap

    def handle_load(self, msg) -> LoadSnapshot:
        now = self.clock()
        snap = LoadSnapshot.from_message(msg, now)
        self.latest_load = snap
        self.load_received += 1
        self.load_history.append(snap)
        self._trim(self.load_history, now)
        return snap

    # ----------------------------------------------------------- freshness
    def age(self, now: float | None = None) -> float | None:
        if self.latest is None:
            return None
        return (self.clock() if now is None else now) - self.latest.received_at

    def load_age(self, now: float | None = None) -> float | None:
        if self.latest_load is None:
            return None
        return (self.clock() if now is None else now) - self.latest_load.received_at

    def fresh(self, now: float | None = None) -> SensorSnapshot | None:
        """The latest snapshot if it is not stale."""
        age = self.age(now)
        return self.latest if age is not None and age <= STALE_S else None

    def fresh_load(self, now: float | None = None) -> LoadSnapshot | None:
        age = self.load_age(now)
        return self.latest_load if age is not None and age <= STALE_S else None

    # ----------------------------------------------------------- conversions
    def psi(self, i: int, ua) -> float | None:
        ch = self.settings.pressure[i]
        if ua is None or not ch.has_range:
            return None
        return ua_to_psi(ua, ch.min_psi, ch.max_psi)

    def temp(self, c) -> float | None:
        if c is None:
            return None
        return c_to_f(c) if self.settings.temp_unit == "F" else c

    # ---------------------------------------------------------------- status
    def _stale(self, age) -> tuple[str, str] | None:
        if age is None:
            return "no data", "none"
        if age > STALE_S:
            return f"STALE ({age:.0f} s)", "bad"
        return None

    def pressure_status(self, i: int, now: float | None = None) -> tuple[str, str]:
        stale = self._stale(self.age(now))
        if stale:
            return stale
        ua = self.latest.pressure_ua[i]
        if ua is None:
            return "NO READING", "bad"
        if ua < UNDER_UA:
            return "BELOW 4 mA (no sensor / open loop?)", "bad"
        if ua > OVER_UA:
            return "ABOVE 20 mA (over range / fault)", "bad"
        ch = self.settings.pressure[i]
        if not ch.has_range:
            return "ok (no psi range set)", "none"
        frac = (self.psi(i, ua) - ch.min_psi) / (ch.max_psi - ch.min_psi)
        if frac >= NEAR_MAX:
            return f"NEAR MAX ({100 * frac:.0f}% of range)", "warn"
        return "ok", "ok"

    def tc_status(self, i: int, now: float | None = None) -> tuple[str, str]:
        stale = self._stale(self.age(now))
        if stale:
            return stale
        snap = self.latest
        if not snap.tc_enabled[i]:
            return "disabled", "none"
        fault = snap.tc_fault[i]
        if fault:
            return f"FAULT 0x{fault:02X}: {fault_text(fault)}", "bad"
        if snap.temp_c[i] is None:
            return "NO READING", "bad"
        return "ok", "ok"

    def accel_status(self, now: float | None = None) -> tuple[str, str]:
        stale = self._stale(self.age(now))
        if stale:
            return stale
        if self.latest.accel_mg is None:
            return "no reading (disabled?)", "none"
        if self.latest.accel_overrun:
            return "ok (FIFO overrun)", "ok"
        return "ok", "ok"

    def load_status(self, now: float | None = None) -> tuple[str, str]:
        stale = self._stale(self.load_age(now))
        if stale:
            return stale
        s = self.latest_load
        if not s.enabled:
            return "disabled (loadcell.ini)", "none"
        if s.error:
            return f"ERROR {s.error} (DAQ errno)", "bad"
        if s.raw is None:
            return "NO READING", "bad"
        if s.saturated:
            return "SATURATED - ADC at its rail", "bad"
        if s.force_n is None:
            return "uncalibrated (shows mV)", "none"
        return "ok", "ok"

    def summary(self, snap: SensorSnapshot) -> str:
        """One line for the session log."""
        def num(v, fmt):
            return "-" if v is None else format(v, fmt)
        parts = [f"seq {snap.sequence}"]
        parts += [f"P{i} {num(None if ua is None else ua / 1000, '.2f')} mA"
                  for i, ua in enumerate(snap.pressure_ua)]
        parts += [f"TC{i + 1} {num(c, '.1f')} C" for i, c in enumerate(snap.temp_c)]
        parts.append("acc " + ("-" if snap.accel_mg is None
                               else ",".join(str(v) for v in snap.accel_mg)) + " mg")
        parts.append(f"logging {int(snap.logging)}")
        return " ".join(parts)

    @staticmethod
    def load_summary(s: LoadSnapshot) -> str:
        force = "-" if s.force_n is None else f"{s.force_n:.3f} N"
        uv = "-" if s.input_uv is None else f"{s.input_uv} uV"
        return (f"seq {s.sequence} load raw {'-' if s.raw is None else s.raw} {uv} "
                f"force {force} flags 0x{s.flags:02X} error {s.error}")


# ------------------------------------------------------------------------ CSV
CSV_COLUMNS = (
    ["pc_time", "message", "sequence", "daq_time_ms", "logging"]
    + [f"p{i}_ua" for i in range(N_P)] + [f"p{i}_raw" for i in range(N_P)]
    + [f"p{i}_psi" for i in range(N_P)] + [f"p{i}_range_psi" for i in range(N_P)]
    + [f"tc{i + 1}_c" for i in range(N_T)] + [f"tc{i + 1}_cj_c" for i in range(N_T)]
    + [f"tc{i + 1}_fault" for i in range(N_T)]
    + ["accel_x_mg", "accel_y_mg", "accel_z_mg", "accel_overrun"]
    + ["load_raw", "load_uv", "load_force_n", "load_flags", "load_error", "load_sample_time_ms"]
)


class SensorCsv:
    """One CSV per session: a row per DAQ_SENSORS and per DAQ_LOAD_CELL message.

    Raw values (µA, counts) are always written; psi only for channels with a
    range, together with the range in use at that moment. Blank = not valid.
    """

    def __init__(self, folder: str, sim: bool = False,
                 now: Callable[[], datetime] = datetime.now) -> None:
        self.folder = folder
        self.sim = sim
        self.now = now
        self.path = ""
        self.rows = 0
        self._file = None
        self._writer = None

    @property
    def is_open(self) -> bool:
        return self._file is not None

    def open(self) -> str:
        os.makedirs(self.folder, exist_ok=True)
        stamp = self.now().strftime("%Y%m%d-%H%M%S")
        suffix = "-sim" if self.sim else ""
        path = os.path.join(self.folder, f"sensors-{stamp}{suffix}.csv")
        n = 2
        while os.path.exists(path):
            path = os.path.join(self.folder, f"sensors-{stamp}{suffix}-{n}.csv")
            n += 1
        self._file = open(path, "x", encoding="utf-8", newline="")
        self._writer = csv.writer(self._file)
        self._writer.writerow(CSV_COLUMNS)
        self._file.flush()
        self.path = path
        return path

    def _row(self, values: dict) -> None:
        if self._writer is None:
            return
        stamp = self.now().strftime("%Y-%m-%d %H:%M:%S.%f")[:-3]
        row = {"pc_time": stamp, **values}
        self._writer.writerow(["" if row.get(c) is None else row.get(c) for c in CSV_COLUMNS])
        self._file.flush()
        self.rows += 1

    def write_sensors(self, s: SensorSnapshot, settings: SensorSettings) -> None:
        v = {"message": "DAQ_SENSORS", "sequence": s.sequence, "daq_time_ms": s.time_boot_ms,
             "logging": int(s.logging), "accel_overrun": int(s.accel_overrun)}
        for i in range(N_P):
            ch = settings.pressure[i]
            ua = s.pressure_ua[i]
            v[f"p{i}_ua"] = ua
            v[f"p{i}_raw"] = s.pressure_raw[i]
            if ch.has_range:
                v[f"p{i}_range_psi"] = f"{ch.min_psi:g}-{ch.max_psi:g}"
                if ua is not None:
                    v[f"p{i}_psi"] = f"{ua_to_psi(ua, ch.min_psi, ch.max_psi):.2f}"
        for i in range(N_T):
            v[f"tc{i + 1}_c"] = s.temp_c[i]
            v[f"tc{i + 1}_cj_c"] = s.cj_c[i]
            v[f"tc{i + 1}_fault"] = s.tc_fault[i]
        if s.accel_mg is not None:
            v["accel_x_mg"], v["accel_y_mg"], v["accel_z_mg"] = s.accel_mg
        self._row(v)

    def write_load(self, s: LoadSnapshot) -> None:
        self._row({"message": "DAQ_LOAD_CELL", "sequence": s.sequence, "daq_time_ms": s.time_boot_ms,
                   "load_raw": s.raw, "load_uv": s.input_uv, "load_force_n": s.force_n,
                   "load_flags": s.flags, "load_error": s.error,
                   "load_sample_time_ms": s.sample_time_ms})

    def close(self) -> None:
        if self._file is not None:
            try:
                self._file.close()
            except OSError:
                pass
            self._file = None
            self._writer = None
