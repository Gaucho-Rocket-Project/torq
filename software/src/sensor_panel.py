"""Sensor panel: live table, charts and the channels & ranges dialog (gse-simple style).

Logic and units live in sensors.py; this file only draws.
"""
from __future__ import annotations

import json
import math
import time

from PySide6.QtCore import QLocale, QPointF, QRectF, Qt
from PySide6.QtGui import QColor, QDoubleValidator, QFont, QPainter, QPen, QPolygonF
from PySide6.QtWidgets import (
    QComboBox,
    QDialog,
    QGridLayout,
    QGroupBox,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPushButton,
    QSizePolicy,
    QVBoxLayout,
    QWidget,
)

import sensors as SN

TRACE = ["#4da3ff", "#ff7b54", "#5fd38d", "#d9a6ff"]
LEVEL = {"ok": "#2ecc71", "warn": "#f1c40f", "bad": "#e74c3c", "none": "#8a9299", "pending": "#f1c40f"}
GRID = "#1e2830"
DIM = "#8a9299"
NOW_CSS = "font: bold 14px monospace;"    # the app stylesheet would override setFont()
SETTINGS_KEY = "sensors/settings"


def load_settings(store) -> SN.SensorSettings:
    try:
        return SN.SensorSettings.from_dict(json.loads(store.value(SETTINGS_KEY, "") or "null"))
    except (TypeError, ValueError, AttributeError):
        return SN.SensorSettings()


def save_settings(store, settings: SN.SensorSettings) -> None:
    store.setValue(SETTINGS_KEY, json.dumps(settings.to_dict()))


