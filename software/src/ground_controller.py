#!/usr/bin/env python3
"""Ground controller for the torq GSE board (MAVLink over UDP).

Covers what torq/main defines: board and ground heartbeats, and
MAV_CMD_DO_SET_SERVO with COMMAND_ACK, for four servos. torq/main itself has
MAX_SERVOS 1, so the board answers DENIED for servos 2-4 until that changes;
the window shows that per servo.

    python src/ground_controller.py                 # real board
    python src/ground_controller.py --sim           # simulated torq/main board
    python src/ground_controller.py --sim --sim-servos 4 --sim-loss 0.3
"""
from __future__ import annotations

import argparse
import os
import sys
import time

from PySide6.QtCore import QSettings, Qt, QTime, QTimer
from PySide6.QtGui import QFont
from PySide6.QtWidgets import (
    QApplication,
    QComboBox,
    QGridLayout,
    QGroupBox,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QPlainTextEdit,
    QPushButton,
    QSlider,
    QSpinBox,
    QSplitter,
    QVBoxLayout,
    QWidget,
)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from servo_commands import (                                   # noqa: E402
    PRESETS_US, SERVO_COUNT, SERVO_MAX_US, SERVO_MIN_US, ServoCommander, describe,
)
from sim_board import SimBoard                                 # noqa: E402
from torq_link import (                                        # noqa: E402
    BOARD_COMPONENT_ID, BOARD_SYSTEM_ID, DEFAULT_ENDPOINTS, GROUND_SYSTEM_ID, MODE_LABELS,
    Endpoints, LinkError, MavlinkUdpLink,
)

BOARD_TIMEOUT_S = 3.0          # same timeout torq/main uses for our heartbeat
HEARTBEAT_PERIOD_S = 1.0
POLL_MS = 20
REFRESH_MS = 100
DEFAULT_SERVO_US = 1500

LEVEL_COLOR = {"none": "#8a9299", "pending": "#f1c40f", "ok": "#2ecc71", "bad": "#e74c3c"}

STYLE = """
QWidget { background: #080b0e; color: #d8dce0; font-family: monospace; font-size: 12px; }
QGroupBox { border: 1px solid #41474d; margin-top: 15px; padding-top: 8px; color: #ff9b26; font-weight: bold; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 5px; }
QPushButton { padding: 6px 8px; border: 1px solid #626a71; background: #20262c; color: #e6e9eb; }
QPushButton:hover { border-color: #ff9b26; background: #303840; }
QPushButton:disabled { color: #62666a; background: #111417; border-color: #292d30; }
QPushButton#go { background: #153c2e; border-color: #378a60; }
QPushButton#danger { background: #59211f; border-color: #b74139; }
QComboBox, QSpinBox, QLineEdit { background: #151a1e; border: 1px solid #525b62; padding: 4px; color: #ffaf36; }
QComboBox:disabled, QSpinBox:disabled, QLineEdit:disabled { color: #62666a; }
QPlainTextEdit { background: #050708; border: 1px solid #41474d; color: #d4dadc; font: 12px monospace; }
QSlider::groove:horizontal { height: 6px; background: #20262c; border: 1px solid #41474d; }
QSlider::handle:horizontal { width: 14px; margin: -6px 0; background: #ff9b26; }
QSlider::handle:horizontal:disabled { background: #41474d; }
"""


def clock_text() -> str:
    return QTime.currentTime().toString("HH:mm:ss")


