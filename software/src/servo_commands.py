"""Servo commands with automatic retries, one servo command at a time.

The GSE firmware answers every MAV_CMD_DO_SET_SERVO with one COMMAND_ACK, but
the ACK does not say which servo or pulse width it is for. So, as in Jacob's
ground app (doc/servo-pins.md: "The app serializes outstanding servo
requests"), at most one servo packet is waiting for an ACK at any time, and
every ACK belongs to that packet:

* Each servo has at most one *current* command. A command for another servo
  while one is in flight is queued and sent as soon as the one in flight is
  answered or given up (oldest first). A new value for a queued servo just
  replaces the queued value.
* A new value for the servo in flight replaces its command at once: the old
  value is not resent. If a packet for the old value is still waiting for its
  ACK, the new value goes out when that ACK arrives (it is counted as stale)
  or when that packet is presumed lost.
* The command in flight is resent every ``retry_interval_s`` (MAVLink
  ``confirmation`` + 1 each time) until its ACK arrives, for at most
  ``retry_timeout_s / retry_interval_s`` sends (10 s: 20 sends at 500 ms, 40
  at 250 ms). One interval after the last send it gives up, the servo shows
  "no ACK", and the next queued servo is sent. Counting sends rather than
  time keeps the number exact when the poll timer runs late; time spent
  queued does not count.
* A packet with no ACK after ``expiry_s`` (default 60 % of the retry
  interval) is presumed lost; an ACK after that is not matched to anything.

No Qt and no sockets here: ``send`` is a callable, ``clock`` is injectable.
"""
from __future__ import annotations

import time
from collections import deque
from dataclasses import dataclass, field
from typing import Callable

SERVO_COUNT = 4
SERVO_MIN_US = 500         # what the GSE firmware accepts (servo_request.hpp)
SERVO_MAX_US = 2500
PRESETS_US = (1000, 1500, 2000)

DEFAULT_RETRY_INTERVAL_S = 0.5
EXPIRY_FRACTION = 0.6      # a send is presumed lost after 60 % of the retry interval
DEFAULT_RETRY_TIMEOUT_S = 10.0   # give up after this long's worth of sends with no ACK

# MAV_RESULT values (MAVLink common.xml)
RESULT_ACCEPTED = 0
RESULT_TEMPORARILY_REJECTED = 1
RESULT_DENIED = 2
RESULT_UNSUPPORTED = 3
RESULT_FAILED = 4
RESULT_IN_PROGRESS = 5
RESULT_NAMES = {
    RESULT_ACCEPTED: "ACCEPTED",
    RESULT_TEMPORARILY_REJECTED: "TEMPORARILY REJECTED",
    RESULT_DENIED: "DENIED",
    RESULT_UNSUPPORTED: "UNSUPPORTED",
    RESULT_FAILED: "FAILED",
    RESULT_IN_PROGRESS: "IN PROGRESS",
}

MAV_CMD_DO_SET_SERVO = 183


def result_name(result: int) -> str:
    return RESULT_NAMES.get(result, f"result {result}")


@dataclass
class ServoState:
    number: int                       # 1-based, as in MAV_CMD_DO_SET_SERVO param1
    commanded_us: int | None = None   # latest value the user sent
    pending: bool = False             # queued or in flight (no ACK matched yet)
    queued: bool = False              # waiting for another servo's command to finish
    generation: int = 0               # +1 for every new user command
    attempts: int = 0                 # transmissions of the current command
    last_sent_at: float = 0.0
    result: int | None = None         # MAV_RESULT of the matched ACK
    rtt_ms: float | None = None       # matched send -> ACK
    unsupported: bool = False         # board answered DENIED for this servo
    timed_out: bool = False           # gave up: no ACK within the retry timeout


@dataclass
class _Send:
    servo: int
    generation: int
    attempt: int
    sent_at: float