# ---------------------------------------------------------------------- chart
class ChartWidget(QWidget):
    """Pressure, temperature and load cell over the last HISTORY_S seconds."""

    def __init__(self, state: SN.SensorState, parent=None):
        super().__init__(parent)
        self.state = state
        self.setMinimumSize(360, 330)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)

    def series(self, now: float):
        """(pressure series, unit), (temperature series, unit), (load series, unit)."""
        st = self.state
        ranged = [ch.has_range for ch in st.settings.pressure]
        if any(ranged):
            pres = [(s.received_at, [st.psi(i, ua) for i, ua in enumerate(s.pressure_ua)])
                    for s in st.history]
            p_unit = "psi" if all(ranged) else "psi (channels with a range)"
        else:
            pres = [(s.received_at, [None if ua is None else ua / 1000 for ua in s.pressure_ua])
                    for s in st.history]
            p_unit = "mA (no ranges set)"
        temps = [(s.received_at, [st.temp(c) for c in s.temp_c]) for s in st.history]
        latest = st.latest_load
        if latest is not None and latest.force_n is not None:
            load = [(s.received_at, [s.force_n]) for s in st.load_history]
            l_unit = "N"
        else:
            load = [(s.received_at, [None if s.input_uv is None else s.input_uv / 1000])
                    for s in st.load_history]
            l_unit = "mV (input)"
        return (pres, p_unit), (temps, f"°{st.settings.temp_unit}"), (load, l_unit)

    def paintEvent(self, _event) -> None:
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing)
        p.fillRect(self.rect(), QColor("#050708"))
        now = self.state.clock()
        w, h = self.width(), self.height()
        (pres, pu), (temps, tu), (load, lu) = self.series(now)
        a, b = int(h * 0.38), int(h * 0.72)
        self._plot(p, QRectF(0, 0, w, a), pres, now, pu, floor0=True, min_span=1)
        self._plot(p, QRectF(0, a, w, b - a), temps, now, tu, floor0=False, min_span=5)
        self._plot(p, QRectF(0, b, w, h - b), load, now, lu, floor0=False, min_span=1)
        p.end()

    @staticmethod
    def _nice_step(span, n=4):
        raw = span / n
        mag = 10 ** math.floor(math.log10(raw))
        for m in (1, 2, 2.5, 5, 10):
            if raw <= m * mag:
                return m * mag
        return 10 * mag

    def _plot(self, p, area, series, now, unit, floor0, min_span):
        left, right, top, bottom = 56, 10, 8, 18
        x0, x1 = area.left() + left, area.right() - right
        y0, y1 = area.top() + top, area.bottom() - bottom
        t_from = now - SN.HISTORY_S
        pts = [(t, v) for t, v in series if t >= t_from]
        p.setPen(QPen(QColor(GRID)))
        p.setBrush(Qt.NoBrush)
        p.drawRect(QRectF(x0, y0, x1 - x0, y1 - y0))
        p.setFont(QFont("Monospace", 7))
        vals = [x for _, v in pts for x in v if x is not None]
        if not vals:
            p.setPen(QColor(DIM))
            p.drawText(QRectF(x0, y0, x1 - x0, y1 - y0), Qt.AlignCenter, f"no data ({unit})")
            return
        lo, hi = min(vals), max(vals)
        if floor0:
            lo = 0.0 if lo > -0.05 * max(hi, min_span) else lo
        if hi - lo < min_span:
            mid = (hi + lo) / 2
            lo, hi = (lo, lo + min_span) if floor0 else (mid - min_span / 2, mid + min_span / 2)
        step = self._nice_step(hi - lo)
        lo = step * math.floor(lo / step)
        hi = step * (math.floor(hi / step) + 1)

        def ys(v):
            return y1 - (v - lo) / (hi - lo) * (y1 - y0)

        def xs(t):
            return x0 + (t - t_from) / SN.HISTORY_S * (x1 - x0)

        v = lo
        while v <= hi + 1e-9:
            y = ys(v)
            p.setPen(QPen(QColor(GRID)))
            p.drawLine(QPointF(x0, y), QPointF(x1, y))
            p.setPen(QColor(DIM))
            p.drawText(QRectF(area.left(), y - 7, left - 4, 14), Qt.AlignRight | Qt.AlignVCenter, f"{v:g}")
            v += step
        for s_ago, align in ((SN.HISTORY_S, Qt.AlignLeft), (SN.HISTORY_S / 2, Qt.AlignHCenter), (0, Qt.AlignRight)):
            x = xs(now - s_ago)
            rect = QRectF(x - (0 if align == Qt.AlignLeft else 60 if align == Qt.AlignRight else 30),
                          y1 + 2, 60, 14)
            p.drawText(rect, align | Qt.AlignTop, "now" if s_ago == 0 else f"-{s_ago:g} s")
        p.drawText(QRectF(x0 + 4, y0 + 2, 300, 14), Qt.AlignLeft | Qt.AlignTop, unit)
        n_ch = len(pts[0][1])
        for i in range(n_ch):
            color = QColor(TRACE[i % 4])
            pen = QPen(color)
            pen.setWidthF(1.6)
            p.setPen(pen)
            p.setBrush(color)
            seg: list = []
            for t, vals_t in pts:
                val = vals_t[i]
                if val is None:                       # gap: no valid reading
                    if len(seg) > 1:
                        p.drawPolyline(QPolygonF(seg))
                    seg = []
                    continue
                point = QPointF(xs(t), ys(val))
                seg.append(point)
                p.drawEllipse(point, 2, 2)            # 1 Hz data: mark each sample
            if len(seg) > 1:
                p.drawPolyline(QPolygonF(seg))
        p.setBrush(Qt.NoBrush)


