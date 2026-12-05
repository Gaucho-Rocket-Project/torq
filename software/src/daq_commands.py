"""DAQ requests: one at a time, resent until the DAQ gives a final answer.

What the DAQ firmware does (apps/daq/src/app/fsm_uart.cpp on daq_connection):
  * a new request id is checked against the DAQ state and answered
    ACCEPTED (event queued) or REJECTED; FAILED if the event can't be queued;
  * when the state machine reaches the target state it sends COMPLETED,SUCCESS
    (FAILED,INTERNAL_ERROR if the operation broke);
  * the same id and command again replays the latest status without running
    the command twice, so resending is safe; only the latest accepted request
    is remembered;
  * while one request is running, any other id gets REJECTED,INVALID_STATE.

So the app sends one request and resends that same line every retry interval
until a final reply (COMPLETED, FAILED or REJECTED) arrives. Resending after
ACCEPTED asks for the status again, which covers a lost COMPLETED. "Stop
waiting" gives up on the request on the app side only.

Request ids must not repeat a request the DAQ still remembers, even after the
app restarts, so the window gives ids from a persisted counter that starts
at the current Unix time (``next_request_id``).

No Qt, no I/O: sending goes through a callback, time through a clock.
"""
from __future__ import annotations

import time
from dataclasses import dataclass
from typing import Callable

from daq_protocol import FINAL_TYPES, Command, Message, MessageType, Result, request

DEFAULT_RETRY_INTERVAL_S = 0.5

COMMAND_LABELS = {
    Command.START_LOGGING: "Start logging",
    Command.STOP_LOGGING: "Stop logging",
    Command.EJECT_SD: "Eject SD",
}
# The DAQ state a COMPLETED,SUCCESS confirms.
CONFIRMED_STATE = {
    Command.START_LOGGING: "LOGGING",
    Command.STOP_LOGGING: "IDLE",
    Command.EJECT_SD: "SD EJECTED - safe to remove the card",
}


def next_request_id(last_used: int, now_s: float | None = None) -> int:
    """A fresh id: after ``last_used`` and not below the current Unix time."""
    now_s = time.time() if now_s is None else now_s
    candidate = max(last_used + 1, int(now_s))
    return candidate if candidate <= 0xFFFFFFFF else 1


@dataclass
class Pending:
    message: Message
    first_sent: float
    last_sent: float
    sends: int = 1
    accepted_at: float | None = None


@dataclass
class Outcome:
    message: Message                 # the request
    reply: Message                   # the final reply
    seconds: float                   # first send to final reply
    sends: int


@dataclass
class DaqStats:
    requests: int = 0
    transmissions: int = 0
    replies: int = 0
    stale_replies: int = 0

    @property
    def retries(self) -> int:
        return self.transmissions - self.requests


class DaqCommander:
    def __init__(self, send: Callable[[Message], bool], new_id: Callable[[], int],
                 retry_interval_s: float = DEFAULT_RETRY_INTERVAL_S,
                 clock: Callable[[], float] = time.monotonic,
                 log: Callable[[str], None] = lambda _m: None) -> None:
        self.send = send
        self.new_id = new_id
        self.retry_interval_s = retry_interval_s
        self.clock = clock
        self.log = log
        self.pending: Pending | None = None
        self.last: Outcome | None = None
        self.confirmed_state: str | None = None     # from the last COMPLETED
        self.confirmed_at: float | None = None
        self.stats = DaqStats()

    @property
    def busy(self) -> bool:
        return self.pending is not None

    def request(self, command: Command) -> Message | None:
        """Send a new request; None if one is still waiting for its answer."""
        if self.pending is not None:
            return None
        message = request(self.new_id(), command)
        now = self.clock()
        self.pending = Pending(message, now, now)
        self.stats.requests += 1
        self.stats.transmissions += 1
        self.send(message)
        self.log(f"DAQ request #{message.request_id} {command.value} sent")
        return message

    def tick(self) -> None:
        p = self.pending
        if p is None:
            return
        now = self.clock()
        if now - p.last_sent >= self.retry_interval_s:
            p.last_sent = now
            p.sends += 1
            self.stats.transmissions += 1
            self.send(p.message)

    def abandon(self) -> None:
        p = self.pending
        if p is not None:
            self.pending = None
            self.log(f"DAQ request #{p.message.request_id} {p.message.command.value}: "
                     "stopped waiting (the DAQ may still carry it out)")

    def handle_reply(self, reply: Message) -> None:
        self.stats.replies += 1
        p = self.pending
        if p is None or reply.request_id != p.message.request_id:
            self.stats.stale_replies += 1
            return
        now = self.clock()
        name = p.message.command.value
        if reply.type is MessageType.ACCEPTED:
            if p.accepted_at is None:
                p.accepted_at = now
                self.log(f"DAQ request #{reply.request_id} {name}: ACCEPTED "
                         f"in {(now - p.first_sent) * 1000:.0f} ms")
            return
        if reply.type not in FINAL_TYPES:
            return
        self.pending = None
        self.last = Outcome(p.message, reply, now - p.first_sent, p.sends)
        if reply.type is MessageType.COMPLETED:
            self.confirmed_state = CONFIRMED_STATE[p.message.command]
            self.confirmed_at = now
        elif reply.type is MessageType.FAILED:
            self.confirmed_state = "ERROR - an operation failed; the DAQ rejects requests until reset"
            self.confirmed_at = now
        self.log(f"DAQ request #{reply.request_id} {name}: {reply.type.value},"
                 f"{reply.result.value} after {now - p.first_sent:.2f} s ({p.sends} sent)")


def describe_outcome(outcome: Outcome) -> tuple[str, str]:
    """(text, level) for the last finished request; level is ok / bad."""
    label = COMMAND_LABELS[outcome.message.command]
    reply = outcome.reply
    if reply.type is MessageType.COMPLETED:
        return f"{label}: COMPLETED in {outcome.seconds:.2f} s", "ok"
    if reply.type is MessageType.FAILED:
        return f"{label}: FAILED (INTERNAL_ERROR) - check the DAQ's USB console", "bad"
    if reply.result is Result.INVALID_STATE:
        return (f"{label}: REJECTED (INVALID_STATE) - not allowed in the DAQ's current state, "
                "or another request is still running"), "bad"
    return f"{label}: REJECTED ({reply.result.value})", "bad"


def describe_pending(p: Pending, now: float) -> str:
    label = COMMAND_LABELS[p.message.command]
    waited = now - p.first_sent
    if p.accepted_at is None:
        return f"{label} (#{p.message.request_id}): waiting for the DAQ to answer - {p.sends} sent, {waited:.1f} s"
    return f"{label} (#{p.message.request_id}): ACCEPTED, waiting for COMPLETED - {waited:.1f} s"
