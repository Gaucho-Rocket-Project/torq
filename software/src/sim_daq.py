"""--sim: a stand-in for the DAQ's command UART, with no serial hardware.

``SimDaqPort`` looks like a pyserial port (``read``, ``write``, ``close``) and
behaves like apps/daq/src/app/fsm_uart.cpp + the DAQ state machine on torq's
daq_connection branch:
  * ``heartbeat\\r\\n`` once a second;
  * requests decoded with the same rules (daq_protocol); non-requests ignored;
  * no command -> REJECTED,INVALID_REQUEST;
  * the latest accepted id again: same command replays its latest status,
    another command -> REJECTED,INVALID_REQUEST;
  * START_LOGGING from IDLE or EJECTED, STOP_LOGGING from LOGGING, EJECT_SD
    from IDLE, LOGGING or EJECTED; otherwise, or while a request is running,
    or after a failure -> REJECTED,INVALID_STATE;
  * ACCEPTED at once, COMPLETED,SUCCESS when the state is reached (EJECT_SD
    goes through STOPPING first), or FAILED,INTERNAL_ERROR if ``fail_next``
    is set (the DAQ then stays in ERROR).
``loss`` drops that fraction of lines in each direction, to show retries.
"""
from __future__ import annotations

import random
import time

import daq_protocol as proto
from daq_protocol import Command, Message, MessageType, Result

HEARTBEAT_PERIOD_S = 1.0
START_DELAY_S = 0.3              # mount card, open session files
STOP_DELAY_S = 0.3
EJECT_DELAY_S = 1.0              # stop workers, drain and sync SD, unmount


class SimDaqPort:
    def __init__(self, loss: float = 0.0, clock=time.monotonic, seed: int | None = None) -> None:
        self.loss = loss
        self.clock = clock
        self.rng = random.Random(seed)
        self.state = "IDLE"
        self.fail_next = False
        self.error = False
        self.posted: list[Command] = []
        self.dropped = 0
        self._out = bytearray()
        self._in = bytearray()
        self._closed = False
        self._next_heartbeat = clock()
        self._request: Message | None = None      # latest accepted request
        self._response: Message | None = None
        self._pending = False
        self._done_at = 0.0
        self._target = ""

    # ------------------------------------------------------- pyserial-like
    def write(self, data: bytes) -> int:
        if self._closed:
            raise OSError("port closed")
        self._in += data
        self._run()
        return len(data)

    def read(self, size: int = 1) -> bytes:
        if self._closed:
            raise OSError("port closed")
        self._run()
        data = bytes(self._out[:size])
        del self._out[:size]
        return data

    def close(self) -> None:
        self._closed = True

    # ----------------------------------------------------------- DAQ side
    def _reply(self, message: Message) -> None:
        self._emit(proto.encode(message))

    def _emit(self, line: bytes) -> None:
        if self.loss and self.rng.random() < self.loss:
            self.dropped += 1
            return
        self._out += line

    def _run(self) -> None:
        now = self.clock()
        while b"\n" in self._in:
            line, _, rest = bytes(self._in).partition(b"\n")
            self._in = bytearray(rest)
            if self.loss and self.rng.random() < self.loss:
                self.dropped += 1
                continue
            message = proto.decode(line + b"\n")
            if message is not None:
                self._handle(message, now)
        if self._pending and now >= self._done_at:
            self._finish()
        if now >= self._next_heartbeat:
            self._emit(b"heartbeat\r\n")
            self._next_heartbeat = now + HEARTBEAT_PERIOD_S

    def _handle(self, message: Message, now: float) -> None:
        if message.type is not MessageType.REQUEST:
            return
        rid = message.request_id
        if message.command is None:
            self._reply(Message(rid, MessageType.REJECTED, Result.INVALID_REQUEST))
            return
        if self._request is not None and rid == self._request.request_id:
            if message.command is self._request.command:
                self._reply(self._response)
            else:
                self._reply(Message(rid, MessageType.REJECTED, Result.INVALID_REQUEST))
            return
        idle = self.state in ("IDLE", "EJECTED")
        allowed = {
            Command.START_LOGGING: idle,
            Command.STOP_LOGGING: self.state == "LOGGING",
            Command.EJECT_SD: idle or self.state == "LOGGING",
        }[message.command]
        if self._pending or not allowed or self.error:
            self._reply(Message(rid, MessageType.REJECTED, Result.INVALID_STATE))
            return
        self.posted.append(message.command)
        self._request = message
        self._response = Message(rid, MessageType.ACCEPTED)
        self._pending = True
        if message.command is Command.START_LOGGING:
            self._target, delay = "LOGGING", START_DELAY_S
        elif message.command is Command.STOP_LOGGING:
            self._target, delay = "IDLE", STOP_DELAY_S
            self.state = "STOPPING"
        else:
            self._target, delay = "EJECTED", EJECT_DELAY_S
            self.state = "STOPPING"
        self._done_at = now + delay
        self._reply(self._response)

    def _finish(self) -> None:
        rid = self._request.request_id
        self._pending = False
        if self.fail_next:
            self.fail_next = False
            self.error = True
            self.state = "ERROR"
            self._response = Message(rid, MessageType.FAILED, Result.INTERNAL_ERROR)
        else:
            self.state = self._target
            self._response = Message(rid, MessageType.COMPLETED, Result.SUCCESS)
        self._reply(self._response)
