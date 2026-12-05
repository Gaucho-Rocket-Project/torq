"""DaqControl (MAVLink DAQ_CONTROL) against the simulated GSE + DAQ, with a fake clock."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
from daq_control import (                                    # noqa: E402
    Action, DaqControl, Result, Stage, describe_outcome, describe_pending, next_request_id,
)
from sim_board import SimDaq                                 # noqa: E402


class Clock:
    def __init__(self):
        self.t = 50.0

    def __call__(self):
        return self.t


class Rig:
    """App-side DaqControl wired straight to the simulated GSE's control record."""

    def __init__(self, timeout_s=30.0, connected=True):
        self.clock = Clock()
        self.sim = SimDaq(self.clock, timeout_s)
        self.sim.connected = connected
        self.ids = iter(range(1000, 2000))
        self.log = []
        self.drop_next_send = False
        self.drop_replies = False
        self.sent = []
        self.ctl = DaqControl(self.send, lambda: next(self.ids), clock=self.clock,
                              log=self.log.append)

    def send(self, request_id, action):
        self.sent.append((request_id, action))
        if self.drop_next_send:
            self.drop_next_send = False
            return True                               # sent, but lost on the way
        self.deliver(self.sim.request(request_id, action))
        return True

    def deliver(self, reply):
        if not self.drop_replies:
            self.ctl.handle_ack(reply.request_id, reply.action, reply.stage, reply.result)

    def advance(self, seconds, step=0.01):
        end = self.clock.t + seconds
        while self.clock.t < end - 1e-9:
            self.clock.t += step
            for reply in self.sim.poll():
                self.deliver(reply)


class DaqControlTests(unittest.TestCase):
    def test_full_sequence(self):
        r = Rig()
        p = r.ctl.request(Action.START)
        self.assertEqual(p.stage, Stage.QUEUED, "the GSE answers QUEUED at once")
        r.advance(0.1)
        self.assertEqual(r.ctl.pending.stage, Stage.ACCEPTED)
        r.advance(0.5)
        self.assertFalse(r.ctl.busy)
        self.assertEqual((r.ctl.last.stage, r.ctl.last.result), (Stage.COMPLETED, Result.SUCCESS))
        self.assertEqual(r.ctl.confirmed_state, "LOGGING")
        r.ctl.request(Action.EJECT)
        r.advance(1.5)
        self.assertEqual(describe_outcome(r.ctl.last)[1], "ok")
        self.assertIn("safe to remove", r.ctl.confirmed_state)
        self.assertEqual(r.sim.posted, [Action.START, Action.EJECT])

    def test_one_request_at_a_time(self):
        r = Rig()
        r.ctl.request(Action.START)
        self.assertIsNone(r.ctl.request(Action.EJECT))
        self.assertEqual(len(r.sent), 1)

    def test_nothing_is_resent_automatically(self):
        r = Rig(connected=False)
        r.ctl.request(Action.START)
        r.advance(20)
        self.assertEqual(len(r.sent), 1)
        self.assertTrue(r.ctl.busy)

    def test_lost_request_needs_a_manual_retry(self):
        r = Rig()
        r.drop_next_send = True
        r.ctl.request(Action.START)
        r.advance(5)
        self.assertIsNone(r.ctl.pending.stage)
        self.assertIn("no reply from the GSE yet; press Retry", describe_pending(r.ctl.pending, r.clock.t))
        r.ctl.retry()
        self.assertEqual(r.sent[0], r.sent[1], "same id and action")
        r.advance(0.5)
        self.assertEqual(r.ctl.last.stage, Stage.COMPLETED)
        self.assertEqual(r.sim.posted, [Action.START])

    def test_lost_completed_is_recovered_by_retry_without_running_twice(self):
        r = Rig()
        r.drop_replies = True
        r.ctl.request(Action.START)
        r.advance(1)
        self.assertTrue(r.ctl.busy)
        r.drop_replies = False
        r.ctl.retry()                                 # the GSE replays the final result
        self.assertEqual(r.ctl.last.stage, Stage.COMPLETED)
        self.assertEqual(r.sim.posted, [Action.START], "carried out once")

    def test_timeout_stays_pending_and_retry_can_still_finish(self):
        r = Rig(timeout_s=30, connected=False)
        r.ctl.request(Action.START)
        r.advance(30.5, step=0.25)
        self.assertEqual(r.ctl.pending.stage, Stage.TIMEOUT)
        self.assertIn("TIMEOUT", describe_pending(r.ctl.pending, r.clock.t))
        self.assertIn("press Retry", r.log[-1])
        r.sim.connected = True                        # someone plugs the DAQ back in
        r.ctl.retry()
        self.assertEqual(r.ctl.pending.stage, Stage.QUEUED)
        r.advance(0.5)
        self.assertEqual(r.ctl.last.stage, Stage.COMPLETED)

    def test_rejected_in_the_wrong_state(self):
        r = Rig()
        r.ctl.request(Action.STOP)                    # the DAQ starts IDLE
        r.advance(0.2)
        text, level = describe_outcome(r.ctl.last)
        self.assertIn("REJECTED (INVALID_STATE)", text)
        self.assertEqual(level, "bad")

    def test_failed_operation(self):
        r = Rig()
        r.sim.fail_next = True
        r.ctl.request(Action.START)
        r.advance(1)
        self.assertEqual(r.ctl.last.stage, Stage.FAILED)
        self.assertIn("ERROR", r.ctl.confirmed_state)

    def test_another_request_while_the_gse_is_still_busy_is_rejected(self):
        r = Rig(connected=False)
        r.ctl.request(Action.START)
        r.ctl.drop("app restarted")                   # the GSE still has it pending
        r.ctl.request(Action.EJECT)
        self.assertEqual((r.ctl.last.stage, r.ctl.last.result), (Stage.REJECTED, Result.INVALID_STATE))

    def test_acks_for_other_requests_and_bad_pairs_are_ignored(self):
        r = Rig(connected=False)
        r.ctl.request(Action.START)
        rid = r.ctl.pending.request_id
        r.ctl.handle_ack(rid + 1, Action.START, Stage.COMPLETED, Result.SUCCESS)
        r.ctl.handle_ack(rid, Action.EJECT, Stage.COMPLETED, Result.SUCCESS)
        r.ctl.handle_ack(rid, Action.START, Stage.COMPLETED, Result.NONE)       # bad pair
        r.ctl.handle_ack(rid, Action.START, 9, Result.NONE)                     # unknown stage
        self.assertTrue(r.ctl.busy)
        self.assertEqual(r.ctl.stats.ignored, 4)

    def test_drop_leaves_the_outcome_unknown(self):
        r = Rig(connected=False)
        r.ctl.request(Action.EJECT)
        r.ctl.drop("disconnected while waiting")
        self.assertFalse(r.ctl.busy)
        self.assertEqual(describe_outcome(r.ctl.last),
                         ("Eject SD: outcome unknown - disconnected while waiting", "bad"))

    def test_request_ids(self):
        self.assertEqual(next_request_id(0, now_s=1_800_000_000.5), 1_800_000_000)
        self.assertEqual(next_request_id(1_800_000_005, now_s=1_800_000_000), 1_800_000_006)
        self.assertEqual(next_request_id(0xFFFFFFFF, now_s=0), 1)


if __name__ == "__main__":
    unittest.main()
