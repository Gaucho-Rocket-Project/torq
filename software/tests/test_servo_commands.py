"""ServoCommander: one command in flight at a time, retries, give-up, ACK matching."""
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
    def __init__(self, retry=0.5, send_ok=True, expiry=None):
        self.clock = Clock()
        self.sent = []                     # (servo, pulse, confirmation)
        self.log = []
        self.send_ok = send_ok
        self.cmd = S.ServoCommander(self.send, clock=self.clock, retry_interval_s=retry,
                                    expiry_s=expiry, log=self.log.append)

    def send(self, servo, pulse, confirmation):
        self.sent.append((servo, pulse, confirmation))
        return self.send_ok

    def advance(self, seconds, step=1 / 64):     # exact in binary: no float drift
        end = self.clock.t + seconds
        while self.clock.t < end - 1e-9:
            self.clock.t += step
            self.cmd.tick()

    def ack(self, result=S.RESULT_ACCEPTED, after=0.005):
        self.clock.t += after
        self.cmd.handle_ack(SERVO, result)


class OneServoTests(unittest.TestCase):
    def test_range_is_the_firmware_range(self):
        self.assertEqual((S.SERVO_MIN_US, S.SERVO_MAX_US), (500, 2500))
        h = Harness()
        h.cmd.command(1, 500)
        h.ack()
        h.cmd.command(1, 2500)
        self.assertEqual([p for _, p, _ in h.sent], [500, 2500])
        for bad in ((0, 1500), (5, 1500), (1, 499), (1, 2501)):
            with self.assertRaises(ValueError):
                h.cmd.command(*bad)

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
        h.ack(after=0.01)
        st = h.cmd.servo(1)
        self.assertFalse(st.pending)
        self.assertEqual(st.result, S.RESULT_ACCEPTED)
        self.assertAlmostEqual(st.rtt_ms, 10, delta=1)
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
        h.advance(15, step=0.02)
        self.assertTrue(h.cmd.servo(1).timed_out)
        self.assertEqual(len(h.sent), 40)

    def test_changing_the_interval_mid_command_changes_the_limit(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(2)
        h.cmd.retry_interval_s = 0.25
        h.advance(20)
        self.assertEqual(len(h.sent), 40)

    def test_new_value_for_the_servo_in_flight_waits_for_the_packet_in_flight(self):
        h = Harness(retry=0.5)
        h.cmd.command(3, 1000)
        h.cmd.command(3, 2000)             # the 1000 packet hasn't been answered yet
        self.assertEqual(h.sent, [(3, 1000, 0)], "one packet in flight at a time")
        self.assertIn("sends when the previous packet is answered", S.describe(h.cmd.servo(3))[0])
        h.ack()                            # answers the 1000 packet: stale
        self.assertEqual(h.cmd.stats.stale, 1)
        self.assertEqual(h.sent[-1], (3, 2000, 0), "the new value goes out at once")
        self.assertTrue(h.cmd.servo(3).pending)
        h.ack()
        self.assertFalse(h.cmd.servo(3).pending)
        self.assertEqual(h.cmd.servo(3).commanded_us, 2000)

    def test_new_value_goes_out_when_the_old_packet_is_presumed_lost(self):
        h = Harness(retry=0.5)
        h.cmd.command(3, 1000)
        h.cmd.command(3, 2000)
        h.advance(0.25)                    # before expiry (0.3 s): still waiting
        self.assertEqual(len(h.sent), 1)
        h.advance(0.1)
        self.assertEqual(h.sent[-1], (3, 2000, 0))
        self.assertNotIn((3, 1000, 1), h.sent, "the old value is never resent")

    def test_new_value_between_retries_is_sent_at_once(self):
        h = Harness(retry=0.5)
        h.cmd.command(3, 1000)
        h.advance(0.4)                     # first packet expired at 0.3 s
        h.cmd.command(3, 2000)
        self.assertEqual(h.sent, [(3, 1000, 0), (3, 2000, 0)])
        self.assertIn("replaced before an ACK", h.log[-2])

    def test_new_input_after_giving_up_starts_a_fresh_10_seconds(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.advance(10.5)
        h.cmd.command(1, 1600)
        self.assertTrue(h.cmd.servo(1).pending)
        self.assertFalse(h.cmd.servo(1).timed_out)
        h.advance(9.0)
        self.assertTrue(h.cmd.servo(1).pending)

    def test_lost_send_expires_so_the_retrys_ack_matches_the_retry(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)             # this packet is "lost"
        h.advance(0.55)
        h.ack(after=0.004)
        st = h.cmd.servo(1)
        self.assertFalse(st.pending)
        self.assertLess(st.rtt_ms, 100)
        self.assertIn("(send 2)", h.log[-1])

    def test_duplicate_ack_after_resolution_is_ignored(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.ack()
        h.ack()
        self.assertEqual(h.cmd.stats.matched, 1)
        self.assertEqual(h.cmd.stats.unmatched, 1)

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


class SerializedTests(unittest.TestCase):
    def test_other_servos_wait_their_turn(self):
        h = Harness()
        h.cmd.command(1, 1100)
        h.cmd.command(2, 1200)
        h.cmd.command(4, 1400)
        self.assertEqual(h.sent, [(1, 1100, 0)])
        self.assertEqual(h.cmd.queued, [2, 4])
        text, level = S.describe(h.cmd.servo(2), active=h.cmd.active)
        self.assertEqual(level, "pending")
        self.assertIn("queued: waiting for servo 1's ACK", text)
        h.ack()
        self.assertEqual(h.sent[-1], (2, 1200, 0))
        h.ack(S.RESULT_DENIED)
        self.assertEqual(h.sent[-1], (4, 1400, 0))
        h.ack()
        self.assertEqual([h.cmd.servo(n).result for n in (1, 2, 4)],
                         [S.RESULT_ACCEPTED, S.RESULT_DENIED, S.RESULT_ACCEPTED])
        self.assertTrue(h.cmd.servo(2).unsupported)
        self.assertIn("DENIED: the board refused servo 2", S.describe(h.cmd.servo(2))[0])

    def test_an_ack_can_only_belong_to_the_packet_in_flight(self):
        h = Harness()
        for n in range(1, 5):
            h.cmd.command(n, 1000 + 100 * n)
        results = [S.RESULT_ACCEPTED, S.RESULT_FAILED, S.RESULT_ACCEPTED, S.RESULT_DENIED]
        for r in results:
            h.ack(r)
        self.assertEqual([h.cmd.servo(n).result for n in range(1, 5)], results)
        self.assertEqual([s for s, _, _ in h.sent], [1, 2, 3, 4])

    def test_a_queued_servo_keeps_only_its_latest_value(self):
        h = Harness()
        h.cmd.command(1, 1100)
        h.cmd.command(2, 1200)
        h.cmd.command(2, 1250)
        self.assertEqual(h.cmd.queued, [2])
        h.ack()
        self.assertEqual(h.sent[-1], (2, 1250, 0))
        self.assertNotIn((2, 1200, 0), h.sent)

    def test_queued_servo_goes_after_the_one_in_flight_gives_up(self):
        h = Harness(retry=0.5)
        h.cmd.command(1, 1500)
        h.cmd.command(2, 1600)
        h.advance(10.1)
        self.assertTrue(h.cmd.servo(1).timed_out)
        self.assertEqual(h.sent[-1], (2, 1600, 0))
        self.assertEqual(h.cmd.servo(2).attempts, 1, "time spent queued doesn't count")

    def test_cancel_all_forgets_the_queue(self):
        h = Harness()
        h.cmd.command(1, 1500)
        h.cmd.command(2, 1500)
        h.cmd.cancel_all()
        h.advance(2)
        self.assertEqual(len(h.sent), 1)
        self.assertEqual(h.cmd.queued, [])
        self.assertEqual(S.describe(h.cmd.servo(1))[0], "Commanded 1500 µs - stopped (not connected)")
        h.cmd.command(2, 1700)
        self.assertEqual(h.sent[-1], (2, 1700, 0), "works again after a cancel")

    def test_describe_texts(self):
        st = S.ServoState(1)
        self.assertEqual(S.describe(st), ("No command sent since connecting", "none"))
        st.commanded_us, st.result, st.rtt_ms = 1500, S.RESULT_ACCEPTED, 4.2
        self.assertEqual(S.describe(st), ("Commanded 1500 µs - ACCEPTED in 4 ms", "ok"))
        st.result = S.RESULT_FAILED
        self.assertEqual(S.describe(st)[1], "bad")


if __name__ == "__main__":
    unittest.main()
