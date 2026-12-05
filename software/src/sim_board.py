"""--sim: a stand-in for the GSE board (and the DAQ behind it), over real UDP on localhost.

Behaves like the GSE firmware on torq's daq_connection branch
(apps/gse/src/network/mavlink_service.cpp and friends):
  * HEARTBEAT (system 1, component 1, MAV_TYPE_GENERIC, MAV_STATE_STANDBY)
    once a second to the ground address; only accepts packets from the ground IP;
  * a HEARTBEAT from system 250 / component 1 counts as "ground connected"
    (3 s timeout), which on the board lights the yellow LED;
  * COMMAND_LONG addressed to system 1, component 1 or 0:
      MAV_CMD_DO_SET_SERVO, servo 1-servo_count and a whole 500-2500 us
          -> ACCEPTED, servo set; anything else -> DENIED
      any other command -> UNSUPPORTED
    Every handled command gets exactly one COMMAND_ACK.
  * GSE_RELAY_CONTROL from 250/1 to 1/1: the token / timer rules of
    control/relay_state.hpp; GSE_RELAY_STATUS after each command and at 1 Hz.
  * DAQ_CONTROL from 250/1 to 1/1: the GSE's daq/control.cpp (QUEUED at once,
    same id = retry or replay, another id while pending = REJECTED
    INVALID_STATE) in front of a simulated DAQ state machine (fsm_uart.cpp:
    START from IDLE/EJECTED, STOP from LOGGING, EJECT from IDLE/LOGGING/EJECTED).
    With ``daq_connected`` False the DAQ never answers and the GSE reports
    TIMEOUT after ``daq_timeout_s`` (30 s on the board).
  * DAQ_SENSORS and DAQ_LOAD_CELL once a second while the DAQ is connected.

``loss`` drops that fraction of packets in each direction.
"""
from __future__ import annotations

import math
import random
import socket
import time
from dataclasses import dataclass

import gse_mavlink as mav

BOARD_SYSTEM_ID = 1
BOARD_COMPONENT_ID = 1
GROUND_SYSTEM_ID = 250
GROUND_COMPONENT_ID = 1
HEARTBEAT_PERIOD_S = 1.0
GROUND_TIMEOUT_S = 3.0
FIRMWARE_MIN_US = 500
FIRMWARE_MAX_US = 2500
RELAY_MAX_MS = 60000

DAQ_ACCEPT_S = 0.05                       # UART round trip + FSM queueing
DAQ_OPERATION_S = {mav.DAQ_CONTROL_ACTION_START: 0.3, mav.DAQ_CONTROL_ACTION_STOP: 0.3,
                   mav.DAQ_CONTROL_ACTION_EJECT: 1.0}
DAQ_ALLOWED = {mav.DAQ_CONTROL_ACTION_START: ("IDLE", "EJECTED"),
               mav.DAQ_CONTROL_ACTION_STOP: ("LOGGING",),
               mav.DAQ_CONTROL_ACTION_EJECT: ("IDLE", "LOGGING", "EJECTED")}
DAQ_TARGET = {mav.DAQ_CONTROL_ACTION_START: "LOGGING", mav.DAQ_CONTROL_ACTION_STOP: "IDLE",
              mav.DAQ_CONTROL_ACTION_EJECT: "EJECTED"}

S = mav  # short names below
STAGE_QUEUED, STAGE_ACCEPTED = S.DAQ_CONTROL_STAGE_QUEUED, S.DAQ_CONTROL_STAGE_ACCEPTED
STAGE_COMPLETED, STAGE_FAILED = S.DAQ_CONTROL_STAGE_COMPLETED, S.DAQ_CONTROL_STAGE_FAILED
STAGE_REJECTED, STAGE_TIMEOUT = S.DAQ_CONTROL_STAGE_REJECTED, S.DAQ_CONTROL_STAGE_TIMEOUT
RES_NONE, RES_SUCCESS = S.DAQ_CONTROL_RESULT_NONE, S.DAQ_CONTROL_RESULT_SUCCESS
RES_INVALID_REQUEST = S.DAQ_CONTROL_RESULT_INVALID_REQUEST
RES_INVALID_STATE = S.DAQ_CONTROL_RESULT_INVALID_STATE
RES_INTERNAL = S.DAQ_CONTROL_RESULT_INTERNAL_ERROR


@dataclass
class _Reply:
    request_id: int
    action: int
    stage: int
    result: int


