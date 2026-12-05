"""Session log file: everything the window logs, plus a line per DAQ reading.

One plain-text file per session, named session-YYYYMMDD-HHMMSS[-sim].log, one
line per entry, flushed at once so it survives a crash:

    2026-12-05 15:29:19.042  LOG   Servo 1 -> 1500 µs
    2026-12-05 15:29:19.301  SENS  seq 812 P0 5.71 mA P1 11.99 mA ... logging 1
    2026-12-05 15:29:19.302  LOAD  seq 812 load raw 337119 100461 uV force 160.530 N ...

The readings also go to a CSV (sensors.SensorCsv) next to it.

No Qt.
"""
from __future__ import annotations

import os
from datetime import datetime
from typing import Callable, TextIO


class SessionLog:
    def __init__(self, folder: str, sim: bool = False,
                 now: Callable[[], datetime] = datetime.now) -> None:
        self.folder = folder
        self.sim = sim
        self.now = now
        self.path = ""
        self.lines = 0
        self._file: TextIO | None = None

    @property
    def is_open(self) -> bool:
        return self._file is not None

    def open(self) -> str:
        """Create the folder and a new file; returns its path. Raises OSError."""
        os.makedirs(self.folder, exist_ok=True)
        stamp = self.now().strftime("%Y%m%d-%H%M%S")
        suffix = "-sim" if self.sim else ""
        path = os.path.join(self.folder, f"session-{stamp}{suffix}.log")
        n = 2
        while os.path.exists(path):
            path = os.path.join(self.folder, f"session-{stamp}{suffix}-{n}.log")
            n += 1
        self._file = open(path, "x", encoding="utf-8", newline="\n")
        self.path = path
        return path

    def write(self, channel: str, text: str) -> None:
        """One entry. Raises OSError (e.g. disk full, drive removed)."""
        if self._file is None:
            return
        stamp = self.now().strftime("%Y-%m-%d %H:%M:%S.%f")[:-3]
        for line in str(text).splitlines() or [""]:
            self._file.write(f"{stamp}  {channel:<5} {line}\n")
            self.lines += 1
        self._file.flush()

    def close(self) -> None:
        if self._file is not None:
            try:
                self._file.close()
            except OSError:
                pass
            self._file = None
