"""IGN: RelayControl against the simulated board relay (relay_state.hpp rules)."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import gse_mavlink as mav                                    # noqa: E402
from relay_control import Output, RelayControl, describe_state   # noqa: E402
from sim_board import SimRelay                               # noqa: E402

ACCEPTED, BUSY, DENIED = mav.MAV_RESULT_ACCEPTED, mav.MAV_RESULT_TEMPORARILY_REJECTED, mav.MAV_RESULT_DENIED


class Clock:
    def __init__(self):
        self.t = 10.0

    def __call__(self):
        return self.t


class Rig:
    def __init__(self, token=0xFFFFFFFE):
        self.clock = Clock()
        self.board = SimRelay(token)
        self.log = []
        self.sent = []
        self.lose_sends = False
        self.relay = RelayControl(self.send, clock=self.clock, log=self.log.append)

    def send(self, token, duration_ms):
        self.sent.append((token, duration_ms))
        if not self.lose_sends:
            self.board.request(token, duration_ms, self.clock.t)
            self.status()
        return True

    def status(self):
        b = self.board
        self.relay.handle_status(b.next_token, b.request_token, b.remaining_ms(self.clock.t),
                                 b.output, b.result)

    def advance(self, seconds, step=0.1):
        end = self.clock.t + seconds
        while self.clock.t < end - 1e-9:
            self.clock.t += step
            self.board.expire(self.clock.t)
            if round(self.clock.t * 10) % 10 == 0:       # the board's 1 Hz status
                self.status()
            self.relay.tick()


class RelayTests(unittest.TestCase):
    def test_needs_status_board_and_arm(self):
        r = Rig()
        self.assertEqual(describe_state(r.relay)[0], "UNKNOWN - no relay status from the board yet")
        self.assertIn("unknown", r.relay.fire_blocker(True))
        r.status()
        self.assertEqual(r.relay.fire_blocker(False), "no fresh board heartbeat")
        self.assertEqual(r.relay.fire_blocker(True), "not armed")
        self.assertFalse(r.relay.fire(1000, True))
        self.assertEqual(r.sent, [])
        r.relay.arm()
        self.assertTrue(r.relay.can_fire(True))

    def test_fire_uses_the_token_turns_on_and_the_board_turns_it_off(self):
        r = Rig(token=0xFFFFFFFF)
        r.status()
        r.relay.arm()
        self.assertTrue(r.relay.fire(1500, True))
        self.assertEqual(r.sent, [(0xFFFFFFFF, 1500)])
        self.assertFalse(r.relay.armed, "ARM is good for one IGN")
        self.assertEqual(r.relay.last_reply[1], "ok")
        self.assertIn("ACCEPTED", r.relay.last_reply[0])
        self.assertEqual(r.relay.known_state(), Output.ON)
        self.assertEqual(r.board.next_token, 0, "the token wraps")
        self.assertIn("ON - 1.5 s left", describe_state(r.relay)[0])
        r.advance(2.1)                     # past the end and the next 1 Hz status
        self.assertEqual(r.relay.known_state(), Output.OFF)
        self.assertEqual(r.board.pulses, [1500])

    def test_off_now_works_without_arm_and_invalidates_the_token(self):
        r = Rig()
        r.status()
        r.relay.arm()
        r.relay.fire(60000, True)
        token = r.board.next_token
        self.assertTrue(r.relay.off())
        self.assertEqual(r.relay.known_state(), Output.OFF)
        self.assertEqual(r.board.next_token, (token + 1) & 0xFFFFFFFF)
        self.assertIn("OFF: ACCEPTED", r.relay.last_reply[0])

    def test_off_with_no_status_yet(self):
        r = Rig()
        self.assertTrue(r.relay.off())
        self.assertEqual(r.sent, [(0, 0)])

    def test_lost_on_is_never_resent(self):
        r = Rig()
        r.status()
        r.relay.arm()
        r.lose_sends = True
        r.relay.fire(1000, True)
        r.advance(5)
        self.assertEqual(len(r.sent), 1, "no automatic resend")
        self.assertIsNone(r.relay.pending)
        self.assertIn("no reply from the board - outcome unknown", r.relay.last_reply[0])
        self.assertEqual(r.board.pulses, [])

    def test_stale_status_is_unknown_not_off(self):
        r = Rig()
        r.status()
        r.clock.t += 3.5
        self.assertIsNone(r.relay.known_state())
        text, level = describe_state(r.relay)
        self.assertIn("UNKNOWN", text)
        self.assertIn("not assumed OFF", text)
        r.relay.arm()
        self.assertFalse(r.relay.can_fire(True))

    def test_board_rules(self):
        """Stale token -> DENIED; ON while ON -> refused; replay doesn't extend."""
        b = SimRelay(100)
        b.request(99, 1000, 0.0)
        self.assertEqual(b.result, DENIED)
        b.request(100, 1000, 0.0)
        self.assertEqual((b.result, b.output), (ACCEPTED, mav.RELAY_OUTPUT_STATE_ON))
        b.request(100, 1000, 0.5)                        # replay of the same ON
        self.assertEqual((b.result, b.deadline), (ACCEPTED, 1.0))
        b.request(101, 1000, 0.5)
        self.assertEqual(b.result, BUSY)
        b.request(102, 60001, 0.5)
        self.assertEqual(b.result, DENIED)
        b.expire(1.0)
        self.assertEqual(b.output, mav.RELAY_OUTPUT_STATE_OFF)
        self.assertEqual(b.pulses, [1000])

    def test_cancel_forgets_arm_and_status(self):
        r = Rig()
        r.status()
        r.relay.arm()
        r.relay.cancel("disconnected")
        self.assertFalse(r.relay.armed)
        self.assertIsNone(r.relay.status)


if __name__ == "__main__":
    unittest.main()