# --------------------------------------------------------------------- dialog
class SensorSettingsDialog(QDialog):
    """Channel names, pressure ranges (psi at 4 mA / 20 mA), temperature unit."""

    def __init__(self, current: SN.SensorSettings, parent=None):
        super().__init__(parent)
        self.setWindowTitle("DAQ channels & ranges")
        self.result_settings: SN.SensorSettings | None = None
        lay = QVBoxLayout(self)
        intro = QLabel("Pressure transducers (4-20 mA): enter the psi at 4 mA and at 20 mA of the "
                       "transducer actually fitted. Leave both empty until the range is known - "
                       "the channel then shows mA only.")
        intro.setWordWrap(True)
        lay.addWidget(intro)
        grid = QGridLayout()
        for col, text in enumerate(["", "name", "psi at 4 mA", "psi at 20 mA"]):
            grid.addWidget(QLabel(text), 0, col)
        validator = QDoubleValidator(-100000.0, 100000.0, 3, self)
        validator.setLocale(QLocale.c())
        validator.setNotation(QDoubleValidator.StandardNotation)
        self.p_rows = []
        for i, ch in enumerate(current.pressure):
            tag = QLabel(f"P{i}")
            tag.setStyleSheet(f"color: {TRACE[i]}; font-weight: bold;")
            name = QLineEdit(ch.name)
            name.setPlaceholderText("optional")
            lo, hi = QLineEdit(), QLineEdit()
            for box, val in ((lo, ch.min_psi), (hi, ch.max_psi)):
                box.setValidator(validator)
                box.setPlaceholderText("not set")
                box.setText("" if val is None else f"{val:g}")
            for col, wdg in enumerate((tag, name, lo, hi)):
                grid.addWidget(wdg, 1 + i, col)
            self.p_rows.append((name, lo, hi))
        r = 1 + SN.N_P
        grid.addWidget(QLabel("Thermocouples"), r, 0, 1, 4)
        self.t_rows = []
        for j, n in enumerate(current.tc_names):
            tag = QLabel(f"TC{j + 1}")
            tag.setStyleSheet(f"color: {TRACE[j]}; font-weight: bold;")
            name = QLineEdit(n)
            name.setPlaceholderText("optional")
            grid.addWidget(tag, r + 1 + j, 0)
            grid.addWidget(name, r + 1 + j, 1)
            self.t_rows.append(name)
        r += 1 + SN.N_T
        grid.addWidget(QLabel("Load cell"), r, 0)
        self.load_name = QLineEdit(current.load_name)
        self.load_name.setPlaceholderText("optional")
        grid.addWidget(self.load_name, r, 1)
        lay.addLayout(grid)
        unit_row = QHBoxLayout()
        unit_row.addWidget(QLabel("Show temperatures in"))
        self.unit = QComboBox()
        self.unit.addItems(["C", "F"])
        self.unit.setCurrentText(current.temp_unit)
        unit_row.addWidget(self.unit)
        unit_row.addStretch()
        lay.addLayout(unit_row)
        note = QLabel("Raw loop current (µA) is always logged, so a range change only changes "
                      "the psi shown and the psi columns from now on. Load-cell force is "
                      "calibrated on the DAQ (loadcell.ini on its SD card), not here.")
        note.setWordWrap(True)
        note.setStyleSheet(f"color: {DIM};")
        lay.addWidget(note)
        self.error = QLabel("")
        self.error.setStyleSheet(f"color: {LEVEL['bad']};")
        self.error.setWordWrap(True)
        lay.addWidget(self.error)
        buttons = QHBoxLayout()
        buttons.addStretch()
        clear = QPushButton("Clear all")
        clear.setToolTip("Empty every name and range")
        clear.clicked.connect(self.set_defaults)
        cancel = QPushButton("Cancel")
        cancel.clicked.connect(self.reject)
        self.save_button = QPushButton("Save")
        self.save_button.setObjectName("go")
        self.save_button.clicked.connect(self.save)
        for b in (clear, cancel, self.save_button):
            buttons.addWidget(b)
        lay.addLayout(buttons)

    def set_defaults(self) -> None:
        for name, lo, hi in self.p_rows:
            for box in (name, lo, hi):
                box.clear()
        for name in self.t_rows:
            name.clear()
        self.load_name.clear()
        self.unit.setCurrentText("C")

    @staticmethod
    def _number(text: str):
        text = text.strip()
        return None if not text else float(text)

    def collect(self) -> SN.SensorSettings:
        """Raises ValueError for a value that isn't a number."""
        pressure = []
        for i, (name, lo, hi) in enumerate(self.p_rows):
            try:
                pressure.append(SN.PressureChannel(name.text().strip(), self._number(lo.text()),
                                                   self._number(hi.text())))
            except ValueError:
                raise ValueError(f"P{i}: range must be numbers") from None
        return SN.SensorSettings(pressure=pressure, tc_names=[n.text().strip() for n in self.t_rows],
                                 load_name=self.load_name.text().strip(),
                                 temp_unit=self.unit.currentText())

    def save(self) -> bool:
        try:
            s = self.collect()
        except ValueError as exc:
            self.error.setText(str(exc))
            return False
        errs = s.validate()
        if errs:
            self.error.setText("\n".join(errs))
            return False
        self.result_settings = s
        self.accept()
        return True


