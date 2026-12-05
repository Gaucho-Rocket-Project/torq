#!/usr/bin/env python3
"""Ground controller for the torq GSE board (MAVLink over UDP).

Covers the GSE firmware on torq's daq_connection branch:
  * board and ground heartbeats;
  * four servos (MAV_CMD_DO_SET_SERVO + COMMAND_ACK, 500-2500 µs), one
    command in flight at a time;
  * IGN, the board's timed relay (GSE_RELAY_CONTROL / GSE_RELAY_STATUS), with
    ARM, confirmation and Turn off now;
  * DAQ SD logging: start / stop / eject through the board (DAQ_CONTROL /
    DAQ_CONTROL_ACK), manual retry only;
  * the DAQ's 1 Hz readings (DAQ_SENSORS, DAQ_LOAD_CELL): table, charts, CSV.

    python src/ground_controller.py                 # real board
    python src/ground_controller.py --sim           # simulated board and DAQ
    python src/ground_controller.py --sim --sim-loss 0.3 --sim-no-daq
"""
from __future__ import annotations

import argparse
import os
import sys
import time

from PySide6.QtCore import QSettings, QStandardPaths, Qt, QTime, QTimer, QUrl
from PySide6.QtGui import QDesktopServices, QFont
from PySide6.QtWidgets import (
    QApplication,
    QCheckBox,
    QComboBox,
    QFileDialog,
    QGridLayout,
    QGroupBox,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QMessageBox,
    QPlainTextEdit,
    QPushButton,
    QSlider,
    QSpinBox,
    QSplitter,
    QVBoxLayout,
    QWidget,
)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from daq_control import (                                      # noqa: E402
    ACTION_LABELS, Action, DaqControl, describe_outcome, describe_pending, next_request_id,
)
from relay_control import (                                    # noqa: E402
    DEFAULT_DURATION_MS, RELAY_MAX_MS, RELAY_MIN_MS, RelayControl, describe_state,
)
from sensor_panel import SensorPanel, load_settings as load_sensor_settings  # noqa: E402
from sensors import SensorCsv, SensorState                     # noqa: E402
from servo_commands import (                                   # noqa: E402
    PRESETS_US, SERVO_COUNT, SERVO_MAX_US, SERVO_MIN_US, ServoCommander, describe,
)
from session_log import SessionLog                             # noqa: E402
from sim_board import SimBoard                                 # noqa: E402
from torq_link import (                                        # noqa: E402
    BOARD_COMPONENT_ID, BOARD_SYSTEM_ID, DEFAULT_ENDPOINTS, GROUND_COMPONENT_ID,
    GROUND_SYSTEM_ID, MODE_LABELS, Endpoints, LinkError, MavlinkUdpLink,
)

BOARD_TIMEOUT_S = 3.0          # same timeout the board uses for our heartbeat
LOG_FOLDER_NAME = "GSE ground controller logs"
EJECT_CONFIRM_TEXT = ("Eject the DAQ's SD card?\n\nThis stops logging if it is running, "
                      "flushes and closes the log files and unmounts the card. Nothing is "
                      "recorded until you press Start logging again.")
HEARTBEAT_PERIOD_S = 1.0
POLL_MS = 20
REFRESH_MS = 100
DEFAULT_SERVO_US = 1500

LEVEL_COLOR = {"none": "#8a9299", "pending": "#f1c40f", "ok": "#2ecc71", "bad": "#e74c3c",
               "warn": "#f1c40f"}