@dataclass
class Stats:
    commands: int = 0         # user commands
    transmissions: int = 0    # packets sent (first sends + retries)
    retries: int = 0
    acks: int = 0             # DO_SET_SERVO ACKs received
    matched: int = 0          # ACKs that resolved a current command
    stale: int = 0            # ACKs for a value the user had already replaced
    unmatched: int = 0        # ACKs with no packet waiting for one
    rtts_ms: deque = field(default_factory=lambda: deque(maxlen=50))

    def average_rtt_ms(self) -> float | None:
        return sum(self.rtts_ms) / len(self.rtts_ms) if self.rtts_ms else None


SendFn = Callable[[int, int, int], bool]     # (servo, pulse_us, confirmation) -> sent?
LogFn = Callable[[str], None]


class ServoCommander:
    def __init__(self, send: SendFn, clock: Callable[[], float] = time.monotonic,
                 retry_interval_s: float = DEFAULT_RETRY_INTERVAL_S,
                 expiry_s: float | None = None, log: LogFn | None = None,
                 servo_count: int = SERVO_COUNT,
                 retry_timeout_s: float = DEFAULT_RETRY_TIMEOUT_S) -> None:
        self._send = send
        self._clock = clock
        self.retry_interval_s = retry_interval_s
        self.retry_timeout_s = retry_timeout_s
        self._expiry_s = expiry_s
        self._log = log or (lambda message: None)
        self.servos = [ServoState(n) for n in range(1, servo_count + 1)]
        self.active: int | None = None               # servo whose command is in flight
        self._queue: deque[int] = deque()            # servos waiting their turn
        self._outstanding: _Send | None = None       # the one packet waiting for an ACK
        self.stats = Stats()

    @property
    def max_sends(self) -> int:
        """Sends of one command before giving up: retry timeout / retry interval."""
        return max(1, round(self.retry_timeout_s / self.retry_interval_s))

    @property
    def expiry_s(self) -> float:
        """How long a send waits for its ACK before it is presumed lost."""
        if self._expiry_s is not None:
            return self._expiry_s
        return EXPIRY_FRACTION * self.retry_interval_s

    @property
    def queued(self) -> list[int]:
        return list(self._queue)

    # ------------------------------------------------------------ commands
    def servo(self, number: int) -> ServoState:
        if not 1 <= number <= len(self.servos):
            raise ValueError(f"servo number must be 1-{len(self.servos)}")
        return self.servos[number - 1]

    def command(self, number: int, pulse_us: int) -> None:
        """New user command: replaces that servo's current command, if any."""
        st = self.servo(number)
        if not SERVO_MIN_US <= pulse_us <= SERVO_MAX_US:
            raise ValueError(f"pulse width must be {SERVO_MIN_US}-{SERVO_MAX_US} us")
        if st.pending and st.attempts:
            self._log(f"Servo {number}: {st.commanded_us} µs replaced before an ACK "
                      f"(after {st.attempts} send{'s' if st.attempts != 1 else ''})")
        st.generation += 1
        st.commanded_us = pulse_us
        st.pending = True
        st.timed_out = False
        st.attempts = 0
        st.result = None
        st.rtt_ms = None
        self.stats.commands += 1
        if self.active != number and number not in self._queue:
            self._queue.append(number)
            st.queued = True
        if st.queued and self.active is not None:
            self._log(f"Servo {number} -> {pulse_us} µs (queued until servo {self.active} "
                      "is answered)")
        else:
            self._log(f"Servo {number} -> {pulse_us} µs")
        self._pump()

    def _transmit(self, st: ServoState) -> None:
        now = self._clock()
        confirmation = min(st.attempts, 255)
        ok = self._send(st.number, st.commanded_us, confirmation)
        st.attempts += 1
        st.last_sent_at = now
        self.stats.transmissions += 1
        if st.attempts > 1:
            self.stats.retries += 1
        self._outstanding = _Send(st.number, st.generation, st.attempts, now) if ok else None

    def _pump(self) -> None:
        """Send whatever is due: the next queued servo, a first send or a retry."""
        now = self._clock()
        self._expire(now)
        while True:
            if self._outstanding is not None:
                return                               # one packet at a time
            if self.active is None:
                if not self._queue:
                    return
                self.active = self._queue.popleft()
                self.servo(self.active).queued = False
            st = self.servo(self.active)
            if st.attempts == 0:
                self._transmit(st)
                return
            if now - st.last_sent_at < self.retry_interval_s:
                return
            if st.attempts >= self.max_sends:        # the last send had its interval too
                st.pending = False
                st.timed_out = True
                self.active = None
                self._log(f"Servo {st.number}: no ACK for {st.commanded_us} µs after "
                          f"{self.retry_timeout_s:g} seconds ({st.attempts} sends) - gave up")
                continue                             # next queued servo
            if st.attempts == 1 or st.attempts % 10 == 0:
                self._log(f"Servo {st.number}: no ACK yet, resending "
                          f"{st.commanded_us} µs (send {st.attempts + 1})")
            self._transmit(st)
            return

    def tick(self) -> None:
        """Resend, give up or start the next queued servo, as due."""
        self._pump()

    def cancel_all(self) -> None:
        """Stop every retry and forget the queue (e.g. on disconnect)."""
        for st in self.servos:
            st.pending = False
            st.queued = False
            st.timed_out = False
        self.active = None
        self._queue.clear()
        self._outstanding = None

    # ---------------------------------------------------------------- ACKs
    def _expire(self, now: float) -> None:
        if self._outstanding is not None and now - self._outstanding.sent_at > self.expiry_s:
            self._outstanding = None

    def handle_ack(self, command: int, result: int) -> None:
        """A COMMAND_ACK from the board."""
        if command != MAV_CMD_DO_SET_SERVO:
            return
        now = self._clock()
        self.stats.acks += 1
        self._expire(now)
        sent = self._outstanding
        if sent is None:
            self.stats.unmatched += 1
            self._log(f"ACK {result_name(result)} with no send waiting for it (ignored)")
            return
        self._outstanding = None
        st = self.servo(sent.servo)
        if sent.generation != st.generation or not st.pending:
            self.stats.stale += 1                    # answers a value the user replaced
            self._pump()
            return

        st.pending = False
        st.result = result
        st.rtt_ms = (now - sent.sent_at) * 1000.0
        self.active = None
        self.stats.matched += 1
        self.stats.rtts_ms.append(st.rtt_ms)
        if result == RESULT_DENIED:
            st.unsupported = True
        elif result == RESULT_ACCEPTED:
            st.unsupported = False
        tries = f" (send {sent.attempt})" if sent.attempt > 1 else ""
        self._log(f"Servo {st.number}: {st.commanded_us} µs {result_name(result)} "
                  f"in {st.rtt_ms:.0f} ms{tries}")
        self._pump()


