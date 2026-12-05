#!/usr/bin/env python3
"""Ground controller for the torq GSE board (MAVLink over UDP).

Covers what torq/main defines: board and ground heartbeats, and
MAV_CMD_DO_SET_SERVO with COMMAND_ACK, for four servos. torq/main itself has
MAX_SERVOS 1, so the board answers DENIED for servos 2-4 until that changes;
the window shows that per servo.

It also controls the DAQ over its command UART (torq branch daq_connection:
START_LOGGING / STOP_LOGGING / EJECT_SD and the DAQ heartbeat), through a
USB-to-UART adapter, because the ground board does not relay it yet.

    python src/ground_controller.py                 # real board
    python src/ground_controller.py --sim           # simulated torq/main board and DAQ
    python src/ground_controller.py --sim --sim-servos 4 --sim-loss 0.3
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

from daq_commands import (                                     # noqa: E402
    COMMAND_LABELS, DaqCommander, describe_outcome, describe_pending, next_request_id,
)
from daq_link import SIM_PORT, DaqLink, DaqLinkError, list_ports, open_serial  # noqa: E402
from daq_protocol import MAX_FRAME, Command, encode          # noqa: E402
from servo_commands import (                                   # noqa: E402
    PRESETS_US, SERVO_COUNT, SERVO_MAX_US, SERVO_MIN_US, ServoCommander, describe,
)
from sim_board import SimBoard                                 # noqa: E402
from session_log import SessionLog                             # noqa: E402
from sim_daq import SimDaqPort                                 # noqa: E402
from torq_link import (                                        # noqa: E402
    BOARD_COMPONENT_ID, BOARD_SYSTEM_ID, DEFAULT_ENDPOINTS, GROUND_SYSTEM_ID, MODE_LABELS,
    Endpoints, LinkError, MavlinkUdpLink,
)

BOARD_TIMEOUT_S = 3.0          # same timeout torq/main uses for our heartbeat
DAQ_TIMEOUT_S = 3.0            # the DAQ sends "heartbeat" once a second
DAQ_HEARTBEAT_TEXT = ("DAQ: heartbeat not available - the DAQ sends it on its own UART "
                      "(USART) and the ground board does not forward it to the laptop yet. "
                      "Connect a USB-UART adapter to the DAQ in the DAQ panel to see it here.")
DAQ_WIRING_TEXT = ("USB-UART adapter (3.3 V) to DAQ header J4: adapter TX -> pin 2 (RX, PB11), "
                   "adapter RX -> pin 3 (TX, PB10), GND -> pin 1, pin 4 (3.3 V) unconnected. "
                   "115200 8N1.")
SIM_PORT_LABEL = "Simulated DAQ"
LOG_FOLDER_NAME = "GSE ground controller logs"
EJECT_CONFIRM_TEXT = ("Eject the DAQ's SD card?\n\nThis stops logging if it is running, "
                      "flushes and closes the log files and unmounts the card. Nothing is "
                      "recorded until you press Start logging again.")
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

        self.daq_link: DaqLink | None = None
        self.daq: DaqCommander | None = None
        self.sim_daq: SimDaqPort | None = None
        self.daq_connected_at = 0.0
        self.daq_last_heartbeat: float | None = None
        self.daq_lost_reported = False
        self.daq_hint_shown = False
        self.session_log: SessionLog | None = None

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

        # Left column: servos, then the DAQ.
        left = QWidget()
        left_layout = QVBoxLayout(left)
        left_layout.setContentsMargins(0, 0, 0, 0)
        left_layout.addWidget(servo_box)
        left_layout.addWidget(self.build_daq_box(), 1)
        body.addWidget(left)

        link_box = QGroupBox("LINK")
        link_layout = QVBoxLayout(link_box)
        self.board_label = QLabel("")
        self.board_label.setWordWrap(True)
        self.daq_label = QLabel(DAQ_HEARTBEAT_TEXT)
        self.daq_label.setWordWrap(True)
        self.daq_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        self.ground_label = QLabel("")
        self.ground_label.setWordWrap(True)
        self.ground_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        self.stats_label = QLabel("")
        self.stats_label.setWordWrap(True)
        self.stats_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        link_layout.addWidget(self.board_label)
        link_layout.addWidget(self.daq_label)
        link_layout.addWidget(self.ground_label)
        link_layout.addWidget(self.stats_label)
        log_row = QHBoxLayout()
        log_row.addWidget(QLabel("Link log"))
        log_row.addStretch()
        self.session_log_check = QCheckBox("Save session log")
        self.session_log_check.setToolTip("Write the link log and all DAQ traffic to a file, "
                                          "one file per session")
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
        link_layout.addLayout(log_row)
        self.log_path_label = QLabel("")
        self.log_path_label.setWordWrap(True)
        self.log_path_label.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.log_path_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        link_layout.addWidget(self.log_path_label)
        self.log_view = QPlainTextEdit()
        self.log_view.setReadOnly(True)
        self.log_view.document().setMaximumBlockCount(2000)
        link_layout.addWidget(self.log_view, 1)
        body.addWidget(link_box)
        body.setStretchFactor(0, 3)
        body.setStretchFactor(1, 2)

        self.log("Select the mode and connect to the torq board." if not self.sim
                 else "Simulation: a torq/main board on localhost.")

    def build_daq_box(self) -> QGroupBox:
        box = QGroupBox("DAQ  /  UART COMMANDS  (direct serial, not through the ground board)")
        layout = QVBoxLayout(box)

        port_row = QHBoxLayout()
        port_row.addWidget(QLabel("Port"))
        self.daq_port = QComboBox()
        self.daq_port.setEditable(True)            # e.g. /dev/ttyUSB0 if it isn't listed
        self.daq_port.setMinimumWidth(260)
        port_row.addWidget(self.daq_port, 1)
        self.daq_refresh = QPushButton("Refresh")
        self.daq_refresh.setToolTip("List the serial ports again")
        self.daq_refresh.clicked.connect(self.refresh_daq_ports)
        port_row.addWidget(self.daq_refresh)
        self.daq_connect_button = QPushButton("Connect DAQ")
        self.daq_connect_button.clicked.connect(self.toggle_daq)
        port_row.addWidget(self.daq_connect_button)
        layout.addLayout(port_row)

        buttons = QHBoxLayout()
        self.daq_buttons: dict[Command, QPushButton] = {}
        for command, name in ((Command.START_LOGGING, "go"), (Command.STOP_LOGGING, ""),
                              (Command.EJECT_SD, "danger")):
            button = QPushButton(COMMAND_LABELS[command])
            if name:
                button.setObjectName(name)
            button.clicked.connect(lambda _checked=False, c=command: self.daq_request(c))
            buttons.addWidget(button)
            self.daq_buttons[command] = button
        self.daq_buttons[Command.START_LOGGING].setToolTip("START_LOGGING: allowed from IDLE or SD EJECTED")
        self.daq_buttons[Command.STOP_LOGGING].setToolTip("STOP_LOGGING: allowed while LOGGING")
        self.daq_buttons[Command.EJECT_SD].setToolTip(
            "EJECT_SD: stops logging, flushes and closes the files, unmounts the card")
        self.daq_abandon = QPushButton("Stop waiting")
        self.daq_abandon.setToolTip("Stop resending the current request (the DAQ may still carry it out)")
        self.daq_abandon.clicked.connect(self.daq_stop_waiting)
        buttons.addWidget(self.daq_abandon)
        buttons.addStretch()
        layout.addLayout(buttons)

        self.daq_request_label = QLabel("")
        self.daq_request_label.setWordWrap(True)
        layout.addWidget(self.daq_request_label)
        self.daq_state_label = QLabel("")
        self.daq_state_label.setWordWrap(True)
        layout.addWidget(self.daq_state_label)
        note = QLabel("Pull the SD card only after Eject SD shows COMPLETED. One request at a "
                      "time; each is resent until the DAQ answers. " + DAQ_WIRING_TEXT)
        note.setWordWrap(True)
        note.setStyleSheet(f"color: {LEVEL_COLOR['none']};")
        layout.addWidget(note)

        term_row = QHBoxLayout()
        term_row.addWidget(QLabel("DAQ terminal  (app> sent by the buttons, you> typed, daq< received)"))
        term_row.addStretch()
        self.daq_show_heartbeats = QCheckBox("Show heartbeats")
        self.daq_show_heartbeats.setChecked(True)
        term_row.addWidget(self.daq_show_heartbeats)
        clear = QPushButton("Clear")
        clear.clicked.connect(lambda: self.daq_terminal.clear())
        term_row.addWidget(clear)
        layout.addLayout(term_row)
        self.daq_terminal = QPlainTextEdit()
        self.daq_terminal.setReadOnly(True)
        self.daq_terminal.setMinimumHeight(110)
        self.daq_terminal.document().setMaximumBlockCount(5000)
        layout.addWidget(self.daq_terminal, 1)
        input_row = QHBoxLayout()
        self.daq_raw_input = QLineEdit()
        self.daq_raw_input.setMaxLength(MAX_FRAME - 1)     # the DAQ drops longer lines
        self.daq_raw_input.setPlaceholderText("Line to send as is, e.g. 1,REQUEST,NONE,START_LOGGING "
                                              "(Enter sends; an empty line resyncs the DAQ)")
        self.daq_raw_input.setToolTip("Sent exactly as typed plus LF. Typed requests skip the Eject "
                                      "confirmation and aren't tracked by the buttons; the DAQ "
                                      "rejects button requests while a typed one is running.")
        self.daq_raw_input.returnPressed.connect(self.send_daq_raw)
        input_row.addWidget(self.daq_raw_input, 1)
        self.daq_raw_send = QPushButton("Send line")
        self.daq_raw_send.clicked.connect(self.send_daq_raw)
        input_row.addWidget(self.daq_raw_send)
        layout.addLayout(input_row)

        self.refresh_daq_ports()
        return box

    # ------------------------------------------------------------- settings
    def load_settings(self) -> None:
        names = self.store.value("servo/names", [])
        if isinstance(names, str):
            names = [names]
        for row, name in zip(self.rows, list(names or [])):
            row.name.setText(str(name))
        self.retry_ms.setValue(int(self.store.value("link/retry_ms", 500)))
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
        for commander in (self.commander, self.daq):
            if commander is not None:
                commander.retry_interval_s = value / 1000.0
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
        if self.daq_connected:
            self.disconnect_daq()
        self.stop_session_log("window closed")
        super().closeEvent(event)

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
            self.session_log_check.blockSignals(True)
            self.session_log_check.setChecked(False)
            self.session_log_check.blockSignals(False)
            return
        self.session_log = session
        self.log(f"Session log: writing {path}")

    def stop_session_log(self, reason: str) -> None:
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
            self.session_log_check.blockSignals(True)
            self.session_log_check.setChecked(False)
            self.session_log_check.blockSignals(False)
            self.update_log_path()
            self.log(f"Session log: writing {session.path} failed ({exc}) - file logging stopped")

    def update_log_path(self) -> None:
        if self.session_log is not None:
            self.log_path_label.setText(f"Saving to {self.session_log.path}")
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

    # ------------------------------------------------------------------ DAQ
    @property
    def daq_connected(self) -> bool:
        return self.daq_link is not None and self.daq_link.is_open

    def refresh_daq_ports(self) -> None:
        current = self.daq_port.currentData() or self.daq_port.currentText().strip()
        wanted = current or str(self.store.value("daq/port", ""))
        self.daq_port.clear()
        if self.sim:
            self.daq_port.addItem(SIM_PORT_LABEL, SIM_PORT)
        for port in list_ports():
            self.daq_port.addItem(port.label(), port.device)
        index = self.daq_port.findData(wanted) if wanted else 0
        if index >= 0:
            self.daq_port.setCurrentIndex(index)
        elif wanted:
            self.daq_port.setEditText(wanted)

    def selected_daq_port(self) -> str:
        text = self.daq_port.currentText().strip()
        data = self.daq_port.currentData()
        if data and text == self.daq_port.itemText(self.daq_port.currentIndex()):
            return data
        return text

    def toggle_daq(self) -> None:
        if self.daq_connected:
            self.disconnect_daq()
        else:
            self.connect_daq()

    def connect_daq(self) -> bool:
        device = self.selected_daq_port()
        if not device:
            self.log("DAQ: no serial port selected - plug in the USB-UART adapter and press Refresh")
            return False
        if device == SIM_PORT:
            self.sim_daq = SimDaqPort(loss=self.sim_loss)
            port, name = self.sim_daq, SIM_PORT_LABEL
        else:
            try:
                port = open_serial(device)
            except DaqLinkError as exc:
                self.log(f"DAQ ERROR: {exc}")
                return False
            name = device
            self.store.setValue("daq/port", device)
        self.daq_link = DaqLink(port, name)
        self.daq = DaqCommander(self.send_daq_message, self.new_daq_request_id,
                                retry_interval_s=self.retry_ms.value() / 1000.0, log=self.log)
        self.daq_connected_at = time.monotonic()
        self.daq_last_heartbeat = None
        self.daq_lost_reported = False
        self.daq_hint_shown = False
        self.log(f"DAQ: opened {name} at 115200 8N1"
                 + (f" ({self.sim_loss:.0%} line loss)" if device == SIM_PORT and self.sim_loss else ""))
        self.update_view()
        return True

    def disconnect_daq(self, reason: str = "") -> None:
        if self.daq is not None and self.daq.busy:
            self.daq.abandon()
        if self.daq_link is not None:
            self.daq_link.close()
        self.daq_link = None
        self.sim_daq = None
        self.log("DAQ: disconnected" + (f" - {reason}" if reason else ""))
        self.update_view()

    def new_daq_request_id(self) -> int:
        last = int(self.store.value("daq/last_request_id", 0))
        request_id = next_request_id(last)
        self.store.setValue("daq/last_request_id", request_id)
        return request_id

    def send_daq_message(self, message) -> bool:
        ok = self.daq_link is not None and self.daq_link.send(message)
        line = encode(message).decode("ascii").rstrip("\n")
        if not ok and self.daq_link is not None:
            self.log(f"DAQ: send failed: {self.daq_link.last_error}")
            line += "   [send failed]"
        self.daq_terminal_line("app>", line)
        return ok

    def send_daq_raw(self) -> None:
        text = self.daq_raw_input.text()
        if not self.daq_connected:
            self.log("DAQ terminal: not connected - line not sent")
            return
        try:
            data = (text + "\n").encode("ascii")
        except UnicodeEncodeError:
            self.log("DAQ terminal: only plain ASCII can be sent")
            return
        ok = self.daq_link.send_raw(data)
        self.daq_terminal_line("you>", text + ("" if ok else f"   [send failed: {self.daq_link.last_error}]"))
        if ok:
            self.daq_raw_input.clear()

    def daq_terminal_line(self, who: str, text: str, heartbeat: bool = False) -> None:
        self.write_session({"app>": "APP>", "you>": "YOU>", "daq<": "DAQ<"}[who], text)
        if heartbeat and not self.daq_show_heartbeats.isChecked():
            return
        stamp = QTime.currentTime().toString("HH:mm:ss.zzz")
        self.daq_terminal.appendPlainText(f"{stamp}  {who} {text}")

    def confirm(self, title: str, text: str) -> bool:
        answer = QMessageBox.question(self, title, text,
                                      QMessageBox.Yes | QMessageBox.Cancel, QMessageBox.Cancel)
        return answer == QMessageBox.Yes

    def daq_request(self, command: Command) -> None:
        if self.daq is None or not self.daq_connected:
            self.log("DAQ: not connected - request not sent")
            return
        if self.daq.busy:
            self.log("DAQ: a request is still waiting for its answer - wait, or press Stop waiting")
            return
        if command is Command.EJECT_SD and not self.confirm("Eject SD card", EJECT_CONFIRM_TEXT):
            self.log("DAQ: Eject SD cancelled")
            return
        self.daq.request(command)
        self.update_view()

    def daq_stop_waiting(self) -> None:
        if self.daq is not None:
            self.daq.abandon()
        self.update_view()

    def poll_daq(self, now: float) -> None:
        discarded = self.daq_link.discarded
        try:
            events = self.daq_link.poll()
        except OSError as exc:              # adapter unplugged
            self.disconnect_daq(f"port error: {exc}")
            return
        if self.daq_link.discarded != discarded:
            self.daq_terminal_line("daq<", f"[line over {MAX_FRAME - 1} bytes - discarded]")
        for event in events:
            self.daq_terminal_line("daq<", event.text, heartbeat=event.kind == "heartbeat")
            if event.kind == "heartbeat":
                if self.daq_last_heartbeat is None:
                    self.log("DAQ heartbeat received")
                elif self.daq_lost_reported:
                    self.log("DAQ heartbeat back")
                self.daq_last_heartbeat = now
                self.daq_lost_reported = False
            elif event.kind == "reply":
                self.daq.handle_reply(event.message)
            elif event.text:
                self.log(f"DAQ sent: {event.text[:100]}")
        self.daq.tick()
        if self.daq_last_heartbeat is None:
            if not self.daq_hint_shown and now - self.daq_connected_at > DAQ_TIMEOUT_S:
                self.daq_hint_shown = True
                self.log("No DAQ heartbeat yet. Check: DAQ powered and running the daq_connection "
                         "firmware, adapter TX/RX not swapped, common GND, and the right port.")
        elif not self.daq_lost_reported and now - self.daq_last_heartbeat > DAQ_TIMEOUT_S:
            self.daq_lost_reported = True
            self.log(f"DAQ heartbeat LOST (none for {DAQ_TIMEOUT_S:.0f} s)")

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
        now = time.monotonic()
        if self.daq_connected:
            self.poll_daq(now)
        if not self.connected:
            return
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
        self.write_session("LOG", message)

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
                text, level = describe(st, self.commander.retry_timeout_s)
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

        self.update_daq_view(now)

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

    def update_daq_view(self, now: float) -> None:
        connected = self.daq_connected
        busy = self.daq is not None and self.daq.busy
        self.daq_port.setEnabled(not connected)
        self.daq_refresh.setEnabled(not connected)
        self.daq_connect_button.setText("Disconnect DAQ" if connected else "Connect DAQ")
        for button in self.daq_buttons.values():
            button.setEnabled(connected and not busy)
        self.daq_abandon.setEnabled(connected and busy)
        self.daq_raw_input.setEnabled(connected)
        self.daq_raw_send.setEnabled(connected)

        # Heartbeat, in the LINK panel next to the board's.
        if not connected:
            text, level = DAQ_HEARTBEAT_TEXT, "none"
        elif self.daq_last_heartbeat is None:
            text, level = f"DAQ: {self.daq_link.name} open - waiting for its heartbeat", "pending"
        else:
            age = now - self.daq_last_heartbeat
            if age > DAQ_TIMEOUT_S:
                text, level = f"DAQ: LOST - last heartbeat {age:.1f} s ago ({self.daq_link.name})", "bad"
            else:
                text, level = f"DAQ: connected - heartbeat {age:.1f} s ago ({self.daq_link.name})", "ok"
        self.daq_label.setText(text)
        weight = "" if level == "none" else " font-weight: bold;"
        self.daq_label.setStyleSheet(f"color: {LEVEL_COLOR[level]};{weight}")

        # Current or last request.
        if self.daq is None:
            text, level = "Not connected", "none"
        elif busy:
            text, level = describe_pending(self.daq.pending, now), "pending"
        elif self.daq.last is not None:
            text, level = describe_outcome(self.daq.last)
        else:
            text, level = "No request sent since connecting", "none"
        if self.daq is not None and connected:
            s = self.daq.stats
            text += f"  |  requests {s.requests}, lines sent {s.transmissions} ({s.retries} resends)"
        self.daq_request_label.setText(text)
        self.daq_request_label.setStyleSheet(f"color: {LEVEL_COLOR[level]}; font-weight: bold;")

        if self.daq is not None and self.daq.confirmed_state is not None:
            ago = now - self.daq.confirmed_at
            self.daq_state_label.setText(f"DAQ state, last confirmed {ago:.0f} s ago: "
                                         f"{self.daq.confirmed_state}")
        else:
            self.daq_state_label.setText("DAQ state: unknown - the DAQ has no status query; "
                                         "it is known once a request completes")
        self.daq_state_label.setStyleSheet(f"color: {LEVEL_COLOR['none']};")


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
                        help="--sim: fraction of packets (and DAQ lines) dropped each way, e.g. 0.3")
    args, qt_args = parser.parse_known_args()
    app = QApplication([sys.argv[0]] + qt_args)
    app.setStyle("Fusion")
    app.setFont(QFont("Monospace", 10))
    window = MainWindow(sim=args.sim, sim_servos=args.sim_servos,
                        sim_loss=max(0.0, min(args.sim_loss, 0.9)))
    window.show()
    if args.sim:
        window.connect_link()
        window.connect_daq()
    return app.exec()


if __name__ == "__main__":
    raise SystemExit(main())
