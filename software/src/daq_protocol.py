"""The DAQ's plain-text request/reply protocol (torq branch daq_connection).

A Python copy of shared/protocols/src/demo_protocol.cpp. One message per line:

    <request_id>,<TYPE>,<RESULT>[,<COMMAND>]\\n

    request id  unsigned 32-bit decimal, no sign or spaces
    TYPE        REQUEST | ACCEPTED | COMPLETED | FAILED | REJECTED
    RESULT      NONE | SUCCESS | INVALID_REQUEST | INVALID_STATE | INTERNAL_ERROR
    COMMAND     START_LOGGING | STOP_LOGGING | EJECT_SD   (requests only)

Allowed TYPE/RESULT pairs: REQUEST and ACCEPTED with NONE, COMPLETED with
SUCCESS, FAILED with INTERNAL_ERROR, REJECTED with INVALID_REQUEST or
INVALID_STATE. Frames are shorter than 128 bytes including the terminator.

The DAQ also sends a bare ``heartbeat`` line once a second on the same UART.
No Qt, no I/O.
"""
from __future__ import annotations

import enum
from dataclasses import dataclass

MAX_FRAME = 128                  # bytes, including the line terminator
MAX_REQUEST_ID = 0xFFFFFFFF
HEARTBEAT_LINE = "heartbeat"


class MessageType(enum.Enum):
    REQUEST = "REQUEST"
    ACCEPTED = "ACCEPTED"
    COMPLETED = "COMPLETED"
    FAILED = "FAILED"
    REJECTED = "REJECTED"


class Result(enum.Enum):
    NONE = "NONE"
    SUCCESS = "SUCCESS"
    INVALID_REQUEST = "INVALID_REQUEST"
    INVALID_STATE = "INVALID_STATE"
    INTERNAL_ERROR = "INTERNAL_ERROR"


class Command(enum.Enum):
    START_LOGGING = "START_LOGGING"
    STOP_LOGGING = "STOP_LOGGING"
    EJECT_SD = "EJECT_SD"


VALID_RESULTS = {
    MessageType.REQUEST: {Result.NONE},
    MessageType.ACCEPTED: {Result.NONE},
    MessageType.COMPLETED: {Result.SUCCESS},
    MessageType.FAILED: {Result.INTERNAL_ERROR},
    MessageType.REJECTED: {Result.INVALID_REQUEST, Result.INVALID_STATE},
}
FINAL_TYPES = {MessageType.COMPLETED, MessageType.FAILED, MessageType.REJECTED}


@dataclass(frozen=True)
class Message:
    request_id: int
    type: MessageType
    result: Result = Result.NONE
    command: Command | None = None


class ProtocolError(ValueError):
    """The message can't be encoded."""


def request(request_id: int, command: Command) -> Message:
    return Message(request_id, MessageType.REQUEST, Result.NONE, command)


def encode(message: Message) -> bytes:
    """The line for a message, LF-terminated, as the firmware's encode() writes it."""
    if not 0 <= message.request_id <= MAX_REQUEST_ID:
        raise ProtocolError(f"request id {message.request_id} is not a 32-bit unsigned value")
    if message.result not in VALID_RESULTS[message.type]:
        raise ProtocolError(f"{message.type.value} can't carry {message.result.value}")
    if message.command is not None and message.type is not MessageType.REQUEST:
        raise ProtocolError("only requests carry a command")
    fields = [str(message.request_id), message.type.value, message.result.value]
    if message.command is not None:
        fields.append(message.command.value)
    line = (",".join(fields) + "\n").encode("ascii")
    if len(line) >= MAX_FRAME:
        raise ProtocolError("message too long")
    return line


def decode(frame: bytes | str) -> Message | None:
    """The message in one complete frame, or None if the firmware would reject it."""
    if isinstance(frame, str):
        frame = frame.encode("latin-1", errors="replace")
    if not frame or len(frame) >= MAX_FRAME:
        return None
    if frame.endswith(b"\n"):                 # one optional LF or CRLF
        frame = frame[:-1]
        if frame.endswith(b"\r"):
            frame = frame[:-1]
    try:
        text = frame.decode("ascii")
    except UnicodeDecodeError:
        return None
    fields = text.split(",")
    if len(fields) not in (3, 4) or any(not f for f in fields):
        return None
    id_text, type_text, result_text = fields[:3]
    if not all("0" <= c <= "9" for c in id_text):
        return None
    request_id = int(id_text)
    if request_id > MAX_REQUEST_ID:
        return None
    try:
        kind = MessageType(type_text)
        result = Result(result_text)
    except ValueError:
        return None
    if result not in VALID_RESULTS[kind]:
        return None
    command = None
    if len(fields) == 4:
        if kind is not MessageType.REQUEST:
            return None
        try:
            command = Command(fields[3])
        except ValueError:
            return None
    return Message(request_id, kind, result, command)


def is_heartbeat(frame: bytes) -> bool:
    return frame.rstrip(b"\r\n") == HEARTBEAT_LINE.encode()