# ---------------------------------------------------------------------- panel
class SensorPanel(QGroupBox):
    ROW_KEYS = ("name", "now", "detail", "status")

    def __init__(self, state: SN.SensorState, store, log=None, parent=None):
        super().__init__("DAQ SENSORS  /  DAQ_SENSORS + DAQ_LOAD_CELL  (1 Hz, via the GSE board)", parent)
        self.state = state
        self.store = store
        self.log = log or (lambda msg: None)
        self.csv_name = ""
        self._styles: dict[int, str] = {}
        self._chart_count = -1
        self._chart_at = 0.0
        lay = QVBoxLayout(self)

        head = QHBoxLayout()
        self.link_label = QLabel("")
        self.link_label.setWordWrap(True)
        head.addWidget(self.link_label, 1)
        self.ranges_button = QPushButton("Channels && ranges...")
        self.ranges_button.clicked.connect(self.edit_settings)
        head.addWidget(self.ranges_button)
        clear = QPushButton("Clear chart")
        clear.clicked.connect(self.clear)
        head.addWidget(clear)
        lay.addLayout(head)

        table = QGridLayout()
        table.setHorizontalSpacing(12)
        for col, text in enumerate(["", "channel", "now", "detail", "status"]):
            hdr = QLabel(text)
            hdr.setStyleSheet(f"color: {DIM}; font-weight: bold;")
            table.addWidget(hdr, 0, col)
        self.rows: dict[str, dict] = {}
        keys = ([f"P{i}" for i in range(SN.N_P)] + [f"TC{i + 1}" for i in range(SN.N_T)]
                + ["ACC", "LOAD"])
        for r, key in enumerate(keys, start=1):
            index = int(key[1:]) if key.startswith("P") else int(key[2:]) - 1 if key.startswith("TC") else 0
            sw = QLabel("  ")
            sw.setStyleSheet(f"background: {TRACE[index % 4]};" if key != "ACC" else "")
            sw.setFixedSize(12, 12)
            table.addWidget(sw, r, 0, Qt.AlignVCenter)
            cells = {}
            for col, name in enumerate(self.ROW_KEYS, start=1):
                lab = QLabel("-")
                if name == "now":
                    lab.setMinimumWidth(110)
                table.addWidget(lab, r, col)
                cells[name] = lab
            self.rows[key] = cells
        table.setColumnStretch(4, 1)
        lay.addLayout(table)
        self.chart = ChartWidget(state)
        lay.addWidget(self.chart, 1)
        self.refresh()

    # ------------------------------------------------------------ actions
    def edit_settings(self) -> None:
        dlg = SensorSettingsDialog(self.state.settings, self)
        if dlg.exec() == QDialog.Accepted and dlg.result_settings is not None:
            self.apply_settings(dlg.result_settings)

    def apply_settings(self, new: SN.SensorSettings) -> list[str]:
        errs = new.validate()
        if errs:
            return errs
        old = self.state.settings

        def rng(ch):
            return f"{ch.min_psi:g}-{ch.max_psi:g} psi" if ch.has_range else "no range"

        for i, (a, b) in enumerate(zip(old.pressure, new.pressure)):
            if (a.name, a.min_psi, a.max_psi) != (b.name, b.min_psi, b.max_psi):
                self.log(f"DAQ P{i}: '{b.name}' {rng(b)} (was '{a.name}' {rng(a)})")
        for i, (a, b) in enumerate(zip(old.tc_names, new.tc_names)):
            if a != b:
                self.log(f"DAQ TC{i + 1}: '{b}' (was '{a}')")
        if old.load_name != new.load_name:
            self.log(f"DAQ load cell: '{new.load_name}' (was '{old.load_name}')")
        if old.temp_unit != new.temp_unit:
            self.log(f"Temperatures in °{new.temp_unit}")
        self.state.settings = new
        save_settings(self.store, new)
        self.refresh()
        return []

    def clear(self) -> None:
        self.state.history.clear()
        self.state.load_history.clear()
        self.chart.update()

    # ------------------------------------------------------------ display
    def _css(self, label, css: str) -> None:
        if self._styles.get(id(label)) != css:
            self._styles[id(label)] = css
            label.setStyleSheet(css)

    def _temp(self, c) -> str:
        t = self.state.temp(c)
        return "-" if t is None else f"{t:.1f} °{self.state.settings.temp_unit}"

    def _set(self, key: str, name: str, now: str, detail: str, status: tuple[str, str]) -> None:
        row = self.rows[key]
        text, level = status
        row["name"].setText(name)
        row["now"].setText(now)
        row["detail"].setText(detail)
        row["status"].setText(text)
        self._css(row["now"], NOW_CSS + (f"color: {LEVEL[level]};" if level in ("warn", "bad") else ""))
        self._css(row["status"], f"color: {LEVEL[level]};")

    def refresh(self) -> None:
        st = self.state
        now = st.clock()
        snap, load = st.fresh(now), st.fresh_load(now)
        self._link_text(now)
        settings = st.settings
        for i in range(SN.N_P):
            ch = settings.pressure[i]
            ua = snap.pressure_ua[i] if snap else None
            psi = st.psi(i, ua)
            if psi is not None:
                value = f"{psi:.1f} psi"
            elif ua is not None:
                value = f"{ua / 1000:.2f} mA"
            else:
                value = "-"
            parts = [f"{ua / 1000:.2f} mA"] if psi is not None else []
            parts.append(f"{ch.min_psi:g}-{ch.max_psi:g} psi" if ch.has_range else "no range")
            self._set(f"P{i}", settings.p_label(i), value, " · ".join(parts), st.pressure_status(i, now))
        for j in range(SN.N_T):
            c = snap.temp_c[j] if snap else None
            cj = snap.cj_c[j] if snap else None
            self._set(f"TC{j + 1}", settings.tc_label(j), self._temp(c),
                      f"CJ {self._temp(cj)}" if cj is not None else "", st.tc_status(j, now))
        acc = snap.accel_mg if snap else None
        if acc is None:
            self._set("ACC", "Accelerometer", "-", "", st.accel_status(now))
        else:
            magnitude = math.sqrt(sum(v * v for v in acc)) / 1000
            self._set("ACC", "Accelerometer", f"{magnitude:.2f} g",
                      "XYZ " + " ".join(f"{v / 1000:.2f}" for v in acc), st.accel_status(now))
        if load is not None and load.force_n is not None:
            lv = f"{load.force_n:.2f} N"
        elif load is not None and load.input_uv is not None:
            lv = f"{load.input_uv / 1000:.3f} mV"
        else:
            lv = "-"
        detail = ""
        if load is not None and load.raw is not None:
            detail = f"{load.input_uv / 1000:.3f} mV" if load.force_n is not None else f"raw {load.raw}"
        self._set("LOAD", settings.load_label(), lv, detail, st.load_status(now))
        # Redraw the chart when data arrives, else every second to scroll the time axis.
        count = st.received + st.load_received
        t = time.monotonic()
        if count != self._chart_count or t - self._chart_at >= 1.0:
            self._chart_count, self._chart_at = count, t
            self.chart.update()

    def _link_text(self, now: float) -> None:
        st = self.state
        age = st.age(now)
        if age is None:
            text, level = ("No DAQ data yet. The GSE board forwards the DAQ's readings once a second "
                           "while the DAQ is wired to it (LPUART1) and running.", "none")
        elif age > SN.STALE_S:
            text, level = f"DAQ data STALE - last snapshot {age:.0f} s ago", "bad"
        else:
            s = st.latest
            text = (f"DAQ data {age:.1f} s ago · seq {s.sequence} · DAQ SD logging "
                    f"{'ON' if s.logging else 'off'}")
            if st.missed:
                text += f" · missed {st.missed}"
            if st.restarts:
                text += f" · DAQ restarted {st.restarts}x"
            level = "ok"
        if self.csv_name:
            text += f"  ·  CSV {self.csv_name}"
        self.link_label.setText(text)
        self._css(self.link_label, f"color: {LEVEL[level]};")