class SimRelay:
    """control/relay_state.hpp plus the board's off timer."""

    def __init__(self, token: int) -> None:
        self.next_token = token & 0xFFFFFFFF
        self.request_token = 0
        self.output = mav.RELAY_OUTPUT_STATE_OFF
        self.result = mav.MAV_RESULT_ACCEPTED
        self.deadline = 0.0
        self.pulses: list[int] = []               # accepted ON durations, for tests
        self._pulse: tuple[int, int] | None = None

    def request(self, token: int, duration_ms: int, now: float) -> None:
        self.request_token = token
        if duration_ms == 0:
            self.next_token = (self.next_token + 1) & 0xFFFFFFFF
            self.deadline = 0.0
            self.output = mav.RELAY_OUTPUT_STATE_OFF
            self.result = mav.MAV_RESULT_ACCEPTED
            return
        if self._pulse == (token, duration_ms):
            self.result = mav.MAV_RESULT_ACCEPTED        # replay: never extend or restart
            return
        if token != self.next_token:
            self.result = mav.MAV_RESULT_DENIED
            return
        self.next_token = (self.next_token + 1) & 0xFFFFFFFF
        if duration_ms > RELAY_MAX_MS:
            self.result = mav.MAV_RESULT_DENIED
            return
        if self.output == mav.RELAY_OUTPUT_STATE_ON:
            self.result = mav.MAV_RESULT_TEMPORARILY_REJECTED
            return
        self.output = mav.RELAY_OUTPUT_STATE_ON
        self.deadline = now + duration_ms / 1000
        self._pulse = (token, duration_ms)
        self.pulses.append(duration_ms)
        self.result = mav.MAV_RESULT_ACCEPTED

    def expire(self, now: float) -> None:
        if self.output == mav.RELAY_OUTPUT_STATE_ON and now >= self.deadline:
            self.output = mav.RELAY_OUTPUT_STATE_OFF
            self.deadline = 0.0

    def remaining_ms(self, now: float) -> int:
        if self.output != mav.RELAY_OUTPUT_STATE_ON:
            return 0
        return max(0, int((self.deadline - now) * 1000))


class SimDaq:
    """The GSE's remote-control record (daq/control.cpp) and the DAQ behind it."""

    def __init__(self, clock, timeout_s: float) -> None:
        self.clock = clock
        self.timeout_s = timeout_s
        self.connected = True
        self.state = "IDLE"
        self.fail_next = False                    # test hook: next operation FAILS
        self.posted: list[int] = []               # actions the DAQ actually carried out
        self.uart_sends = 0
        self._have_request = False
        self._pending = False
        self._reply = _Reply(0, 0, STAGE_QUEUED, RES_NONE)
        self._events: list[tuple[float, str]] = []
        self._timeout_at = 0.0
        self._outbox: list[_Reply] = []

    def request(self, request_id: int, action: int) -> _Reply:
        now = self.clock()
        if action not in DAQ_ALLOWED:
            return _Reply(request_id, action, STAGE_REJECTED, RES_INVALID_REQUEST)
        if self._have_request and request_id == self._reply.request_id:
            if action != self._reply.action:
                return _Reply(request_id, action, STAGE_REJECTED, RES_INVALID_REQUEST)
            if self._pending:                     # retry: resend the UART line
                self._uart_send(now)
                if self._reply.stage == STAGE_TIMEOUT:
                    self._reply.stage = STAGE_QUEUED
            return _Reply(**vars(self._reply))
        if self._pending:
            return _Reply(request_id, action, STAGE_REJECTED, RES_INVALID_STATE)
        self._have_request = self._pending = True
        self._reply = _Reply(request_id, action, STAGE_QUEUED, RES_NONE)
        self._uart_send(now)
        return _Reply(**vars(self._reply))

    def _uart_send(self, now: float) -> None:
        self.uart_sends += 1
        self._timeout_at = now + self.timeout_s
        if not self.connected:
            return
        # A retry the DAQ already has only replays its status; the GSE already knows it.
        if not self._events and self._reply.stage in (STAGE_QUEUED, STAGE_TIMEOUT):
            self._events.append((now + DAQ_ACCEPT_S, "accept"))

    def _finish(self, stage: int, result: int) -> None:
        self._reply.stage, self._reply.result = stage, result
        self._pending = False
        self._outbox.append(_Reply(**vars(self._reply)))

    def poll(self) -> list[_Reply]:
        now = self.clock()
        due = [e for e in self._events if e[0] <= now]
        self._events = [e for e in self._events if e[0] > now]
        for _, kind in due:
            action = self._reply.action
            if kind == "accept":
                if self.state not in DAQ_ALLOWED[action]:
                    self._finish(STAGE_REJECTED, RES_INVALID_STATE)
                    continue
                self._reply.stage = STAGE_ACCEPTED
                self._outbox.append(_Reply(**vars(self._reply)))
                if action == mav.DAQ_CONTROL_ACTION_STOP:
                    self.state = "STOPPING"
                self._events.append((now + DAQ_OPERATION_S[action], "complete"))
            elif kind == "complete":
                if self.fail_next:
                    self.fail_next = False
                    self.state = "ERROR"
                    self._finish(STAGE_FAILED, RES_INTERNAL)
                else:
                    self.state = DAQ_TARGET[action]
                    self.posted.append(action)
                    self._finish(STAGE_COMPLETED, RES_SUCCESS)
        if self._pending and self._reply.stage != STAGE_TIMEOUT and now >= self._timeout_at:
            self._reply.stage, self._reply.result = STAGE_TIMEOUT, RES_NONE
            self._outbox.append(_Reply(**vars(self._reply)))
        out, self._outbox = self._outbox, []
        return out

    @property
    def logging(self) -> bool:
        return self.state == "LOGGING"