STYLE = """
QWidget { background: #080b0e; color: #d8dce0; font-family: monospace; font-size: 12px; }
QGroupBox { border: 1px solid #41474d; margin-top: 15px; padding-top: 8px; color: #ff9b26; font-weight: bold; }
QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 5px; }
QPushButton { padding: 6px 8px; border: 1px solid #626a71; background: #20262c; color: #e6e9eb; }
QPushButton:hover { border-color: #ff9b26; background: #303840; }
QPushButton:disabled { color: #62666a; background: #111417; border-color: #292d30; }
QPushButton#go { background: #153c2e; border-color: #378a60; }
QPushButton#danger { background: #59211f; border-color: #b74139; }
QPushButton#warn:checked { background: #6b4a10; border-color: #f1c40f; color: #ffe08a; }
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
        self.slider.setMinimumWidth(140)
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
    def __init__(self, sim: bool = False, sim_servos: int = SERVO_COUNT, sim_loss: float = 0.0,
                 store: QSettings | None = None, sim_endpoints: Endpoints | None = None,
                 sim_daq: bool = True, sim_daq_timeout_s: float = 30.0) -> None:
        super().__init__()
        self.sim = sim
        self.sim_servos = sim_servos
        self.sim_loss = sim_loss
        self.sim_daq = sim_daq
        self.sim_daq_timeout_s = sim_daq_timeout_s
        self.store = store if store is not None else QSettings("GSE", "TorqGroundController")
        self.sim_endpoints = sim_endpoints or DEFAULT_ENDPOINTS["sim"]

        self.link: MavlinkUdpLink | None = None
        self.sim_board: SimBoard | None = None
        self.commander: ServoCommander | None = None
        self.daq: DaqControl | None = None
        self.relay: RelayControl | None = None
        self.board_last_heartbeat: float | None = None
        self.board_lost_reported = False
        self.no_heartbeat_hint_shown = False
        self.connected_at = 0.0
        self.next_heartbeat = 0.0
        self.heartbeats_sent = 0
        self.last_send_error = ""
        self.sensors = SensorState(load_sensor_settings(self.store))
        self.sensor_data_lost_reported = False
        self.session_log: SessionLog | None = None
        self.sensor_csv: SensorCsv | None = None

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
        self.setMinimumWidth(1100)
        screen = QApplication.primaryScreen()
        area = screen.availableGeometry() if screen is not None else None
        self.resize(min(1750, area.width() - 40) if area else 1750,
                    min(940, area.height() - 60) if area else 940)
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

        conn.addWidget(QLabel("Servo retry every"))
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

        # Three columns: controls | sensors | link + log.
        body = QSplitter(Qt.Horizontal)
        body.setChildrenCollapsible(False)
        outer.addWidget(body, 1)

        left = QWidget()
        left_layout = QVBoxLayout(left)
        left_layout.setContentsMargins(0, 0, 0, 0)
        left_layout.addWidget(self.build_servo_box())
        left_layout.addWidget(self.build_ign_box())
        left_layout.addWidget(self.build_daq_box())
        left_layout.addStretch(1)
        body.addWidget(left)

        self.sensor_panel = SensorPanel(self.sensors, self.store, log=self.log)
        body.addWidget(self.sensor_panel)

        body.addWidget(self.build_link_box())
        body.setStretchFactor(0, 4)
        body.setStretchFactor(1, 4)
        body.setStretchFactor(2, 3)

        self.log("Select the mode and connect to the torq board." if not self.sim
                 else "Simulation: a GSE board and DAQ on localhost.")

    def note(self, text: str) -> QLabel:
        label = QLabel(text)
        label.setWordWrap(True)
        label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        return label

    def build_servo_box(self) -> QGroupBox:
        box = QGroupBox("SERVOS  /  MAV_CMD_DO_SET_SERVO  (commanded, not measured)")
        layout = QVBoxLayout(box)
        send_note = QLabel("The presets, slider and µs box only set the value. Nothing is "
                           "sent to the board until you press Send.")
        send_note.setWordWrap(True)
        send_note.setStyleSheet(f"color: {LEVEL_COLOR['pending']}; font-weight: bold;")
        layout.addWidget(send_note)
        grid = QGridLayout()
        grid.setHorizontalSpacing(10)
        grid.setVerticalSpacing(4)
        self.rows = [ServoRow(self, n, grid, (n - 1) * 2) for n in range(1, SERVO_COUNT + 1)]
        layout.addLayout(grid)
        layout.addWidget(self.note(
            f"Range {SERVO_MIN_US}-{SERVO_MAX_US} µs. One servo command is in flight at a time "
            "(the board's ACK doesn't say which servo it is for); others wait their turn. A sent "
            "value is resent until the board acknowledges it; Send again replaces it."))
        return box

    def build_ign_box(self) -> QGroupBox:
        box = QGroupBox("IGN  /  TIMED RELAY  (GSE board PG12 / D7 / CN10 pin 2)")
        layout = QVBoxLayout(box)
        state_row = QHBoxLayout()
        state_row.addWidget(QLabel("Relay output"))
        self.ign_state_label = QLabel("")
        self.ign_state_label.setStyleSheet("font: bold 15px monospace;")
        state_row.addWidget(self.ign_state_label, 1)
        layout.addLayout(state_row)

        row = QHBoxLayout()
        row.addWidget(QLabel("On for"))
        self.ign_duration = QSpinBox()
        self.ign_duration.setRange(RELAY_MIN_MS, RELAY_MAX_MS)
        self.ign_duration.setSingleStep(100)
        self.ign_duration.setSuffix(" ms")
        self.ign_duration.setValue(DEFAULT_DURATION_MS)
        self.ign_duration.valueChanged.connect(lambda v: self.store.setValue("ign/duration_ms", v))
        row.addWidget(self.ign_duration)
        self.ign_arm = QPushButton("ARM")
        self.ign_arm.setObjectName("warn")
        self.ign_arm.setCheckable(True)
        self.ign_arm.setToolTip("Arms IGN for one press. Esc disarms.")
        self.ign_arm.toggled.connect(self.on_ign_arm_toggled)
        row.addWidget(self.ign_arm)
        self.ign_fire = QPushButton("IGN")
        self.ign_fire.setObjectName("danger")
        self.ign_fire.setToolTip("Turns the relay on for the set time (asks first). Needs ARM.")
        self.ign_fire.clicked.connect(self.ign_fire_clicked)
        row.addWidget(self.ign_fire)
        self.ign_off = QPushButton("Turn off now")
        self.ign_off.setToolTip("Relay OFF at once. Works whenever the link is open.")
        self.ign_off.clicked.connect(self.ign_off_clicked)
        row.addWidget(self.ign_off)
        row.addStretch()
        layout.addLayout(row)

        self.ign_gate_label = QLabel("")
        self.ign_gate_label.setWordWrap(True)
        layout.addWidget(self.ign_gate_label)
        self.ign_reply_label = QLabel("")
        self.ign_reply_label.setWordWrap(True)
        layout.addWidget(self.ign_reply_label)
        layout.addWidget(self.note(
            "ARM, then IGN (asks to confirm). ARM is good for one IGN; Esc disarms. The board turns "
            "the relay off by itself when the time is up, even if the network drops. Shows the "
            "commanded output, not the relay contacts. IGN is never resent automatically."))
        return box

    def build_daq_box(self) -> QGroupBox:
        box = QGroupBox("DAQ  /  SD LOGGING  (DAQ_CONTROL through the GSE board)")
        layout = QVBoxLayout(box)
        buttons = QHBoxLayout()
        self.daq_buttons: dict[Action, QPushButton] = {}
        for action, name in ((Action.START, "go"), (Action.STOP, ""), (Action.EJECT, "danger")):
            button = QPushButton(ACTION_LABELS[action])
            if name:
                button.setObjectName(name)
            button.clicked.connect(lambda _checked=False, a=action: self.daq_request(a))
            buttons.addWidget(button)
            self.daq_buttons[action] = button
        self.daq_buttons[Action.START].setToolTip("Allowed from IDLE or SD EJECTED")
        self.daq_buttons[Action.STOP].setToolTip("Allowed while LOGGING; the card stays mounted")
        self.daq_buttons[Action.EJECT].setToolTip(
            "Stops logging, flushes and closes the files, unmounts the card")
        self.daq_retry = QPushButton("Retry")
        self.daq_retry.setToolTip("Send the pending request again (same request id). The DAQ "
                                  "never carries out the same request twice.")
        self.daq_retry.clicked.connect(self.daq_retry_clicked)
        buttons.addWidget(self.daq_retry)
        buttons.addStretch()
        layout.addLayout(buttons)

        self.daq_request_label = QLabel("")
        self.daq_request_label.setWordWrap(True)
        layout.addWidget(self.daq_request_label)
        self.daq_state_label = QLabel("")
        self.daq_state_label.setWordWrap(True)
        layout.addWidget(self.daq_state_label)
        layout.addWidget(self.note(
            "Pull the SD card only after Eject SD shows COMPLETED. One request at a time. Nothing "
            "is resent automatically: if a request gets no answer, press Retry. After 30 s with "
            "no final reply from the DAQ the board reports TIMEOUT (outcome unknown)."))
        return box

    def build_link_box(self) -> QGroupBox:
        box = QGroupBox("LINK")
        layout = QVBoxLayout(box)
        self.board_label = QLabel("")
        self.board_label.setWordWrap(True)
        self.daq_label = QLabel("")
        self.daq_label.setWordWrap(True)
        self.ground_label = self.note("")
        self.stats_label = self.note("")
        for label in (self.board_label, self.daq_label, self.ground_label, self.stats_label):
            layout.addWidget(label)
        log_row = QHBoxLayout()
        log_row.addWidget(QLabel("Link log"))
        log_row.addStretch()
        self.session_log_check = QCheckBox("Save session log")
        self.session_log_check.setToolTip("Write the link log and the DAQ readings to files: "
                                          "a session log and a sensor CSV per session")
        self.session_log_check.toggled.connect(self.on_session_log_toggled)
        log_row.addWidget(self.session_log_check)
        self.log_folder_button = QPushButton("Folder...")
        self.log_folder_button.setToolTip("Choose where session logs are saved")
        self.log_folder_button.clicked.connect(self.choose_log_folder)
        log_row.addWidget(self.log_folder_button)
        self.log_open_button = QPushButton("Open")
        self.log_open_button.setToolTip("Open the session log folder")
        self.log_open_button.clicked.connect(self.open_log_folder)
        log_row.addWidget(self.log_open_button)
        layout.addLayout(log_row)
        self.log_path_label = self.note("")
        self.log_path_label.setTextInteractionFlags(Qt.TextSelectableByMouse)
        layout.addWidget(self.log_path_label)
        self.log_view = QPlainTextEdit()
        self.log_view.setReadOnly(True)
        self.log_view.document().setMaximumBlockCount(2000)
        layout.addWidget(self.log_view, 1)
        return box

    # ------------------------------------------------------------- settings
    def load_settings(self) -> None:
        names = self.store.value("servo/names", [])
        if isinstance(names, str):
            names = [names]
        for row, name in zip(self.rows, list(names or [])):
            row.name.setText(str(name))
        self.retry_ms.setValue(int(self.store.value("link/retry_ms", 500)))
        duration = int(self.store.value("ign/duration_ms", DEFAULT_DURATION_MS))
        self.ign_duration.setValue(min(max(duration, RELAY_MIN_MS), RELAY_MAX_MS))
        enabled = str(self.store.value("log/enabled", "true")).lower() in ("true", "1")
        self.session_log_check.setChecked(enabled)     # starts the file via toggled
        self.update_log_path()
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

    def board_ok(self, now: float | None = None) -> bool:
        """Connected and the board's heartbeat is fresh."""
        now = time.monotonic() if now is None else now
        return (self.connected and self.board_last_heartbeat is not None
                and now - self.board_last_heartbeat <= BOARD_TIMEOUT_S)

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
            board = SimBoard(board=(ep.remote_ip, ep.remote_port), ground=(ep.local_ip, ep.local_port),
                             servo_count=self.sim_servos, loss=self.sim_loss,
                             daq_timeout_s=self.sim_daq_timeout_s)
            board.daq.connected = self.sim_daq
            try:
                board.open()
            except OSError as exc:
                link.close()
                self.log(f"ERROR: simulated board can't use {ep.remote_ip}:{ep.remote_port}: {exc}")
                self.flash_status("Could not connect", LEVEL_COLOR["bad"])
                return False
            self.sim_board = board
            self.log(f"Simulated GSE board with {self.sim_servos} servo(s)"
                     + (", DAQ connected" if self.sim_daq else ", no DAQ")
                     + (f", {self.sim_loss:.0%} packet loss" if self.sim_loss else ""))

        self.link = link
        self.commander = ServoCommander(self.send_servo_packet,
                                        retry_interval_s=self.retry_ms.value() / 1000.0, log=self.log)
        self.daq = DaqControl(self.send_daq_control, self.new_daq_request_id, log=self.log)
        self.relay = RelayControl(self.send_relay_control, log=self.log)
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
        if self.daq is not None:
            self.daq.drop("disconnected while waiting")
        if self.relay is not None:
            self.relay.cancel("disconnected")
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
            if self.relay is not None:
                self.log("Window closing: sending IGN OFF")
                self.relay.off()
            self.disconnect_link()
        self.stop_session_log("window closed")
        super().closeEvent(event)

    def keyPressEvent(self, event) -> None:
        if event.key() == Qt.Key_Escape and self.relay is not None and self.relay.armed:
            self.relay.disarm("Esc")
            self.update_view()
            return
        super().keyPressEvent(event)

    # ---------------------------------------------------------- session log
    def log_folder(self) -> str:
        folder = str(self.store.value("log/folder", "") or "")
        if not folder:
            docs = QStandardPaths.writableLocation(QStandardPaths.DocumentsLocation)
            folder = os.path.join(docs or os.path.expanduser("~"), LOG_FOLDER_NAME)
        return os.path.normpath(folder)

    def on_session_log_toggled(self, checked: bool) -> None:
        self.store.setValue("log/enabled", bool(checked))
        if checked:
            self.start_session_log()
        else:
            self.stop_session_log("turned off")
        self.update_log_path()

    def set_log_check(self, checked: bool) -> None:
        self.session_log_check.blockSignals(True)
        self.session_log_check.setChecked(checked)
        self.session_log_check.blockSignals(False)

    def start_session_log(self) -> None:
        if self.session_log is not None:
            return
        session = SessionLog(self.log_folder(), sim=self.sim)
        try:
            path = session.open()
            session.write("LOG", "Session started - GSE ground controller"
                          + (" (simulation)" if self.sim else ""))
            for line in self.log_view.toPlainText().splitlines():
                session.write("LOG", f"(before the file was opened) {line}")
        except OSError as exc:
            session.close()
            self.log(f"Session log: can't write in {session.folder}: {exc}")
            self.set_log_check(False)
            return
        self.session_log = session
        self.log(f"Session log: writing {path}")

    def stop_session_log(self, reason: str) -> None:
        self.close_sensor_csv()
        session = self.session_log
        if session is None:
            return
        self.session_log = None
        try:
            session.write("LOG", f"Session log closed ({reason})")
        except OSError:
            pass
        session.close()
        self.log(f"Session log: closed {session.path} ({reason})")

    def write_session(self, channel: str, text: str) -> None:
        session = self.session_log
        if session is None:
            return
        try:
            session.write(channel, text)
        except OSError as exc:                   # disk full, USB drive pulled
            self.session_log = None
            session.close()
            self.close_sensor_csv()
            self.set_log_check(False)
            self.update_log_path()
            self.log(f"Session log: writing {session.path} failed ({exc}) - file logging stopped")

    def sensor_csv_for_writing(self) -> SensorCsv | None:
        """The session's sensor CSV, created with the first reading while logging is on."""
        if self.session_log is None:
            return None
        if self.sensor_csv is None:
            csv_file = SensorCsv(self.log_folder(), sim=self.sim)
            try:
                path = csv_file.open()
            except OSError as exc:
                self.log(f"Sensor CSV: can't create it in {csv_file.folder}: {exc}")
                return None
            self.sensor_csv = csv_file
            self.sensor_panel.csv_name = os.path.basename(path)
            self.log(f"Sensor CSV: writing {path}")
        return self.sensor_csv

    def close_sensor_csv(self) -> None:
        if self.sensor_csv is not None:
            self.sensor_csv.close()
            self.log(f"Sensor CSV: closed {self.sensor_csv.path} ({self.sensor_csv.rows} rows)")
            self.sensor_csv = None
            self.sensor_panel.csv_name = ""

    def update_log_path(self) -> None:
        if self.session_log is not None:
            self.log_path_label.setText(f"Saving to {self.session_log.path} (sensor CSV alongside)")
        else:
            self.log_path_label.setText(f"Not saving. Folder: {self.log_folder()}")

    def choose_log_folder(self) -> None:
        folder = QFileDialog.getExistingDirectory(self, "Folder for session logs", self.log_folder())
        if not folder:
            return
        self.store.setValue("log/folder", folder)
        if self.session_log is not None:
            self.stop_session_log("folder changed")
            self.start_session_log()
        self.update_log_path()

    def open_log_folder(self) -> None:
        folder = self.log_folder()
        try:
            os.makedirs(folder, exist_ok=True)
        except OSError as exc:
            self.log(f"Session log: can't create {folder}: {exc}")
            return
        QDesktopServices.openUrl(QUrl.fromLocalFile(folder))

    # ------------------------------------------------------------------ IGN
    def confirm(self, title: str, text: str) -> bool:
        answer = QMessageBox.question(self, title, text,
                                      QMessageBox.Yes | QMessageBox.Cancel, QMessageBox.Cancel)
        return answer == QMessageBox.Yes

    def on_ign_arm_toggled(self, checked: bool) -> None:
        if self.relay is None or not self.connected:
            self.ign_arm.blockSignals(True)
            self.ign_arm.setChecked(False)
            self.ign_arm.blockSignals(False)
            return
        if checked:
            self.relay.arm()
        else:
            self.relay.disarm()
        self.update_view()

    def ign_fire_clicked(self) -> None:
        if self.relay is None or not self.connected:
            self.log("IGN: not connected")
            return
        blocker = self.relay.fire_blocker(self.board_ok())
        if blocker:
            self.log(f"IGN not sent: {blocker}")
            return
        duration = self.ign_duration.value()
        if not self.confirm("IGN", f"Fire IGN?\n\nThe relay turns ON for {duration} ms "
                            f"({duration / 1000:g} s), then off by itself."):
            self.relay.disarm("IGN cancelled")
            self.update_view()
            return
        self.relay.fire(duration, self.board_ok())
        self.update_view()

    def ign_off_clicked(self) -> None:
        if self.relay is None or not self.connected:
            self.log("IGN OFF: not connected")
            return
        self.relay.off()
        self.update_view()

    def send_relay_control(self, token: int, duration_ms: int) -> bool:
        ok = self.link is not None and self.link.send_relay_control(token, duration_ms)
        self._note_send_error(ok)
        return ok

    # ------------------------------------------------------------------ DAQ
    def new_daq_request_id(self) -> int:
        last = int(self.store.value("daq/last_request_id", 0))
        request_id = next_request_id(last)
        self.store.setValue("daq/last_request_id", request_id)
        return request_id

    def send_daq_control(self, request_id: int, action: int) -> bool:
        ok = self.link is not None and self.link.send_daq_control(request_id, action)
        self._note_send_error(ok)
        return ok

    def daq_request(self, action: Action) -> None:
        if self.daq is None or not self.connected:
            self.log("DAQ: not connected - request not sent")
            return
        if self.daq.busy:
            self.log("DAQ: a request is still pending - wait for it, or press Retry")
            return
        if action is Action.EJECT and not self.confirm("Eject SD card", EJECT_CONFIRM_TEXT):
            self.log("DAQ: Eject SD cancelled")
            return
        self.daq.request(action)
        self.update_view()

    def daq_retry_clicked(self) -> None:
        if self.daq is not None and self.connected:
            self.daq.retry()
        self.update_view()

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
        self.relay.tick()
        self.check_board_link(now)

    @staticmethod
    def for_us(msg) -> bool:
        return (msg.target_system == GROUND_SYSTEM_ID
                and msg.target_component == GROUND_COMPONENT_ID)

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
        elif kind == "DAQ_CONTROL_ACK":
            if self.for_us(msg):
                self.daq.handle_ack(msg.request_id, msg.action, msg.stage, msg.result)
        elif kind == "GSE_RELAY_STATUS":
            if self.for_us(msg):
                self.relay.handle_status(msg.next_token, msg.request_token, msg.remaining_ms,
                                         msg.state, msg.result)
        elif kind == "DAQ_SENSORS":
            first = self.sensors.latest is None
            snap = self.sensors.handle_sensors(msg)
            if first or self.sensor_data_lost_reported:
                self.log("DAQ sensor data " + ("received" if first else "back"))
            self.sensor_data_lost_reported = False
            self.write_session("SENS", self.sensors.summary(snap))
            csv_file = self.sensor_csv_for_writing()
            if csv_file is not None:
                self.write_csv(lambda: csv_file.write_sensors(snap, self.sensors.settings))
        elif kind == "DAQ_LOAD_CELL":
            snap = self.sensors.handle_load(msg)
            self.write_session("LOAD", self.sensors.load_summary(snap))
            csv_file = self.sensor_csv_for_writing()
            if csv_file is not None:
                self.write_csv(lambda: csv_file.write_load(snap))

    def write_csv(self, write) -> None:
        try:
            write()
        except OSError as exc:
            path = self.sensor_csv.path if self.sensor_csv else ""
            self.sensor_csv = None
            self.sensor_panel.csv_name = ""
            self.log(f"Sensor CSV: writing {path} failed ({exc}) - stopped")

    def check_board_link(self, now: float) -> None:
        if self.board_last_heartbeat is None:
            if not self.no_heartbeat_hint_shown and now - self.connected_at > BOARD_TIMEOUT_S:
                self.no_heartbeat_hint_shown = True
                self.log("No board heartbeat yet. Check: board powered and on the cable, board "
                         f"at {self.link.endpoints.remote_ip}, and Windows Firewall allowing "
                         f"inbound UDP {self.link.endpoints.local_port} for Python.")
        elif not self.board_lost_reported and now - self.board_last_heartbeat > BOARD_TIMEOUT_S:
            self.board_lost_reported = True
            self.log(f"Board heartbeat LOST (none for {BOARD_TIMEOUT_S:.0f} s)")
            if self.relay is not None:
                self.relay.disarm("board heartbeat lost")
        age = self.sensors.age(now)
        if age is not None and age > 3.0 and not self.sensor_data_lost_reported:
            self.sensor_data_lost_reported = True
            self.log("DAQ sensor data LOST (none for 3 s)")

    # ------------------------------------------------------------- logging
    def log(self, message: str) -> None:
        self.log_view.appendPlainText(f"{clock_text()}  {message}")
        self.write_session("LOG", message)

    def flash_status(self, text: str, color: str) -> None:
        self.status_label.setText(text)
        self.status_label.setStyleSheet(f"color: {color}; font-weight: bold;")

    def color_label(self, label: QLabel, level: str, bold: bool = True) -> None:
        css = f"color: {LEVEL_COLOR[level]};" + (" font-weight: bold;" if bold else "")
        if label.styleSheet() != css:
            label.setStyleSheet(css)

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
                text, level = describe(st, self.commander.retry_timeout_s, self.commander.active)
                if connected and row.edited and row.value.value() != st.commanded_us:
                    text += f" | {row.value.value()} µs set, not sent - press Send"
            row.status.setText(f"{row.label}: {text}")
            self.color_label(row.status, level, bold=False)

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
        self.color_label(self.board_label, level)
        if level == "ok":
            self.flash_status("Connected", LEVEL_COLOR["ok"])
        elif level == "bad":
            self.flash_status("Board lost", LEVEL_COLOR["bad"])

        age = self.sensors.age(now)
        if age is None:
            text, level = ("DAQ: no data yet - the board forwards the DAQ's readings once a second "
                           "(the DAQ's own heartbeat line is not forwarded)"), "none"
        elif age > 3.0:
            text, level = f"DAQ: LOST - last reading {age:.0f} s ago", "bad"
        else:
            text, level = f"DAQ: alive - reading {age:.1f} s ago (seq {self.sensors.latest.sequence})", "ok"
        self.daq_label.setText(text)
        self.color_label(self.daq_label, level, bold=level != "none")

        self.update_ign_view(now)
        self.update_daq_view(now)
        self.sensor_panel.refresh()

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
            parts = [f"Servo commands {s.commands}", f"packets {s.transmissions} ({s.retries} retries)",
                     f"ACKs {s.acks}", f"RTT avg {rtt:.0f} ms" if rtt is not None else "RTT -"]
            if s.stale or s.unmatched:
                parts.append(f"extra ACKs {s.stale + s.unmatched}")
            if self.link is not None and self.link.send_errors:
                parts.append(f"send errors {self.link.send_errors}")
            self.stats_label.setText(" · ".join(parts))
        else:
            self.stats_label.setText("")

    def update_ign_view(self, now: float) -> None:
        relay = self.relay if self.connected else None
        if relay is None:
            self.ign_state_label.setText("UNKNOWN - not connected")
            self.color_label(self.ign_state_label, "none")
            for w in (self.ign_arm, self.ign_fire, self.ign_off):
                w.setEnabled(False)
            self.ign_arm.blockSignals(True)
            self.ign_arm.setChecked(False)
            self.ign_arm.blockSignals(False)
            self.ign_gate_label.setText("")
            last = self.relay.last_reply if self.relay is not None else None
            self.ign_reply_label.setText(last[0] if last else "")
            if last:
                self.color_label(self.ign_reply_label, last[1], bold=False)
            return
        text, level = describe_state(relay, now)
        self.ign_state_label.setText(text)
        self.color_label(self.ign_state_label, level)
        board_ok = self.board_ok(now)
        self.ign_arm.setEnabled(True)
        self.ign_arm.blockSignals(True)
        self.ign_arm.setChecked(relay.armed)
        self.ign_arm.blockSignals(False)
        self.ign_arm.setText("ARMED" if relay.armed else "ARM")
        self.ign_fire.setEnabled(relay.can_fire(board_ok, now))
        self.ign_off.setEnabled(True)
        blocker = relay.fire_blocker(board_ok, now)
        if blocker:
            self.ign_gate_label.setText(f"IGN unavailable: {blocker}")
            self.color_label(self.ign_gate_label, "none", bold=False)
        else:
            self.ign_gate_label.setText(f"IGN ARMED - IGN turns the relay on for "
                                        f"{self.ign_duration.value()} ms")
            self.color_label(self.ign_gate_label, "pending")
        if relay.pending is not None:
            self.ign_reply_label.setText(f"{relay.pending.name}: sent, waiting for the board's status")
            self.color_label(self.ign_reply_label, "pending", bold=False)
        elif relay.last_reply is not None:
            self.ign_reply_label.setText(relay.last_reply[0])
            self.color_label(self.ign_reply_label, relay.last_reply[1], bold=False)
        else:
            self.ign_reply_label.setText("")

    def update_daq_view(self, now: float) -> None:
        connected = self.connected
        busy = self.daq is not None and self.daq.busy
        board_ok = self.board_ok(now)
        for button in self.daq_buttons.values():
            button.setEnabled(connected and board_ok and not busy)
        self.daq_retry.setEnabled(connected and busy)

        if self.daq is None:
            text, level = "Not connected", "none"
        elif busy:
            text, level = describe_pending(self.daq.pending, now), "pending"
        elif self.daq.last is not None:
            text, level = describe_outcome(self.daq.last)
        else:
            text, level = "No request sent since connecting", "none"
        if connected and self.daq is not None and not board_ok:
            text += "  |  buttons need a fresh board heartbeat"
        self.daq_request_label.setText(text)
        self.color_label(self.daq_request_label, level)

        parts = []
        snap = self.sensors.fresh(now)
        if snap is not None:
            parts.append(f"DAQ SD logging (from its readings): {'ON' if snap.logging else 'off'}")
        else:
            parts.append("DAQ SD logging: unknown (no fresh DAQ readings)")
        if self.daq is not None and self.daq.confirmed_state is not None:
            parts.append(f"last confirmed {now - self.daq.confirmed_at:.0f} s ago: "
                         f"{self.daq.confirmed_state}")
        self.daq_state_label.setText(" · ".join(parts))
        self.color_label(self.daq_state_label, "none", bold=False)