class ServoRow:
    """Widgets for one servo: name, slider, value, presets, Send, status."""

    def __init__(self, window: "MainWindow", number: int, grid: QGridLayout, row: int) -> None:
        self.window = window
        self.number = number
        self.edited = False            # value changed since the last Send

        self.name = QLineEdit()
        self.name.setPlaceholderText(f"Servo {number}")
        self.name.setMaximumWidth(160)
        self.name.editingFinished.connect(window.save_names)

        self.slider = QSlider(Qt.Horizontal)
        self.slider.setRange(SERVO_MIN_US, SERVO_MAX_US)
        self.slider.setSingleStep(10)
        self.slider.setPageStep(100)
        self.slider.setValue(DEFAULT_SERVO_US)
        self.slider.setMinimumWidth(160)
        self.slider.setToolTip("Sets the value only - press Send to send it")

        self.value = QSpinBox()
        self.value.setRange(SERVO_MIN_US, SERVO_MAX_US)
        self.value.setSingleStep(10)
        self.value.setSuffix(" µs")
        self.value.setValue(DEFAULT_SERVO_US)
        self.value.setKeyboardTracking(False)
        self.value.setToolTip("Sets the value only - press Send to send it")

        # Only the Send button sends; everything else just sets the value.
        self.slider.valueChanged.connect(self._slider_moved)
        self.value.valueChanged.connect(self._value_changed)

        self.presets = []
        presets = QHBoxLayout()
        presets.setSpacing(4)
        for us in PRESETS_US:
            button = QPushButton(str(us))
            button.setToolTip(f"Set {us} µs - press Send to send it")
            button.clicked.connect(lambda _checked=False, us=us: self.set_value(us))
            presets.addWidget(button)
            self.presets.append(button)

        self.send_button = QPushButton("Send")
        self.send_button.setObjectName("go")
        self.send_button.setToolTip("Send this servo's value to the board")
        self.send_button.clicked.connect(lambda: self.send(self.value.value()))

        self.status = QLabel("")
        self.status.setWordWrap(True)

        grid.addWidget(self.name, row, 0)
        grid.addWidget(self.slider, row, 1)
        grid.addWidget(self.value, row, 2)
        grid.addLayout(presets, row, 3)
        grid.addWidget(self.send_button, row, 4)
        grid.addWidget(self.status, row + 1, 0, 1, 5)

    @property
    def label(self) -> str:
        text = self.name.text().strip()
        return f"{text} (servo {self.number})" if text else f"Servo {self.number}"

    def _slider_moved(self, us: int) -> None:
        self.value.blockSignals(True)
        self.value.setValue(us)
        self.value.blockSignals(False)
        self.edited = True

    def _value_changed(self, us: int) -> None:
        self.slider.blockSignals(True)
        self.slider.setValue(us)
        self.slider.blockSignals(False)
        self.edited = True

    def set_value(self, us: int) -> None:
        """Put a value in the slider and box without sending it."""
        self._slider_moved(us)
        self._value_changed(us)

    def send(self, us: int) -> None:
        self.set_value(us)
        self.edited = False
        self.window.command_servo(self.number, us)

    def set_enabled(self, enabled: bool) -> None:
        for widget in (self.slider, self.value, self.send_button, *self.presets):
            widget.setEnabled(enabled)