class SimBoard:
    def __init__(self, board=("127.0.0.1", 14551), ground=("127.0.0.1", 14550),
                 servo_count: int = 4, loss: float = 0.0, clock=time.monotonic,
                 seed: int | None = None, daq_timeout_s: float = 30.0,
                 sensor_period_s: float = 1.0) -> None:
        self.board = board
        self.ground = ground
        self.servo_count = servo_count
        self.loss = loss
        self.clock = clock
        self.rng = random.Random(seed)
        self.mav = mav.MAVLink(None, srcSystem=BOARD_SYSTEM_ID, srcComponent=BOARD_COMPONENT_ID)
        self.mav.robust_parsing = True
        self.pulses_us: list[int | None] = [None] * servo_count   # None = no pulse (boot)
        self.commands_received = 0
        self.acks_sent = 0
        self.dropped = 0
        self.last_ground_heartbeat = None
        self.relay = SimRelay(self.rng.getrandbits(32))
        self.daq = SimDaq(clock, daq_timeout_s)
        self.sensor_period_s = sensor_period_s
        self.sensor_sequence = 0
        self.relay_statuses = 0
        self._sock: socket.socket | None = None
        self._next_heartbeat = 0.0
        self._next_sensors = 0.0
        self._opened_at = 0.0

    # ------------------------------------------------------------ socket
    def open(self) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.bind(self.board)
        sock.setblocking(False)
        self._sock = sock
        self._opened_at = self.clock()
        self._next_heartbeat = self._opened_at
        self._next_sensors = self._opened_at + 0.2

    def close(self) -> None:
        if self._sock is not None:
            self._sock.close()
            self._sock = None

    def _send(self, msg) -> None:
        if self._sock is None:
            return
        data = msg.pack(self.mav)
        if self.loss and self.rng.random() < self.loss:
            self.dropped += 1
            return
        try:
            self._sock.sendto(data, self.ground)
        except OSError:
            pass

    @property
    def ground_connected(self) -> bool:
        return (self.last_ground_heartbeat is not None and
                self.clock() - self.last_ground_heartbeat < GROUND_TIMEOUT_S)

    # -------------------------------------------------------------- loop
    def poll(self) -> None:
        """Receive and answer everything waiting; send what is due."""
        if self._sock is None:
            return
        now = self.clock()
        self.relay.expire(now)
        if now >= self._next_heartbeat:
            self._send(self.mav.heartbeat_encode(
                mav.MAV_TYPE_GENERIC, mav.MAV_AUTOPILOT_INVALID, 0, 0, mav.MAV_STATE_STANDBY))
            self._send_relay_status(now)
            self._next_heartbeat = now + HEARTBEAT_PERIOD_S
        for reply in self.daq.poll():
            self._send_daq_reply(reply)
        if now >= self._next_sensors:
            if self.daq.connected:
                self._send_sensors(now)
            self._next_sensors = now + self.sensor_period_s
        for _ in range(200):
            try:
                data, (ip, _port) = self._sock.recvfrom(4096)
            except (BlockingIOError, InterruptedError):
                break
            except ConnectionResetError:
                continue
            except OSError:
                break
            if ip != self.ground[0]:
                continue                                 # board accepts only the ground IP
            if self.loss and self.rng.random() < self.loss:
                self.dropped += 1
                continue
            for msg in self.mav.parse_buffer(data) or []:
                self._handle(msg)

    def _from_ground(self, msg) -> bool:
        return msg.get_srcSystem() == GROUND_SYSTEM_ID and msg.get_srcComponent() == GROUND_COMPONENT_ID

    def _to_board(self, msg) -> bool:
        return msg.target_system == BOARD_SYSTEM_ID and msg.target_component == BOARD_COMPONENT_ID

    def _handle(self, msg) -> None:
        kind = msg.get_type()
        if kind == "HEARTBEAT":
            if self._from_ground(msg):
                self.last_ground_heartbeat = self.clock()
        elif kind == "COMMAND_LONG":
            self._handle_command(msg)
        elif kind == "GSE_RELAY_CONTROL":
            if self._from_ground(msg) and self._to_board(msg):
                self.relay.request(msg.token, msg.duration_ms, self.clock())
                self._send_relay_status(self.clock())
        elif kind == "DAQ_CONTROL":
            if self._from_ground(msg) and self._to_board(msg):
                self._send_daq_reply(self.daq.request(msg.request_id, msg.action))

    def _handle_command(self, cmd) -> None:
        if cmd.target_system != BOARD_SYSTEM_ID or cmd.target_component not in (BOARD_COMPONENT_ID, 0):
            return
        self.commands_received += 1
        result = mav.MAV_RESULT_UNSUPPORTED
        if cmd.command == mav.MAV_CMD_DO_SET_SERVO:
            servo, pulse = cmd.param1, cmd.param2
            if (1 <= servo <= self.servo_count and FIRMWARE_MIN_US <= pulse <= FIRMWARE_MAX_US
                    and servo == int(servo) and pulse == int(pulse)):
                self.pulses_us[int(servo) - 1] = int(pulse)
                result = mav.MAV_RESULT_ACCEPTED
            else:
                result = mav.MAV_RESULT_DENIED
        self.acks_sent += 1
        self._send(self.mav.command_ack_encode(
            cmd.command, result, 0, 0, cmd.get_srcSystem(), cmd.get_srcComponent()))

    def _send_relay_status(self, now: float) -> None:
        r = self.relay
        self.relay_statuses += 1
        self._send(self.mav.gse_relay_status_encode(
            r.next_token, r.request_token, r.remaining_ms(now),
            GROUND_SYSTEM_ID, GROUND_COMPONENT_ID, r.output, r.result))

    def _send_daq_reply(self, reply: _Reply) -> None:
        self._send(self.mav.daq_control_ack_encode(
            reply.request_id, GROUND_SYSTEM_ID, GROUND_COMPONENT_ID,
            reply.action, reply.stage, reply.result))

    def _send_sensors(self, now: float) -> None:
        """Plausible bench readings: two thermocouples, one open, one disabled."""
        t = now - self._opened_at
        uptime = int(t * 1000) + 5000
        g = self.rng.gauss
        self.sensor_sequence = (self.sensor_sequence + 1) & 0xFFFFFFFF
        temps = [int((21.5 + 0.4 * math.sin(t / 20) + g(0, 0.05)) * 1000),
                 int((23.0 + 2.0 * math.sin(t / 45) + g(0, 0.05)) * 1000), 0, 0]
        cj = [int((22.0 + g(0, 0.02)) * 1000)] * 3 + [0]
        pressure = [int(4000 + 1500 * (1 + math.sin(t / 15)) + g(0, 8)),
                    int(12000 + g(0, 10)), int(abs(g(0, 3))), int(7000 + 300 * math.sin(t / 7))]
        raw = [int(ua * 130 * 4095 / 3_300_000) for ua in pressure]
        accel = [int(g(0, 4)), int(g(0, 4)), int(1000 + g(0, 4))]
        self._send(self.mav.daq_sensors_encode(
            self.sensor_sequence, uptime, uptime - 40, uptime - 10, uptime - 5,
            temps, cj, pressure, accel, raw, [int(a / 4) for a in accel],
            [0, 0, 0x01, 0],                     # TC3: open circuit
            0b0111, 0b0011, 0b0111, 0b0111, 0b1111, 0b01, int(self.daq.logging)))
        force_mn = int(150_000 + 50_000 * math.sin(t / 10) + g(0, 300))
        load_raw = int(force_mn * 2.1)
        self._send(self.mav.daq_load_cell_encode(
            self.sensor_sequence, uptime, uptime - 3, load_raw, int(load_raw * 0.298),
            force_mn, 0, 0b1011))
