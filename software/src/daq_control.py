"""DAQ start / stop / eject through the GSE board (MAVLink DAQ_CONTROL).

The laptop sends DAQ_CONTROL to the GSE board, which turns it into the DAQ's
UART request and reports progress with DAQ_CONTROL_ACK (protocols/gse.xml,
apps/gse/src/daq/control.cpp, doc/ground-daq-controls.md):

  QUEUED     the GSE sent the UART request; the DAQ has not answered yet
  ACCEPTED   the DAQ accepted it; not finished
  COMPLETED  finished, result SUCCESS - the only stage that confirms it
  FAILED     result INTERNAL_ERROR
  REJECTED   INVALID_REQUEST (same id reused for another action),
             INVALID_STATE (not allowed now / another request pending) or
             INTERNAL_ERROR (the GSE could not reach the DAQ's UART)
  TIMEOUT    no final reply from the DAQ for 30 s; the outcome is unknown and
             the request stays pending on the GSE

Rules followed here, from Jacob's doc:
  * one request at a time;
  * no automatic resending: "Retry" sends the same id and action again, which
    the GSE answers with the current stage (and resends the UART line if the
    DAQ hasn't finished) or replays the final result;
  * a disconnect while waiting leaves the outcome unknown.

Request ids come from a persisted counter starting at the current Unix time
(``next_request_id``), so they don't repeat across app restarts.

No Qt, no I/O: sending goes through a callback, time through a clock.
"""
from __future__ import annotations

import time
from dataclasses import dataclass
from enum import IntEnum
from typing import Callable

import gse_mavlink as mav


class Action(IntEnum):
    START = mav.DAQ_CONTROL_ACTION_START
    STOP = mav.DAQ_CONTROL_ACTION_STOP
    EJECT = mav.DAQ_CONTROL_ACTION_EJECT


class Stage(IntEnum):
    QUEUED = mav.DAQ_CONTROL_STAGE_QUEUED
    ACCEPTED = mav.DAQ_CONTROL_STAGE_ACCEPTED
    COMPLETED = mav.DAQ_CONTROL_STAGE_COMPLETED
    FAILED = mav.DAQ_CONTROL_STAGE_FAILED
    REJECTED = mav.DAQ_CONTROL_STAGE_REJECTED
    TIMEOUT = mav.DAQ_CONTROL_STAGE_TIMEOUT


class Result(IntEnum):
    NONE = mav.DAQ_CONTROL_RESULT_NONE
    SUCCESS = mav.DAQ_CONTROL_RESULT_SUCCESS
    INVALID_REQUEST = mav.DAQ_CONTROL_RESULT_INVALID_REQUEST
    INVALID_STATE = mav.DAQ_CONTROL_RESULT_INVALID_STATE
    INTERNAL_ERROR = mav.DAQ_CONTROL_RESULT_INTERNAL_ERROR


FINAL_STAGES = (Stage.COMPLETED, Stage.FAILED, Stage.REJECTED)
VALID_RESULTS = {                     # the stage/result pairs the GSE can send
    Stage.QUEUED: {Result.NONE},
    Stage.ACCEPTED: {Result.NONE},
    Stage.COMPLETED: {Result.SUCCESS},
    Stage.FAILED: {Result.INTERNAL_ERROR},
    Stage.REJECTED: {Result.INVALID_REQUEST, Result.INVALID_STATE, Result.INTERNAL_ERROR},
    Stage.TIMEOUT: {Result.NONE},
}
NO_REPLY_HINT_S = 3.0                 # no DAQ_CONTROL_ACK at all after this: suggest Retry

ACTION_LABELS = {Action.START: "Start logging", Action.STOP: "Stop logging", Action.EJECT: "Eject SD"}
CONFIRMED_STATE = {                   # what a COMPLETED,SUCCESS confirms
    Action.START: "LOGGING",
    Action.STOP: "IDLE (logging stopped, card still mounted)",
    Action.EJECT: "SD EJECTED - safe to remove the card",
}


def next_request_id(last_used: int, now_s: float | None = None) -> int:
    """A fresh id: after ``last_used`` and not below the current Unix time."""
    now_s = time.time() if now_s is None else now_s
    candidate = max(last_used + 1, int(now_s))
    return candidate if candidate <= 0xFFFFFFFF else 1


@dataclass
class Pending:
    request_id: int
    action: Action
    first_sent: float
    last_sent: float
    sends: int = 1
    stage: Stage | None = None        # latest non-final stage reported
    stage_at: float | None = None
    replies: int = 0


@dataclass
class Outcome:
    request_id: int
    action: Action
    stage: Stage | None               # None: unknown (disconnected while waiting)
    result: Result
    seconds: float
    sends: int


@dataclass
class DaqStats:
    requests: int = 0
    transmissions: int = 0
    acks: int = 0
    ignored: int = 0                  # ACKs for another request, or malformed

    @property
    def retries(self) -> int:
        return self.transmissions - self.requests


