"""MAVLink 2 over UDP to the torq GSE board.

The GSE firmware (apps/gse/src/network/mavlink_service.cpp, ethernet_transport):
  * board 192.168.10.2, listens on UDP 14551, sends to 192.168.10.1:14550;
  * it only accepts packets from 192.168.10.1;
  * it sends HEARTBEAT (system 1, component 1) once a second;
  * it treats HEARTBEAT from system 250 / component 1 as "ground station
    connected" (3 s timeout);
  * it runs COMMAND_LONG MAV_CMD_DO_SET_SERVO (param1 = servo 1-4, param2 =
    pulse in us) and answers with COMMAND_ACK;
  * torq's own messages (protocols/gse.xml, parsed by gse_mavlink.py):
      DAQ_CONTROL -> DAQ_CONTROL_ACK          DAQ start / stop / eject
      GSE_RELAY_CONTROL -> GSE_RELAY_STATUS    timed relay (IGN); status also 1 Hz
      DAQ_SENSORS, DAQ_LOAD_CELL               DAQ readings, 1 Hz
    They must come from / be addressed to system 250 component 1.

Modes:
  direct  the laptop's Ethernet adapter is 192.168.10.1 and talks to the board;
  relay   tools/udp_relay.py owns the Ethernet socket (Mac setup) and the app
          talks to it on localhost (receive 14600, send 14601);
  sim     sim_board.SimBoard on localhost.

No Qt: the window polls ``poll()`` from a timer.
"""
from __future__ import annotations

import errno
import socket
from dataclasses import dataclass

import gse_mavlink as mavlink2     # generated from protocols/gse.xml (tools/generate_dialect.py)

GROUND_SYSTEM_ID = 250
GROUND_COMPONENT_ID = 1
BOARD_SYSTEM_ID = 1
BOARD_COMPONENT_ID = 1


@dataclass(frozen=True)
class Endpoints:
    local_ip: str
    local_port: int
    remote_ip: str
    remote_port: int

    def describe(self) -> str:
        return f"{self.local_ip}:{self.local_port} <-> {self.remote_ip}:{self.remote_port}"


MODES = ("direct", "relay", "sim")
MODE_LABELS = {
    "direct": "Direct (Ethernet)",
    "relay": "Via udp_relay.py (Mac)",
    "sim": "Simulation",
}
DEFAULT_ENDPOINTS = {
    "direct": Endpoints("192.168.10.1", 14550, "192.168.10.2", 14551),
    "relay": Endpoints("127.0.0.1", 14600, "127.0.0.1", 14601),
    "sim": Endpoints("127.0.0.1", 14550, "127.0.0.1", 14551),
}


class LinkError(Exception):
    """Opening the link failed; the message says what to do about it."""


def bind_help(endpoints: Endpoints, exc: OSError) -> str:
    where = f"{endpoints.local_ip}:{endpoints.local_port}"
    if exc.errno in (errno.EADDRNOTAVAIL, 10049) or getattr(exc, "winerror", None) == 10049:
        return (f"Can't listen on {where}: no network adapter on this computer has the IP "
                f"{endpoints.local_ip}. Set the Ethernet adapter connected to the board to a "
                "static IP of 192.168.10.1, netmask 255.255.255.0 (or use relay/simulation).")
    if exc.errno in (errno.EADDRINUSE, 10048) or getattr(exc, "winerror", None) == 10048:
        return (f"Can't listen on {where}: the port is already in use. Close other ground "
                "station tools (udp_relay.py, mavlink_servo.py, QGroundControl) and retry.")
    return f"Can't listen on {where}: {exc}"


class MavlinkUdpLink:
    """One UDP socket: receives the board's packets, sends ours to it."""

    def __init__(self, endpoints: Endpoints, system_id: int = GROUND_SYSTEM_ID,
                 component_id: int = GROUND_COMPONENT_ID) -> None:
        self.endpoints = endpoints
        self.mav = mavlink2.MAVLink(None, srcSystem=system_id, srcComponent=component_id)
        self.mav.robust_parsing = True
        self._sock: socket.socket | None = None
        self.bytes_sent = 0
        self.packets_received = 0
        self.send_errors = 0
        self.last_send_error = ""

    # -------------------------------------------------------------- open
    def open(self) -> None:
        if self._sock is not None:
            return
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            sock.bind((self.endpoints.local_ip, self.endpoints.local_port))
        except OSError as exc:
            sock.close()
            raise LinkError(bind_help(self.endpoints, exc)) from exc
        sock.setblocking(False)
        self._sock = sock

    def close(self) -> None:
        if self._sock is not None:
            self._sock.close()
            self._sock = None

    @property
    def is_open(self) -> bool:
        return self._sock is not None

    # -------------------------------------------------------------- send
    def _send_message(self, msg) -> bool:
        if self._sock is None:
            return False
        data = msg.pack(self.mav)
        try:
            self._sock.sendto(data, (self.endpoints.remote_ip, self.endpoints.remote_port))
        except OSError as exc:            # e.g. no route to 192.168.10.2 (cable unplugged)
            self.send_errors += 1
            self.last_send_error = str(exc)
            return False
        self.bytes_sent += len(data)
        return True

    def send_heartbeat(self) -> bool:
        return self._send_message(self.mav.heartbeat_encode(
            mavlink2.MAV_TYPE_GCS, mavlink2.MAV_AUTOPILOT_INVALID, 0, 0,
            mavlink2.MAV_STATE_ACTIVE))

    def send_set_servo(self, servo: int, pulse_us: int, confirmation: int = 0) -> bool:
        return self._send_message(self.mav.command_long_encode(
            BOARD_SYSTEM_ID, BOARD_COMPONENT_ID, mavlink2.MAV_CMD_DO_SET_SERVO,
            confirmation, float(servo), float(pulse_us), 0, 0, 0, 0, 0))

    def send_daq_control(self, request_id: int, action: int) -> bool:
        return self._send_message(self.mav.daq_control_encode(
            request_id, BOARD_SYSTEM_ID, BOARD_COMPONENT_ID, action))

    def send_relay_control(self, token: int, duration_ms: int) -> bool:
        """duration_ms 1-60000 turns the relay on (needs the board's next_token); 0 turns it off."""
        return self._send_message(self.mav.gse_relay_control_encode(
            token, duration_ms, BOARD_SYSTEM_ID, BOARD_COMPONENT_ID))

    # ----------------------------------------------------------- receive
    def poll(self, max_datagrams: int = 200) -> list:
        """Every MAVLink message received since the last call."""
        messages = []
        if self._sock is None:
            return messages
        for _ in range(max_datagrams):
            try:
                data, (ip, _port) = self._sock.recvfrom(4096)
            except (BlockingIOError, InterruptedError):
                break
            except ConnectionResetError:
                # Windows reports an ICMP "port unreachable" from an earlier
                # send on the next receive; nothing to read, keep going.
                continue
            except OSError:
                break
            if ip != self.endpoints.remote_ip:
                continue                    # torq filters by address too
            self.packets_received += 1
            for msg in self.mav.parse_buffer(data) or []:
                if msg.get_type() != "BAD_DATA":
                    messages.append(msg)
        return messages
