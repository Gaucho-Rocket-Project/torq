"""IGN: the GSE board's timed relay output (PG12 / D7 / CN10 pin 2).

Protocol (protocols/gse.xml, apps/gse/include/control/relay_state.hpp,
doc/relay-control.md):

  GSE_RELAY_CONTROL  laptop -> board: token, duration_ms
      duration_ms 1-60000  ON for that long. ``token`` must be the board's
                           current next_token; each ON uses it up.
      duration_ms 0        OFF now, whatever the token. It also uses up the
                           token, so an ON still on its way is refused.
  GSE_RELAY_STATUS   board -> laptop, after every command and once a second:
      next_token, request_token (token of the last command received),
      remaining_ms, state OFF / ON / FAULT, result (MAV_RESULT of the last
      command: ACCEPTED, TEMPORARILY_REJECTED = already ON, DENIED = stale
      token or too long, FAILED = GPIO error).

The board turns the output off itself when the time is up, even with no
network. It reports the commanded GPIO, not the relay contacts.

The app side, following the doc and gse-simple:
  * IGN needs ARM first; ARM clears after one IGN (and on disconnect);
  * IGN is only possible with a fresh status that says OFF and a fresh board
    heartbeat; with a stale or missing status the state is "unknown", never
    assumed OFF;
  * an ON is never resent: a missing reply is shown as unknown;
  * "Turn off now" works whenever the link is open.

No Qt, no I/O.
"""
from __future__ import annotations

import time
from dataclasses import dataclass
from enum import IntEnum
from typing import Callable

import gse_mavlink as mav

RELAY_MIN_MS = 1
RELAY_MAX_MS = 60000
DEFAULT_DURATION_MS = 1000
STATUS_TIMEOUT_S = 3.0           # the board sends a status once a second
REPLY_TIMEOUT_S = 2.0            # a command's own status reply comes back in milliseconds


class Output(IntEnum):
    OFF = mav.RELAY_OUTPUT_STATE_OFF
    ON = mav.RELAY_OUTPUT_STATE_ON
    FAULT = mav.RELAY_OUTPUT_STATE_FAULT


RESULT_TEXT = {
    mav.MAV_RESULT_ACCEPTED: "ACCEPTED",
    mav.MAV_RESULT_TEMPORARILY_REJECTED: "REFUSED - the output is already ON (an ON never extends a pulse)",
    mav.MAV_RESULT_DENIED: "DENIED - stale token or duration over 60000 ms",
    mav.MAV_RESULT_FAILED: "FAILED - the board could not drive the GPIO",
}


def result_text(result: int) -> str:
    return RESULT_TEXT.get(result, f"result {result}")


@dataclass
class RelayStatus:
    next_token: int
    request_token: int
    remaining_ms: int
    state: int
    result: int
    received_at: float


@dataclass
class RelayCommand:
    token: int
    duration_ms: int                 # 0 = OFF
    sent_at: float

    @property
    def name(self) -> str:
        return "OFF" if self.duration_ms == 0 else f"ON for {self.duration_ms} ms"