def describe(st: ServoState, retry_timeout_s: float = DEFAULT_RETRY_TIMEOUT_S,
             active: int | None = None) -> tuple[str, str]:
    """(status text, level) for a servo row; level: none / pending / ok / bad."""
    if st.commanded_us is None:
        return "No command sent since connecting", "none"
    head = f"Commanded {st.commanded_us} µs"
    if st.pending and st.queued:
        after = f" for servo {active}'s ACK" if active is not None else ""
        return f"{head} - queued: waiting{after} (one servo command at a time)", "pending"
    if st.pending and st.attempts == 0:
        return f"{head} - sends when the previous packet is answered", "pending"
    if st.pending:
        return f"{head} - waiting for ACK (send {st.attempts})", "pending"
    if st.timed_out:
        return (f"{head} - NO ACK after {retry_timeout_s:g} seconds - gave up; "
                "press Send to try again"), "bad"
    if st.result is None:
        return f"{head} - stopped (not connected)", "none"
    if st.result == RESULT_ACCEPTED:
        return f"{head} - ACCEPTED in {st.rtt_ms:.0f} ms", "ok"
    if st.result == RESULT_DENIED:
        return (f"{head} - DENIED: the board refused servo {st.number} at "
                f"{st.commanded_us} µs (it takes servos 1-4, "
                f"{SERVO_MIN_US}-{SERVO_MAX_US} µs)"), "bad"
    if st.result == RESULT_FAILED:
        return f"{head} - FAILED: the board could not set the PWM", "bad"
    return f"{head} - {result_name(st.result)}", "bad"