class DaqControl:
    def __init__(self, send: Callable[[int, int], bool], new_id: Callable[[], int],
                 clock: Callable[[], float] = time.monotonic,
                 log: Callable[[str], None] = lambda _m: None) -> None:
        self.send = send                  # (request_id, action) -> sent?
        self.new_id = new_id
        self.clock = clock
        self.log = log
        self.pending: Pending | None = None
        self.last: Outcome | None = None
        self.confirmed_state: str | None = None
        self.confirmed_at: float | None = None
        self.stats = DaqStats()

    @property
    def busy(self) -> bool:
        return self.pending is not None

    def request(self, action: Action) -> Pending | None:
        """Send a new request; None if one is still pending."""
        if self.pending is not None:
            return None
        now = self.clock()
        p = Pending(self.new_id(), Action(action), now, now)
        self.pending = p
        self.stats.requests += 1
        self.stats.transmissions += 1
        ok = self.send(p.request_id, int(p.action))
        self.log(f"DAQ request #{p.request_id} {p.action.name} sent"
                 + ("" if ok else " - send failed"))
        return p

    def retry(self) -> bool:
        """Send the pending request again, same id and action."""
        p = self.pending
        if p is None:
            return False
        p.last_sent = self.clock()
        p.sends += 1
        self.stats.transmissions += 1
        ok = self.send(p.request_id, int(p.action))
        self.log(f"DAQ request #{p.request_id} {p.action.name}: retry (send {p.sends})"
                 + ("" if ok else " - send failed"))
        return ok

    def drop(self, reason: str) -> None:
        """Stop tracking the pending request: its outcome is unknown."""
        p = self.pending
        if p is None:
            return
        self.pending = None
        self.last = Outcome(p.request_id, p.action, None, Result.NONE,
                            self.clock() - p.first_sent, p.sends)
        self.log(f"DAQ request #{p.request_id} {p.action.name}: outcome unknown ({reason})")

    def handle_ack(self, request_id: int, action: int, stage: int, result: int) -> None:
        """A DAQ_CONTROL_ACK addressed to us (the caller checks source and target)."""
        self.stats.acks += 1
        p = self.pending
        try:
            stage, result, action = Stage(stage), Result(result), Action(action)
        except ValueError:
            self.stats.ignored += 1
            self.log(f"DAQ ACK ignored: unknown stage/result/action ({stage}, {result}, {action})")
            return
        if result not in VALID_RESULTS[stage]:
            self.stats.ignored += 1
            self.log(f"DAQ ACK ignored: {stage.name} with result {result.name} is not a valid pair")
            return
        if p is None or request_id != p.request_id or action != p.action:
            self.stats.ignored += 1             # an old request, or a replay after we gave up
            return
        now = self.clock()
        p.replies += 1
        if stage not in FINAL_STAGES:
            if stage != p.stage:
                waited = now - p.first_sent
                self.log(f"DAQ request #{p.request_id} {p.action.name}: {stage.name} "
                         f"after {waited:.2f} s"
                         + (" - no final reply from the DAQ for 30 s; outcome unknown, "
                            "press Retry" if stage is Stage.TIMEOUT else ""))
            p.stage, p.stage_at = stage, now
            return
        self.pending = None
        self.last = Outcome(p.request_id, p.action, stage, result, now - p.first_sent, p.sends)
        if stage is Stage.COMPLETED:
            self.confirmed_state, self.confirmed_at = CONFIRMED_STATE[p.action], now
        elif stage is Stage.FAILED:
            self.confirmed_state = "ERROR - an operation failed; the DAQ refuses requests until reset"
            self.confirmed_at = now
        self.log(f"DAQ request #{p.request_id} {p.action.name}: {stage.name},{result.name} "
                 f"after {now - p.first_sent:.2f} s ({p.sends} sent)")


def describe_outcome(o: Outcome) -> tuple[str, str]:
    """(text, level) for the last finished request; level is ok / bad / none."""
    label = ACTION_LABELS[o.action]
    if o.stage is None:
        return f"{label}: outcome unknown - disconnected while waiting", "bad"
    if o.stage is Stage.COMPLETED:
        return f"{label}: COMPLETED in {o.seconds:.2f} s", "ok"
    if o.stage is Stage.FAILED:
        return f"{label}: FAILED (INTERNAL_ERROR) - check the DAQ's USB console", "bad"
    if o.result is Result.INVALID_STATE:
        return (f"{label}: REJECTED (INVALID_STATE) - not allowed in the DAQ's current "
                "state, or another request is still pending on the GSE"), "bad"
    if o.result is Result.INTERNAL_ERROR:
        return f"{label}: REJECTED (INTERNAL_ERROR) - the GSE could not send it to the DAQ", "bad"
    return f"{label}: REJECTED ({o.result.name})", "bad"


def describe_pending(p: Pending, now: float) -> str:
    label = f"{ACTION_LABELS[p.action]} (#{p.request_id})"
    waited = now - p.first_sent
    sends = f", {p.sends} sent" if p.sends > 1 else ""
    if p.stage is None:
        hint = (" - no reply from the GSE yet; press Retry if it doesn't come"
                if now - p.last_sent > NO_REPLY_HINT_S else "")
        return f"{label}: sent, waiting for the GSE - {waited:.1f} s{sends}{hint}"
    if p.stage is Stage.QUEUED:
        return f"{label}: QUEUED - the GSE sent it to the DAQ, waiting for its answer - {waited:.1f} s{sends}"
    if p.stage is Stage.ACCEPTED:
        return f"{label}: ACCEPTED by the DAQ, waiting for COMPLETED - {waited:.1f} s{sends}"
    return (f"{label}: TIMEOUT - no final reply from the DAQ for 30 s, outcome unknown. "
            f"Press Retry (same request) - {waited:.1f} s{sends}")
