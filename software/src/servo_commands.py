"""Servo commands with automatic retries, independent per servo.

torq/main answers every MAV_CMD_DO_SET_SERVO with one COMMAND_ACK, but the ACK
does not say which servo or pulse width it is for. So:

* Each servo has at most one *current* command. A new user input on that
  servo replaces it at once and stops the old command's retries.
* A current command is resent every ``retry_interval_s`` (MAVLink
  ``confirmation`` + 1 each time) until an ACK is matched to it, for at most
  ``retry_timeout_s / retry_interval_s`` sends (10 s: 20 sends at 500 ms, 40 at
  250 ms). One interval after the last send it gives up and the servo shows
  "no ACK". Counting sends rather than time keeps the number exact when the
  poll timer runs late. Several servos can be retrying at the same time.
  An ACK that still arrives for the given-up command is recorded.
* ACKs are matched to sends oldest-first: the board handles packets in the
  order it receives them and answers each one. A send with no ACK after
  ``expiry_s`` is treated as lost and dropped from the matching queue
  (default: 60 % of the retry interval, so a lost send is gone before its
  retry's ACK comes back; on a direct cable ACKs take milliseconds).
  When commands for different servos overlap and packets are lost, an ACK
  can be credited to the wrong servo; this is a limit of the protocol.
* An ACK matched to a send of an older command for that servo (the user has
  since sent a new value) changes nothing.

No Qt and no sockets here: ``send`` is a callable, ``clock`` is injectable.
"""
from __future__ import annotations

import time
from collections import deque
from dataclasses import dataclass, field
from typing import Callable

SERVO_COUNT = 4
SERVO_MIN_US = 1000        # operator range; torq/main itself accepts 500-2500
SERVO_MAX_US = 2000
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
    pending: bool = False             # still retrying (no ACK matched yet)
    generation: int = 0               # +1 for every new user command
    attempts: int = 0                 # transmissions of the current command
    last_sent_at: float = 0.0
    sent_at: float = 0.0              # first transmission of the current command
    result: int | None = None         # MAV_RESULT of the matched ACK
    rtt_ms: float | None = None       # matched send -> ACK
    unsupported: bool = False         # board answered DENIED for this servo number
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
    stale: int = 0            # ACKs for an older command of that servo / a duplicate
    unmatched: int = 0        # ACKs with no outstanding send to match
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
        self._outstanding: deque[_Send] = deque()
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

    # ------------------------------------------------------------ commands
    def servo(self, number: int) -> ServoState:
        if not 1 <= number <= len(self.servos):
            raise ValueError(f"servo number must be 1-{len(self.servos)}")
        return self.servos[number - 1]

    def command(self, number: int, pulse_us: int) -> None:
        """New user command: replaces any command still retrying on that servo."""
        st = self.servo(number)
        if not SERVO_MIN_US <= pulse_us <= SERVO_MAX_US:
            raise ValueError(f"pulse width must be {SERVO_MIN_US}-{SERVO_MAX_US} us")
        if st.pending:
            self._log(f"Servo {number}: {st.commanded_us} µs replaced before an ACK "
                      f"(after {st.attempts} send{'s' if st.attempts != 1 else ''})")
        st.generation += 1
        st.commanded_us = pulse_us
        st.pending = True
        st.timed_out = False
        st.attempts = 0
        st.result = None
        st.rtt_ms = None
        st.sent_at = self._clock()
        self.stats.commands += 1
        self._log(f"Servo {number} -> {pulse_us} µs")
        self._transmit(st)

    def _transmit(self, st: ServoState) -> None:
        now = self._clock()
        confirmation = min(st.attempts, 255)
        ok = self._send(st.number, st.commanded_us, confirmation)
        st.attempts += 1
        st.last_sent_at = now
        self.stats.transmissions += 1
        if st.attempts > 1:
            self.stats.retries += 1
        if ok:
            self._outstanding.append(_Send(st.number, st.generation, st.attempts, now))

    def tick(self) -> None:
        """Resend every current command whose retry interval has passed."""
        now = self._clock()
        self._expire(now)
        for st in self.servos:
            if not st.pending or now - st.last_sent_at < self.retry_interval_s:
                continue
            if st.attempts >= self.max_sends:       # the last send had its interval too
                st.pending = False
                st.timed_out = True
                self._log(f"Servo {st.number}: no ACK for {st.commanded_us} µs after "
                          f"{self.retry_timeout_s:g} seconds ({st.attempts} sends) - gave up")
                continue
            if st.attempts == 1 or st.attempts % 10 == 0:
                self._log(f"Servo {st.number}: no ACK yet, resending "
                          f"{st.commanded_us} µs (send {st.attempts + 1})")
            self._transmit(st)

    def cancel_all(self) -> None:
        """Stop every retry (e.g. on disconnect)."""
        for st in self.servos:
            st.pending = False
            st.timed_out = False
        self._outstanding.clear()

    # ---------------------------------------------------------------- ACKs
    def _expire(self, now: float) -> None:
        while self._outstanding and now - self._outstanding[0].sent_at > self.expiry_s:
            self._outstanding.popleft()

    def handle_ack(self, command: int, result: int) -> None:
        """A COMMAND_ACK from the board."""
        if command != MAV_CMD_DO_SET_SERVO:
            return
        now = self._clock()
        self.stats.acks += 1
        self._expire(now)
        if not self._outstanding:
            self.stats.unmatched += 1
            self._log(f"ACK {result_name(result)} with no send waiting for it (ignored)")
            return

        sent = self._outstanding.popleft()
        st = self.servo(sent.servo)
        if sent.generation != st.generation or not (st.pending or st.timed_out):
            self.stats.stale += 1          # older command, or a retry of an already ACKed one
            return

        late = " (after giving up)" if st.timed_out else ""
        st.pending = False
        st.timed_out = False
        st.result = result
        st.rtt_ms = (now - sent.sent_at) * 1000.0
        self.stats.matched += 1
        self.stats.rtts_ms.append(st.rtt_ms)
        if result == RESULT_DENIED:
            st.unsupported = True
        elif result == RESULT_ACCEPTED:
            st.unsupported = False
        tries = f" (send {sent.attempt})" if sent.attempt > 1 else ""
        self._log(f"Servo {st.number}: {st.commanded_us} µs {result_name(result)} "
                  f"in {st.rtt_ms:.0f} ms{tries}{late}")


def describe(st: ServoState, retry_timeout_s: float = DEFAULT_RETRY_TIMEOUT_S) -> tuple[str, str]:
    """(status text, level) for a servo row; level: none / pending / ok / bad."""
    if st.commanded_us is None:
        return "No command sent since connecting", "none"
    head = f"Commanded {st.commanded_us} µs"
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
        return (f"{head} - DENIED: the board has no servo {st.number} "
                "(firmware MAX_SERVOS)"), "bad"
    if st.result == RESULT_FAILED:
        return f"{head} - FAILED: the board could not set the PWM", "bad"
    return f"{head} - {result_name(st.result)}", "bad"
