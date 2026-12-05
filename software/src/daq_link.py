"""Serial link to the DAQ's command UART, through a USB-to-UART adapter.

On torq's daq_connection branch the DAQ takes requests on USART3 (PB10 TX /
PB11 RX, header J4: 1 GND, 2 RX, 3 TX, 4 3.3 V), 115200 8N1, 3.3 V logic, and
sends its ``heartbeat`` line there once a second. The ground board does not
relay any of this yet, so the laptop talks to the DAQ directly:

    adapter TX -> J4 pin 2 (DAQ RX, PB11)
    adapter RX -> J4 pin 3 (DAQ TX, PB10)
    adapter GND -> J4 pin 1; leave J4 pin 4 (3.3 V) unconnected

``DaqLink`` splits what arrives into lines (same 128-byte limit as the
firmware) and sorts them into heartbeats, protocol replies and anything else.
No Qt: the window polls ``poll()`` from a timer.
"""
from __future__ import annotations

from dataclasses import dataclass

import daq_protocol as proto

BAUD_RATE = 115200
SIM_PORT = "sim://daq"


class DaqLinkError(Exception):
    """Opening the port failed; the message says what to do about it."""


@dataclass(frozen=True)
class PortInfo:
    device: str
    description: str

    def label(self) -> str:
        if not self.description or self.description in ("n/a", self.device):
            return self.device
        return f"{self.device} - {self.description}"


def list_ports() -> list[PortInfo]:
    """Serial ports on this computer (empty if pyserial is missing)."""
    try:
        from serial.tools import list_ports as lp
    except ImportError:
        return []
    return sorted((PortInfo(p.device, p.description or "") for p in lp.comports()),
                  key=lambda p: p.device)


def open_serial(device: str):
    try:
        import serial
    except ImportError as exc:
        raise DaqLinkError("pyserial is not installed: python -m pip install -r requirements.txt") from exc
    try:
        return serial.Serial(device, BAUD_RATE, bytesize=8, parity="N", stopbits=1,
                             timeout=0, write_timeout=0.5)
    except (OSError, ValueError) as exc:
        raise DaqLinkError(f"Can't open {device}: {exc}. Check that the adapter is plugged in "
                           "and that no other program (serial monitor, PuTTY) has the port open.") from exc


@dataclass(frozen=True)
class Event:
    kind: str                       # "heartbeat" | "reply" | "request" | "text" | "invalid"
    message: proto.Message | None = None
    text: str = ""


class DaqLink:
    """A byte port (pyserial ``Serial`` or the simulator) plus line framing."""

    def __init__(self, port, name: str) -> None:
        self.port = port
        self.name = name
        self.lines_received = 0
        self.lines_sent = 0
        self.discarded = 0
        self.last_error = ""
        self._buffer = bytearray()
        self._discard = False

    @property
    def is_open(self) -> bool:
        return self.port is not None

    def close(self) -> None:
        if self.port is not None:
            try:
                self.port.close()
            except OSError:
                pass
            self.port = None

    def send(self, message: proto.Message) -> bool:
        return self.send_raw(proto.encode(message))

    def send_raw(self, line: bytes) -> bool:
        """Write one line as is (the terminal); it should end in LF."""
        if self.port is None:
            return False
        try:
            self.port.write(line)
        except OSError as exc:             # serial.SerialException is an OSError
            self.last_error = str(exc)
            return False
        self.lines_sent += 1
        return True

    def poll(self) -> list[Event]:
        """Every complete line received since the last call.

        Raises OSError if the port has gone away (adapter unplugged).
        """
        if self.port is None:
            return []
        data = self.port.read(4096)
        events = []
        for byte in data:
            if self._discard:
                if byte == 0x0A:
                    self._discard = False
                continue
            if len(self._buffer) == proto.MAX_FRAME - 1:
                self._buffer.clear()          # too long: drop through the next LF
                self._discard = byte != 0x0A
                self.discarded += 1
                continue
            self._buffer.append(byte)
            if byte == 0x0A:
                events.append(self._classify(bytes(self._buffer)))
                self._buffer.clear()
        return events

    def _classify(self, frame: bytes) -> Event:
        self.lines_received += 1
        text = frame.decode("ascii", errors="replace").rstrip("\r\n")
        if proto.is_heartbeat(frame):
            return Event("heartbeat", text=text)
        message = proto.decode(frame)
        if message is None:
            return Event("invalid" if "," in text else "text", text=text)
        if message.type is proto.MessageType.REQUEST:
            return Event("request", message, text)     # an echo or another sender
        return Event("reply", message, text)