class RelayControl:
    def __init__(self, send: Callable[[int, int], bool],
                 clock: Callable[[], float] = time.monotonic,
                 log: Callable[[str], None] = lambda _m: None) -> None:
        self.send = send             # (token, duration_ms) -> sent?
        self.clock = clock
        self.log = log
        self.status: RelayStatus | None = None
        self.armed = False
        self.pending: RelayCommand | None = None
        self.last_reply: tuple[str, str] | None = None      # (text, level)
        self.statuses = 0
        self.fired = 0

    # ---------------------------------------------------------------- state
    def status_fresh(self, now: float | None = None) -> bool:
        now = self.clock() if now is None else now
        return self.status is not None and now - self.status.received_at <= STATUS_TIMEOUT_S

    def known_state(self, now: float | None = None) -> Output | None:
        """The board's reported output, or None if unknown (no status or stale)."""
        if not self.status_fresh(now):
            return None
        try:
            return Output(self.status.state)
        except ValueError:
            return None

    def remaining_ms(self, now: float | None = None) -> int:
        """Estimated time left on an ON, from the last status."""
        now = self.clock() if now is None else now
        if self.known_state(now) is not Output.ON:
            return 0
        return max(0, int(self.status.remaining_ms - (now - self.status.received_at) * 1000))

    def can_fire(self, board_ok: bool, now: float | None = None) -> bool:
        return (board_ok and self.armed and self.pending is None
                and self.known_state(now) is Output.OFF)

    def fire_blocker(self, board_ok: bool, now: float | None = None) -> str:
        """Why IGN is not available, or "" if it is."""
        if not board_ok:
            return "no fresh board heartbeat"
        state = self.known_state(now)
        if state is None:
            return "relay state unknown (no fresh GSE_RELAY_STATUS)"
        if state is not Output.OFF:
            return f"relay is {state.name}"
        if self.pending is not None:
            return f"waiting for the reply to {self.pending.name}"
        if not self.armed:
            return "not armed"
        return ""

    # ------------------------------------------------------------- commands
    def arm(self) -> None:
        if not self.armed:
            self.armed = True
            self.log("IGN ARMED")

    def disarm(self, reason: str = "") -> None:
        if self.armed:
            self.armed = False
            self.log("IGN disarmed" + (f" ({reason})" if reason else ""))

    def fire(self, duration_ms: int, board_ok: bool) -> bool:
        """IGN: one ON with the board's current token. Never resent."""
        now = self.clock()
        blocker = self.fire_blocker(board_ok, now)
        if blocker:
            self.log(f"IGN not sent: {blocker}")
            return False
        if not RELAY_MIN_MS <= duration_ms <= RELAY_MAX_MS:
            self.log(f"IGN not sent: duration must be {RELAY_MIN_MS}-{RELAY_MAX_MS} ms")
            return False
        token = self.status.next_token
        self.armed = False                       # ARM is good for one IGN
        self.fired += 1
        self.log(f"IGN: sending ON for {duration_ms} ms (token {token}) - disarmed")
        return self._send(RelayCommand(token, duration_ms, now))

    def off(self) -> bool:
        """Turn off now. Always allowed while the link is open."""
        token = self.status.next_token if self.status is not None else 0
        self.armed = False
        self.log("IGN: sending OFF")
        return self._send(RelayCommand(token, 0, self.clock()))

    def _send(self, command: RelayCommand) -> bool:
        self.pending = command                   # set first: the reply may come at once
        self.last_reply = None
        if self.send(command.token, command.duration_ms):
            return True
        if self.pending is command:
            self.pending = None
        self.last_reply = (f"{command.name}: send failed - nothing went out", "bad")
        self.log(f"IGN {command.name}: send failed")
        return False

    def cancel(self, reason: str) -> None:
        """Link closed: forget the arm and any reply still awaited."""
        self.disarm(reason)
        if self.pending is not None:
            self.last_reply = (f"{self.pending.name}: no reply ({reason}) - outcome unknown", "bad")
            self.pending = None
        self.status = None

    # ---------------------------------------------------------------- input
    def handle_status(self, next_token: int, request_token: int, remaining_ms: int,
                      state: int, result: int) -> None:
        now = self.clock()
        previous = self.known_state(now)
        self.status = RelayStatus(next_token, request_token, remaining_ms, state, result, now)
        self.statuses += 1
        p = self.pending
        if p is not None and request_token == p.token:
            self.pending = None
            rtt = (now - p.sent_at) * 1000
            level = "ok" if result == mav.MAV_RESULT_ACCEPTED else "bad"
            if p.duration_ms and result == mav.MAV_RESULT_ACCEPTED:
                text = f"IGN ON for {p.duration_ms} ms: ACCEPTED in {rtt:.0f} ms"
            else:
                text = f"{p.name}: {result_text(result)} ({rtt:.0f} ms)"
            self.last_reply = (text, level)
            self.log(text)
        current = self.known_state(now)
        if current is not previous and previous is not None and current is not None:
            self.log(f"IGN relay output {current.name}")
        if current is Output.FAULT and previous is not Output.FAULT:
            self.log("IGN relay FAULT: the board could not set the GPIO - physical state unknown")

    def tick(self) -> None:
        p = self.pending
        if p is not None and self.clock() - p.sent_at > REPLY_TIMEOUT_S:
            self.pending = None
            text = (f"{p.name}: no reply from the board - outcome unknown. "
                    + ("Not resent; check the relay state before trying again."
                       if p.duration_ms else "Press Turn off now again if needed."))
            self.last_reply = (text, "bad")
            self.log(text)


def describe_state(rc: RelayControl, now: float | None = None) -> tuple[str, str]:
    """(text, level) for the relay output; level ok / pending / bad / none."""
    now = rc.clock() if now is None else now
    if rc.status is None:
        return "UNKNOWN - no relay status from the board yet", "none"
    state = rc.known_state(now)
    if state is None:
        age = now - rc.status.received_at
        return f"UNKNOWN - last status {age:.0f} s ago (not assumed OFF)", "bad"
    if state is Output.ON:
        return f"ON - {rc.remaining_ms(now) / 1000:.1f} s left", "bad"
    if state is Output.FAULT:
        return "FAULT - GPIO error, physical state unknown", "bad"
    return "OFF", "ok"
