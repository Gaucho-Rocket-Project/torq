"""--sim: a stand-in for the torq/main GSE board, over real UDP on localhost.

Behaves like src/network/mavlink_service.cpp on torq/main:
  * HEARTBEAT (system 1, component 1, MAV_TYPE_GENERIC, MAV_STATE_STANDBY)
    once a second to the ground address;
  * only accepts packets from the ground IP;
  * a HEARTBEAT from system 250 / component 1 counts as "ground connected"
    (3 s timeout), which on the board lights the yellow LED;
  * COMMAND_LONG addressed to system 1, component 1 or 0:
      MAV_CMD_DO_SET_SERVO with 1 <= param1 <= servo_count:
          param2 not a whole number   -> DENIED
          param2 outside 500-2500 us  -> FAILED (Servo::setPulseWidth -EINVAL)
          otherwise                   -> ACCEPTED, servo set
      MAV_CMD_DO_SET_SERVO with any other param1 -> DENIED
      any other command                          -> UNSUPPORTED
    Every handled command gets exactly one COMMAND_ACK.

servo_count = 1 matches torq/main today (MAX_SERVOS 1); 4 is the planned board.
``loss`` drops that fraction of packets in each direction, to show retries.
``status_hz`` > 0 also sends GSE_STATUS (protocols/gse.xml) at that rate. torq/main
defines that message but does not send it, so the default is 0.
"""
from __future__ import annotations

import random
import socket
import time

from pymavlink.dialects.v20 import common as mavlink2

from gse_dialect import gse_status_encode

BOARD_SYSTEM_ID = 1
BOARD_COMPONENT_ID = 1
GROUND_SYSTEM_ID = 250
GROUND_COMPONENT_ID = 1
HEARTBEAT_PERIOD_S = 1.0
GROUND_TIMEOUT_S = 3.0
FIRMWARE_MIN_US = 500
FIRMWARE_MAX_US = 2500


class SimBoard:
    def __init__(self, board=("127.0.0.1", 14551), ground=("127.0.0.1", 14550),
                 servo_count: int = 1, loss: float = 0.0, clock=time.monotonic,
                 seed: int | None = None, status_hz: float = 0.0) -> None:
        self.board = board
        self.ground = ground
        self.servo_count = servo_count
        self.loss = loss
        self.status_hz = status_hz
        self.status_pressure_psi = 650.0     # simulated value for the placeholder field
        self.status_state = 0
        self.status_sent = 0
        self._opened_at = 0.0
        self._next_status = 0.0
        self.clock = clock
        self.rng = random.Random(seed)
        self.mav = mavlink2.MAVLink(None, srcSystem=BOARD_SYSTEM_ID,
                                    srcComponent=BOARD_COMPONENT_ID)
        self.mav.robust_parsing = True
        self.pulses_us: list[int | None] = [None] * servo_count   # None = no pulse (boot)
        self.commands_received = 0
        self.acks_sent = 0
        self.dropped = 0
        self.last_ground_heartbeat = None
        self._sock: socket.socket | None = None
        self._next_heartbeat = 0.0

    # ------------------------------------------------------------ socket
    def open(self) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.bind(self.board)
        sock.setblocking(False)
        self._sock = sock
        self._next_heartbeat = self.clock()
        self._opened_at = self.clock()
        self._next_status = self._opened_at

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
        """Receive and answer everything waiting; send the heartbeat when due."""
        if self._sock is None:
            return
        now = self.clock()
        if now >= self._next_heartbeat:
            self._send(self.mav.heartbeat_encode(
                mavlink2.MAV_TYPE_GENERIC, mavlink2.MAV_AUTOPILOT_INVALID, 0, 0,
                mavlink2.MAV_STATE_STANDBY))
            self._next_heartbeat = now + HEARTBEAT_PERIOD_S
        if self.status_hz > 0 and now >= self._next_status:
            pressure = self.status_pressure_psi + self.rng.gauss(0.0, 0.5)
            self._send(gse_status_encode(int((now - self._opened_at) * 1000),
                                         pressure, self.status_state))
            self.status_sent += 1
            self._next_status = now + 1.0 / self.status_hz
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

    def _handle(self, msg) -> None:
        kind = msg.get_type()
        if kind == "HEARTBEAT":
            if (msg.get_srcSystem() == GROUND_SYSTEM_ID and
                    msg.get_srcComponent() == GROUND_COMPONENT_ID):
                self.last_ground_heartbeat = self.clock()
        elif kind == "COMMAND_LONG":
            self._handle_command(msg)

    def _handle_command(self, cmd) -> None:
        if cmd.target_system != BOARD_SYSTEM_ID or cmd.target_component not in (BOARD_COMPONENT_ID, 0):
            return
        self.commands_received += 1
        result = mavlink2.MAV_RESULT_UNSUPPORTED
        if cmd.command == mavlink2.MAV_CMD_DO_SET_SERVO:
            if 1.0 <= cmd.param1 <= float(self.servo_count):
                servo = int(cmd.param1)
                pulse = int(cmd.param2)
                if float(pulse) != cmd.param2:
                    result = mavlink2.MAV_RESULT_DENIED
                elif not FIRMWARE_MIN_US <= pulse <= FIRMWARE_MAX_US:
                    result = mavlink2.MAV_RESULT_FAILED
                else:
                    self.pulses_us[servo - 1] = pulse
                    result = mavlink2.MAV_RESULT_ACCEPTED
            else:
                result = mavlink2.MAV_RESULT_DENIED
        self.acks_sent += 1
        self._send(self.mav.command_ack_encode(
            cmd.command, result, 0, 0, cmd.get_srcSystem(), cmd.get_srcComponent()))
