"""ServoCommander: retries per servo, cut-off on new input, ACK matching."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import servo_commands as S          # noqa: E402

SERVO = S.MAV_CMD_DO_SET_SERVO


class Clock:
    def __init__(self):
        self.t = 100.0

    def __call__(self):
        return self.t


class Harness:
    def __init__(self, retry=0.5, send_ok=True):
        self.clock = Clock()
        self.sent = []                     # (servo, pulse, confirmation)
        self.log = []
        self.send_ok = send_ok
        self.cmd = S.ServoCommander(self.send, clock=self.clock, retry_interval_s=retry,
                                    log=self.log.append)

    def send(self, servo, pulse, confirmation):
        self.sent.append((servo, pulse, confirmation))
        return self.send_ok

    def advance(self, seconds, step=1 / 64):     # exact in binary: no float drift
        end = self.clock.t + seconds
        while self.clock.t < end - 1e-9:
            self.clock.t += step
            self.cmd.tick()


class CommandTests(unittest.TestCase):
    def test_first_send_is_immediate(self):
        h = Harness()
        h.cmd.command(2, 1500)
        self.assertEqual(h.sent, [(2, 1500, 0)])
        st = h.cmd.servo(2)
        self.assertTrue(st.pending)
        self.assertEqual(S.describe(st), ("Commanded 1500 µs - waiting for ACK (send 1)", "pending"))

    def test_retries_until_ack_with_confirmation_counting_up(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1200)
        h.advance(1.5)                     # resends at 0.5, 1.0, 1.5 s
        self.assertEqual(h.sent, [(1, 1200, 0), (1, 1200, 1), (1, 1200, 2), (1, 1200, 3)])
        h.clock.t += 0.01
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        st = h.cmd.servo(1)
        self.assertFalse(st.pending)
        self.assertEqual(st.result, S.RESULT_ACCEPTED)
        self.assertAlmostEqual(st.rtt_ms, 10, delta=1,
                               msg="measured from the latest send; older ones expired as lost")
        h.advance(2.0)
        self.assertEqual(len(h.sent), 4, "no more resends after the ACK")
        self.assertEqual(h.cmd.stats.retries, 3)

    def test_retries_give_up_after_10_seconds(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(9.9)
        self.assertTrue(h.cmd.servo(1).pending)
        h.advance(0.2)
        st = h.cmd.servo(1)
        self.assertFalse(st.pending)
        self.assertTrue(st.timed_out)
        self.assertEqual(len(h.sent), 20, "first send + resends at 0.5 ... 9.5 s")
        h.advance(30)
        self.assertEqual(len(h.sent), 20, "nothing more after giving up")
        text, level = S.describe(st)
        self.assertIn("NO ACK after 10 seconds - gave up", text)
        self.assertNotIn("sends", text)
        self.assertEqual(level, "bad")
        self.assertIn("gave up", h.log[-1])

    def test_send_limit_follows_the_retry_interval(self):
        for retry, sends in ((0.5, 20), (0.25, 40), (1.0, 10), (0.1, 100), (5.0, 2)):
            with self.subTest(retry=retry):
                h = Harness(retry=retry)
                h.cmd.command(1, 1500)
                self.assertEqual(h.cmd.max_sends, sends)
                h.advance(retry * sends + 1, step=1 / 128)
                self.assertTrue(h.cmd.servo(1).timed_out)
                self.assertEqual(len(h.sent), sends)

    def test_send_limit_holds_when_the_timer_runs_late(self):
        h = Harness(retry=0.25)
        h.cmd.command(1, 1500)
        h.advance(15, step=0.02)           # 20 ms poll: resends land at ~0.26 s, not 0.25 s
        self.assertTrue(h.cmd.servo(1).timed_out)
        self.assertEqual(len(h.sent), 40, "still 40 sends, though it took over 10 s")

    def test_changing_the_interval_mid_command_changes_the_limit(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(2)                       # 5 sends so far
        h.cmd.retry_interval_s = 0.25      # the user sets 250 ms
        h.advance(20)
        self.assertEqual(len(h.sent), 40)

    def test_new_input_after_giving_up_starts_a_fresh_10_seconds(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(10.5)
        h.cmd.command(1, 1600)
        self.assertTrue(h.cmd.servo(1).pending)
        self.assertFalse(h.cmd.servo(1).timed_out)
        h.advance(9.0)
        self.assertTrue(h.cmd.servo(1).pending)

    def test_late_ack_after_giving_up_is_recorded(self):
        h = Harness(retry=0.5)
        h.cmd = S.ServoCommander(h.send, clock=h.clock, retry_interval_s=0.5, expiry_s=2.0,
                                 log=h.log.append)
        h.cmd.command(1, 1500)
        h.advance(10.1)                    # gave up at 10 s; the 9.5 s send is still unexpired
        self.assertTrue(h.cmd.servo(1).timed_out)
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        st = h.cmd.servo(1)
        self.assertEqual(st.result, S.RESULT_ACCEPTED)
        self.assertFalse(st.timed_out)
        self.assertIn("after giving up", h.log[-1])

    def test_timeout_is_per_servo(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(5)
        h.cmd.command(2, 1500)
        h.advance(5.5)
        self.assertTrue(h.cmd.servo(1).timed_out)
        self.assertTrue(h.cmd.servo(2).pending)

    def test_new_input_cuts_off_that_servos_retries_immediately(self):
        h = Harness(retry=0.5)
        h.cmd.command(3, 1000)
        h.advance(1.2)                     # 3 sends of 1000
        h.cmd.command(3, 2000)             # new input: sent at once
        self.assertEqual(h.sent[-1], (3, 2000, 0))
        h.advance(0.4)                     # before the next retry is due
        self.assertEqual([p for _, p, _ in h.sent if p == 1000], [1000, 1000, 1000])
        h.advance(0.2)
        self.assertEqual(h.sent[-1], (3, 2000, 1), "only the new value is resent")
        self.assertNotIn((3, 1000, 3), h.sent)

    def test_many_quick_inputs_each_send_once_and_only_the_last_retries(self):
        h = Harness(retry=0.5)
        for us in (1000, 1100, 1200, 1300, 1400):
            h.cmd.command(4, us)
            h.clock.t += 0.02
            h.cmd.tick()
        self.assertEqual([p for _, p, _ in h.sent], [1000, 1100, 1200, 1300, 1400])
        h.advance(0.6)
        self.assertEqual(h.sent[-1], (4, 1400, 1))

    def test_each_servo_retries_independently_at_the_same_time(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1100)
        h.clock.t += 0.1
        h.cmd.command(2, 1200)
        h.advance(1.05)
        servo1 = [c for s, _, c in h.sent if s == 1]
        servo2 = [c for s, _, c in h.sent if s == 2]
        self.assertEqual(servo1, [0, 1, 2])
        self.assertEqual(servo2, [0, 1, 2])
        self.assertTrue(h.cmd.servo(1).pending and h.cmd.servo(2).pending)

    def test_acks_matched_oldest_first(self):
        h = Harness()
        h.cmd.command(1, 1100)
        h.cmd.command(2, 1200)
        h.clock.t += 0.005
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        h.cmd.handle_ack(SERVO, S.RESULT_DENIED)
        self.assertEqual(h.cmd.servo(1).result, S.RESULT_ACCEPTED)
        self.assertEqual(h.cmd.servo(2).result, S.RESULT_DENIED)
        self.assertTrue(h.cmd.servo(2).unsupported)
        self.assertIn("DENIED: the board has no servo 2", S.describe(h.cmd.servo(2))[0])

    def test_ack_for_a_replaced_command_changes_nothing(self):
        h = Harness()
        h.cmd.command(1, 1100)
        h.cmd.command(1, 1900)             # replaced before any ACK
        h.clock.t += 0.005
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)    # answers the 1100 send
        st = h.cmd.servo(1)
        self.assertTrue(st.pending, "the 1900 command is still waiting")
        self.assertEqual(h.cmd.stats.stale, 1)
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)    # answers the 1900 send
        self.assertFalse(st.pending)
        self.assertEqual(st.commanded_us, 1900)

    def test_lost_send_expires_so_the_retrys_ack_matches_the_retry(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)             # this packet is "lost"
        h.advance(0.55)                    # resend at 0.5 s; first send expired at 0.3 s
        h.clock.t += 0.004
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        st = h.cmd.servo(1)
        self.assertFalse(st.pending)
        self.assertLess(st.rtt_ms, 100, "RTT measured from the retry, not the lost send")
        self.assertIn("(send 2)", h.log[-1])

    def test_duplicate_ack_after_resolution_is_ignored(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(0.51)                    # slow ACK: a resend went out too
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        self.assertEqual(h.cmd.stats.matched, 1)
        self.assertEqual(h.cmd.stats.stale + h.cmd.stats.unmatched, 1,
                         "the second ACK is ignored (its send had already expired)")
        self.assertFalse(h.cmd.servo(1).pending)

    def test_unmatched_and_other_command_acks(self):
        h = Harness()
        h.cmd.handle_ack(SERVO, S.RESULT_ACCEPTED)
        self.assertEqual(h.cmd.stats.unmatched, 1)
        h.cmd.command(1, 1500)
        h.cmd.handle_ack(400, S.RESULT_ACCEPTED)     # not DO_SET_SERVO
        self.assertTrue(h.cmd.servo(1).pending)

    def test_failed_send_still_retries(self):
        h = Harness(send_ok=False)
        h.cmd.command(1, 1500)
        h.advance(1.05)
        self.assertEqual(len(h.sent), 3)
        self.assertTrue(h.cmd.servo(1).pending)

    def test_range_and_servo_number_checks(self):
        h = Harness()
        for bad in ((0, 1500), (5, 1500), (1, 999), (1, 2001)):
            with self.assertRaises(ValueError):
                h.cmd.command(*bad)
        self.assertEqual(h.sent, [])

    def test_cancel_all_stops_retries(self):
        h = Harness()
        h.cmd.command(1, 1500)
        h.cmd.cancel_all()
        h.advance(2)
        self.assertEqual(len(h.sent), 1)
        self.assertEqual(S.describe(h.cmd.servo(1))[0], "Commanded 1500 µs - stopped (not connected)")

    def test_describe_texts(self):
        st = S.ServoState(1)
        self.assertEqual(S.describe(st), ("No command sent since connecting", "none"))
        st.commanded_us, st.result, st.rtt_ms = 1500, S.RESULT_ACCEPTED, 4.2
        self.assertEqual(S.describe(st), ("Commanded 1500 µs - ACCEPTED in 4 ms", "ok"))
        st.result = S.RESULT_FAILED
        self.assertEqual(S.describe(st)[1], "bad")


if __name__ == "__main__":
    unittest.main()