class MainWindow(QWidget):
    def __init__(self, sim: bool = False, sim_servos: int = 1, sim_loss: float = 0.0,
                 store: QSettings | None = None,
                 sim_endpoints: Endpoints | None = None) -> None:
        super().__init__()
        self.sim = sim
        self.sim_servos = sim_servos
        self.sim_loss = sim_loss
        self.store = store if store is not None else QSettings("GSE", "TorqGroundController")
        self.sim_endpoints = sim_endpoints or DEFAULT_ENDPOINTS["sim"]

        self.link: MavlinkUdpLink | None = None
        self.sim_board: SimBoard | None = None
        self.commander: ServoCommander | None = None
        self.board_last_heartbeat: float | None = None
        self.board_lost_reported = False
        self.no_heartbeat_hint_shown = False
        self.connected_at = 0.0
        self.next_heartbeat = 0.0
        self.heartbeats_sent = 0
        self.last_send_error = ""

        self.build_ui()
        self.load_settings()
        self.update_view()

        self.poll_timer = QTimer(self)
        self.poll_timer.setInterval(POLL_MS)
        self.poll_timer.timeout.connect(self.on_poll)
        self.poll_timer.start()

        self.refresh_timer = QTimer(self)
        self.refresh_timer.setInterval(REFRESH_MS)
        self.refresh_timer.timeout.connect(self.update_view)
        self.refresh_timer.start()

    # ------------------------------------------------------------------- UI
    def build_ui(self) -> None:
        self.setWindowTitle("GSE Ground Controller - torq (MAVLink)"
                            + ("  [SIMULATION]" if self.sim else ""))
        self.setMinimumWidth(900)
        self.resize(1400, 720)
        self.setStyleSheet(STYLE)

        outer = QVBoxLayout(self)
        header = QLabel("GSE  /  GROUND CONTROL                      TORQ   •   MAVLINK / UDP")
        header.setStyleSheet("background: #da7819; color: #080b0e; font-weight: bold; padding: 7px;")
        outer.addWidget(header)

        # Connection row.
        conn = QHBoxLayout()
        conn.addWidget(QLabel("Mode"))
        self.mode_combo = QComboBox()
        modes = ["sim"] if self.sim else ["direct", "relay"]
        for mode in modes:
            self.mode_combo.addItem(MODE_LABELS[mode], mode)
        self.mode_combo.currentIndexChanged.connect(self.on_mode_changed)
        conn.addWidget(self.mode_combo)

        conn.addWidget(QLabel("Laptop"))
        self.local_ip = QLineEdit()
        self.local_ip.setMaximumWidth(120)
        conn.addWidget(self.local_ip)
        self.local_port = QSpinBox()
        self.local_port.setRange(1, 65535)
        conn.addWidget(self.local_port)

        conn.addWidget(QLabel("Board"))
        self.remote_ip = QLineEdit()
        self.remote_ip.setMaximumWidth(120)
        conn.addWidget(self.remote_ip)
        self.remote_port = QSpinBox()
        self.remote_port.setRange(1, 65535)
        conn.addWidget(self.remote_port)

        conn.addWidget(QLabel("Retry every"))
        self.retry_ms = QSpinBox()
        self.retry_ms.setRange(100, 5000)
        self.retry_ms.setSingleStep(100)
        self.retry_ms.setSuffix(" ms")
        self.retry_ms.setValue(500)
        self.retry_ms.valueChanged.connect(self.on_retry_changed)
        conn.addWidget(self.retry_ms)

        self.connect_button = QPushButton("Connect")
        self.connect_button.clicked.connect(self.toggle_connection)
        conn.addWidget(self.connect_button)

        self.status_label = QLabel("Disconnected")
        self.status_label.setMinimumWidth(200)
        conn.addWidget(self.status_label)
        conn.addStretch()
        outer.addLayout(conn)

        # Two columns: servos | link + log.
        body = QSplitter(Qt.Horizontal)
        body.setChildrenCollapsible(False)
        outer.addWidget(body, 1)

        servo_box = QGroupBox("SERVOS  /  MAV_CMD_DO_SET_SERVO  (commanded, not measured)")
        servo_layout = QVBoxLayout(servo_box)
        send_note = QLabel("The presets, slider and µs box only set the value. Nothing is "
                           "sent to the board until you press Send.")
        send_note.setWordWrap(True)
        send_note.setStyleSheet(f"color: {LEVEL_COLOR['pending']}; font-weight: bold;")
        servo_layout.addWidget(send_note)
        grid = QGridLayout()
        grid.setHorizontalSpacing(10)
        grid.setVerticalSpacing(4)
        self.rows = [ServoRow(self, n, grid, (n - 1) * 2) for n in range(1, SERVO_COUNT + 1)]
        servo_layout.addLayout(grid)
        note = QLabel(f"Range {SERVO_MIN_US}-{SERVO_MAX_US} µs. A sent value is resent until "
                      "the board acknowledges it; pressing Send again for that servo replaces it.")
        note.setWordWrap(True)
        note.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        servo_layout.addWidget(note)
        servo_layout.addStretch()
        body.addWidget(servo_box)

        link_box = QGroupBox("LINK")
        link_layout = QVBoxLayout(link_box)
        self.board_label = QLabel("")
        self.board_label.setWordWrap(True)
        self.ground_label = QLabel("")
        self.ground_label.setWordWrap(True)
        self.ground_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        self.stats_label = QLabel("")
        self.stats_label.setWordWrap(True)
        self.stats_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        link_layout.addWidget(self.board_label)
        link_layout.addWidget(self.ground_label)
        link_layout.addWidget(self.stats_label)
        link_layout.addWidget(QLabel("Link log"))
        self.log_view = QPlainTextEdit()
        self.log_view.setReadOnly(True)
        self.log_view.document().setMaximumBlockCount(2000)
        link_layout.addWidget(self.log_view, 1)
        body.addWidget(link_box)
        body.setStretchFactor(0, 3)
        body.setStretchFactor(1, 2)

        self.log("Select the mode and connect to the torq board." if not self.sim
                 else "Simulation: a torq/main board on localhost.")

    # ------------------------------------------------------------- settings
    def load_settings(self) -> None:
        names = self.store.value("servo/names", [])
        if isinstance(names, str):
            names = [names]
        for row, name in zip(self.rows, list(names or [])):
            row.name.setText(str(name))
        self.retry_ms.setValue(int(self.store.value("link/retry_ms", 500)))
        if not self.sim:
            mode = str(self.store.value("link/mode", "direct"))
            index = self.mode_combo.findData(mode)
            self.mode_combo.setCurrentIndex(index if index >= 0 else 0)
        self.on_mode_changed()

    def save_names(self) -> None:
        self.store.setValue("servo/names", [row.name.text().strip() for row in self.rows])

    def endpoints_for(self, mode: str) -> Endpoints:
        if mode == "sim":
            return self.sim_endpoints
        default = DEFAULT_ENDPOINTS[mode]
        return Endpoints(
            str(self.store.value(f"link/{mode}/local_ip", default.local_ip)),
            int(self.store.value(f"link/{mode}/local_port", default.local_port)),
            str(self.store.value(f"link/{mode}/remote_ip", default.remote_ip)),
            int(self.store.value(f"link/{mode}/remote_port", default.remote_port)),
        )

    def current_mode(self) -> str:
        return self.mode_combo.currentData()

    def on_mode_changed(self, _index=None) -> None:
        ep = self.endpoints_for(self.current_mode())
        self.local_ip.setText(ep.local_ip)
        self.local_port.setValue(ep.local_port)
        self.remote_ip.setText(ep.remote_ip)
        self.remote_port.setValue(ep.remote_port)

    def endpoints_from_fields(self) -> Endpoints:
        return Endpoints(self.local_ip.text().strip(), self.local_port.value(),
                         self.remote_ip.text().strip(), self.remote_port.value())

    def save_link_settings(self, mode: str, ep: Endpoints) -> None:
        self.store.setValue("link/retry_ms", self.retry_ms.value())
        if mode == "sim":
            return
        self.store.setValue("link/mode", mode)
        self.store.setValue(f"link/{mode}/local_ip", ep.local_ip)
        self.store.setValue(f"link/{mode}/local_port", ep.local_port)
        self.store.setValue(f"link/{mode}/remote_ip", ep.remote_ip)
        self.store.setValue(f"link/{mode}/remote_port", ep.remote_port)

    def on_retry_changed(self, value: int) -> None:
        if self.commander is not None:
            self.commander.retry_interval_s = value / 1000.0
        self.store.setValue("link/retry_ms", value)

    # ------------------------------------------------------------ connection
    @property
    def connected(self) -> bool:
        return self.link is not None and self.link.is_open

    def toggle_connection(self) -> None:
        if self.connected:
            self.disconnect_link()
        else:
            self.connect_link()

    def connect_link(self) -> bool:
        mode = self.current_mode()
        ep = self.endpoints_from_fields()
        link = MavlinkUdpLink(ep)
        try:
            link.open()
        except LinkError as exc:
            self.log(f"ERROR: {exc}")
            self.flash_status("Could not connect", LEVEL_COLOR["bad"])
            return False

        if mode == "sim":
            board = SimBoard(board=(ep.remote_ip, ep.remote_port),
                             ground=(ep.local_ip, ep.local_port),
                             servo_count=self.sim_servos, loss=self.sim_loss)
            try:
                board.open()
            except OSError as exc:
                link.close()
                self.log(f"ERROR: simulated board can't use {ep.remote_ip}:{ep.remote_port}: {exc}")
                self.flash_status("Could not connect", LEVEL_COLOR["bad"])
                return False
            self.sim_board = board
            self.log(f"Simulated torq/main board with {self.sim_servos} servo(s)"
                     + (f", {self.sim_loss:.0%} packet loss" if self.sim_loss else ""))

        self.link = link
        self.commander = ServoCommander(self.send_servo_packet, retry_interval_s=self.retry_ms.value() / 1000.0,
                                        log=self.log)
        self.board_last_heartbeat = None
        self.board_lost_reported = False
        self.no_heartbeat_hint_shown = False
        self.connected_at = time.monotonic()
        self.next_heartbeat = self.connected_at
        self.heartbeats_sent = 0
        self.last_send_error = ""
        self.save_link_settings(mode, ep)
        self.log(f"Listening on {ep.local_ip}:{ep.local_port}, board at "
                 f"{ep.remote_ip}:{ep.remote_port} ({MODE_LABELS[mode]})")
        self.flash_status("Connected - waiting for board heartbeat", LEVEL_COLOR["pending"])
        self.update_view()
        return True

    def disconnect_link(self) -> None:
        if self.commander is not None:
            self.commander.cancel_all()
        if self.link is not None:
            self.link.close()
        if self.sim_board is not None:
            self.sim_board.close()
        self.link = None
        self.sim_board = None
        self.log("Disconnected")
        self.flash_status("Disconnected", LEVEL_COLOR["none"])
        self.update_view()

    def closeEvent(self, event) -> None:
        if self.connected:
            self.disconnect_link()
        super().closeEvent(event)

    # ---------------------------------------------------------------- sends
    def send_servo_packet(self, servo: int, pulse_us: int, confirmation: int) -> bool:
        ok = self.link is not None and self.link.send_set_servo(servo, pulse_us, confirmation)
        self._note_send_error(ok)
        return ok

    def _note_send_error(self, ok: bool) -> None:
        if ok or self.link is None:
            return
        error = self.link.last_send_error
        if error != self.last_send_error:
            self.last_send_error = error
            self.log(f"Send failed: {error} (is the Ethernet cable connected?)")

    def command_servo(self, number: int, pulse_us: int) -> None:
        if self.commander is None or not self.connected:
            self.log("Not connected - command not sent")
            return
        self.commander.command(number, pulse_us)
        self.update_view()

    # ----------------------------------------------------------------- loop
    def on_poll(self) -> None:
        if not self.connected:
            return
        now = time.monotonic()
        if self.sim_board is not None:
            self.sim_board.poll()
        for msg in self.link.poll():
            self.handle_message(msg, now)
        if self.sim_board is not None:
            self.sim_board.poll()
        if now >= self.next_heartbeat:
            ok = self.link.send_heartbeat()
            self._note_send_error(ok)
            self.heartbeats_sent += ok
            self.next_heartbeat = now + HEARTBEAT_PERIOD_S
        self.commander.tick()
        self.check_board_link(now)

    def handle_message(self, msg, now: float) -> None:
        kind = msg.get_type()
        if msg.get_srcSystem() != BOARD_SYSTEM_ID or msg.get_srcComponent() != BOARD_COMPONENT_ID:
            return
        if kind == "HEARTBEAT":
            if self.board_last_heartbeat is None:
                self.log("Board heartbeat received (system 1, component 1)")
            elif self.board_lost_reported:
                self.log("Board heartbeat back")
            self.board_last_heartbeat = now
            self.board_lost_reported = False
        elif kind == "COMMAND_ACK":
            self.commander.handle_ack(msg.command, msg.result)

    def check_board_link(self, now: float) -> None:
        if self.board_last_heartbeat is None:
            if not self.no_heartbeat_hint_shown and now - self.connected_at > BOARD_TIMEOUT_S:
                self.no_heartbeat_hint_shown = True
                self.log("No board heartbeat yet. Check: board powered and on the cable, board "
                         f"at {self.link.endpoints.remote_ip}, and Windows Firewall allowing "
                         f"inbound UDP {self.link.endpoints.local_port} for Python.")
            return
        if not self.board_lost_reported and now - self.board_last_heartbeat > BOARD_TIMEOUT_S:
            self.board_lost_reported = True
            self.log(f"Board heartbeat LOST (none for {BOARD_TIMEOUT_S:.0f} s)")

    # ------------------------------------------------------------- logging
    def log(self, message: str) -> None:
        self.log_view.appendPlainText(f"{clock_text()}  {message}")

    def flash_status(self, text: str, color: str) -> None:
        self.status_label.setText(text)
        self.status_label.setStyleSheet(f"color: {color}; font-weight: bold;")

    # ------------------------------------------------------------ rendering
    def update_view(self) -> None:
        connected = self.connected
        now = time.monotonic()
        for widget in (self.mode_combo, self.local_ip, self.local_port, self.remote_ip,
                       self.remote_port):
            widget.setEnabled(not connected)
        self.connect_button.setText("Disconnect" if connected else "Connect")

        for row in self.rows:
            row.set_enabled(connected)
            if self.commander is None:
                text, level = "Not connected", "none"
            else:
                st = self.commander.servo(row.number)
                text, level = describe(st)
                if connected and row.edited and row.value.value() != st.commanded_us:
                    text += f" | {row.value.value()} µs set, not sent - press Send"
            row.status.setText(f"{row.label}: {text}")
            row.status.setStyleSheet(f"color: {LEVEL_COLOR[level]};")

        if not connected:
            board_text, level = "Board: not connected", "none"
        elif self.board_last_heartbeat is None:
            board_text, level = "Board: waiting for its heartbeat", "pending"
        else:
            age = now - self.board_last_heartbeat
            if age > BOARD_TIMEOUT_S:
                board_text, level = f"Board: LOST - last heartbeat {age:.1f} s ago", "bad"
            else:
                board_text, level = f"Board: connected - heartbeat {age:.1f} s ago", "ok"
        self.board_label.setText(board_text)
        self.board_label.setStyleSheet(f"color: {LEVEL_COLOR[level]}; font-weight: bold;")
        if level == "ok":
            self.flash_status("Connected", LEVEL_COLOR["ok"])
        elif level == "bad":
            self.flash_status("Board lost", LEVEL_COLOR["bad"])

        if connected:
            self.ground_label.setText(
                f"Laptop: sending heartbeat as system {GROUND_SYSTEM_ID} once a second "
                f"({self.heartbeats_sent} sent) - the board counts the laptop as connected "
                "while these arrive")
        else:
            self.ground_label.setText("Laptop: not sending")

        if self.commander is not None:
            s = self.commander.stats
            rtt = s.average_rtt_ms()
            parts = [f"Commands {s.commands}", f"packets {s.transmissions} ({s.retries} retries)",
                     f"ACKs {s.acks}", f"RTT avg {rtt:.0f} ms" if rtt is not None else "RTT -"]
            if s.stale or s.unmatched:
                parts.append(f"extra ACKs {s.stale + s.unmatched}")
            if self.link is not None and self.link.send_errors:
                parts.append(f"send errors {self.link.send_errors}")
            self.stats_label.setText(" · ".join(parts))
        else:
            self.stats_label.setText("")


def main() -> int:
    # A --windowed PyInstaller build has no console: give argparse somewhere to write.
    for name in ("stdout", "stderr"):
        if getattr(sys, name) is None:
            setattr(sys, name, open(os.devnull, "w"))
    parser = argparse.ArgumentParser(description="Ground controller for the torq GSE board")
    parser.add_argument("--sim", action="store_true",
                        help="simulate a torq/main board on localhost (no hardware)")
    parser.add_argument("--sim-servos", type=int, choices=range(1, SERVO_COUNT + 1), default=1,
                        help="--sim: servos the simulated board has (torq/main today: 1)")
    parser.add_argument("--sim-loss", type=float, default=0.0,
                        help="--sim: fraction of packets dropped each way, e.g. 0.3")
    args, qt_args = parser.parse_known_args()
    app = QApplication([sys.argv[0]] + qt_args)
    app.setStyle("Fusion")
    app.setFont(QFont("Monospace", 10))
    window = MainWindow(sim=args.sim, sim_servos=args.sim_servos,
                        sim_loss=max(0.0, min(args.sim_loss, 0.9)))
    window.show()
    if args.sim:
        window.connect_link()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