def main() -> int:
    # A --windowed PyInstaller build has no console: give argparse somewhere to write.
    for name in ("stdout", "stderr"):
        if getattr(sys, name) is None:
            setattr(sys, name, open(os.devnull, "w"))
    parser = argparse.ArgumentParser(description="Ground controller for the torq GSE board")
    parser.add_argument("--sim", action="store_true",
                        help="simulate the GSE board and DAQ on localhost (no hardware)")
    parser.add_argument("--sim-servos", type=int, choices=range(1, SERVO_COUNT + 1),
                        default=SERVO_COUNT, help="--sim: servos the simulated board has (default 4)")
    parser.add_argument("--sim-loss", type=float, default=0.0,
                        help="--sim: fraction of packets dropped each way, e.g. 0.3")
    parser.add_argument("--sim-no-daq", action="store_true",
                        help="--sim: no DAQ behind the board (no readings; requests time out)")
    args, qt_args = parser.parse_known_args()
    app = QApplication([sys.argv[0]] + qt_args)
    app.setStyle("Fusion")
    app.setFont(QFont("Monospace", 10))
    window = MainWindow(sim=args.sim, sim_servos=args.sim_servos,
                        sim_loss=max(0.0, min(args.sim_loss, 0.9)), sim_daq=not args.sim_no_daq)
    window.show()
    if args.sim:
        window.connect_link()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
