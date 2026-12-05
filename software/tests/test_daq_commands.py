"""DaqCommander, DaqLink framing and the simulated DAQ, with a fake clock."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import daq_protocol as proto                                 # noqa: E402
from daq_commands import DaqCommander, describe_outcome, next_request_id  # noqa: E402
from daq_link import DaqLink                                 # noqa: E402
from daq_protocol import Command, Message, MessageType, Result  # noqa: E402
from sim_daq import SimDaqPort                               # noqa: E402

STEP = 1 / 64


class Clock:
    def __init__(self):
        self.t = 100.0

    def __call__(self):
        return self.t


class FakePort:
    """Bytes in, bytes out, for framing tests."""

    def __init__(self):
        self.incoming = bytearray()
        self.written = []

    def read(self, size):
        data = bytes(self.incoming[:size])
        del self.incoming[:size]
        return data

    def write(self, data):
        self.written.append(bytes(data))
        return len(data)

    def close(self):
        pass


class Rig:
    """Commander + link + simulated DAQ on one fake clock."""

    def __init__(self, loss=0.0, seed=3):
        self.clock = Clock()
        self.port = SimDaqPort(loss=loss, clock=self.clock, seed=seed)
        self.link = DaqLink(self.port, "sim")
        self.ids = iter(range(1000, 2000))
        self.logs = []
        self.heartbeats = 0
        self.daq = DaqCommander(self.link.send, lambda: next(self.ids), retry_interval_s=0.5,
                                clock=self.clock, log=self.logs.append)

    def run(self, seconds):
        for _ in range(int(seconds / STEP)):
            self.clock.t += STEP
            for event in self.link.poll():
                if event.kind == "reply":
                    self.daq.handle_reply(event.message)
                elif event.kind == "heartbeat":
                    self.heartbeats += 1
            self.daq.tick()

    def until_done(self, limit=30.0):
        waited = 0.0
        while self.daq.busy and waited < limit:
            self.run(0.25)
            waited += 0.25
        return not self.daq.busy


class CommanderTests(unittest.TestCase):
    def test_start_stop_eject_complete(self):
        r = Rig()
        r.daq.request(Command.START_LOGGING)
        self.assertTrue(r.until_done())
        self.assertEqual(r.daq.last.reply.type, MessageType.COMPLETED)
        self.assertEqual(r.port.state, "LOGGING")
        self.assertEqual(r.daq.confirmed_state, "LOGGING")

        r.daq.request(Command.STOP_LOGGING)
        self.assertTrue(r.until_done())
        self.assertEqual((r.port.state, r.daq.confirmed_state), ("IDLE", "IDLE"))

        r.daq.request(Command.EJECT_SD)
        self.run_partly(r)
        self.assertTrue(r.until_done())
        self.assertEqual(r.port.state, "EJECTED")
        self.assertIn("safe to remove", r.daq.confirmed_state)
        self.assertEqual(r.port.posted, [Command.START_LOGGING, Command.STOP_LOGGING, Command.EJECT_SD])

    def run_partly(self, r):
        r.run(0.2)
        self.assertTrue(r.daq.busy, "eject takes about a second")
        self.assertIsNotNone(r.daq.pending.accepted_at)

    def test_one_request_at_a_time(self):
        r = Rig()
        self.assertIsNotNone(r.daq.request(Command.START_LOGGING))
        self.assertIsNone(r.daq.request(Command.EJECT_SD))
        self.assertEqual(r.daq.stats.requests, 1)

    def test_wrong_state_is_rejected(self):
        r = Rig()
        r.daq.request(Command.STOP_LOGGING)              # DAQ is IDLE
        self.assertTrue(r.until_done())
        self.assertEqual((r.daq.last.reply.type, r.daq.last.reply.result),
                         (MessageType.REJECTED, Result.INVALID_STATE))
        self.assertIn("INVALID_STATE", describe_outcome(r.daq.last)[0])
        self.assertIsNone(r.daq.confirmed_state)
        self.assertEqual(r.port.posted, [])

    def test_failure_is_reported_and_the_daq_then_rejects(self):
        r = Rig()
        r.port.fail_next = True
        r.daq.request(Command.START_LOGGING)
        self.assertTrue(r.until_done())
        self.assertEqual(r.daq.last.reply.type, MessageType.FAILED)
        self.assertIn("ERROR", r.daq.confirmed_state)
        r.daq.request(Command.EJECT_SD)
        self.assertTrue(r.until_done())
        self.assertEqual(r.daq.last.reply.result, Result.INVALID_STATE)

    def test_resends_through_loss_without_running_the_command_twice(self):
        r = Rig(loss=0.4, seed=11)
        for command in (Command.START_LOGGING, Command.STOP_LOGGING, Command.START_LOGGING,
                        Command.EJECT_SD):
            r.daq.request(command)
            self.assertTrue(r.until_done(), command)
            self.assertEqual(r.daq.last.reply.type, MessageType.COMPLETED, command)
        self.assertGreater(r.daq.stats.retries, 0)
        self.assertEqual(r.port.posted, [Command.START_LOGGING, Command.STOP_LOGGING,
                                         Command.START_LOGGING, Command.EJECT_SD],
                         "resends replay the status; each command runs once")

    def test_stale_and_foreign_replies_are_ignored(self):
        r = Rig()
        r.daq.request(Command.START_LOGGING)
        r.daq.handle_reply(Message(5, MessageType.COMPLETED, Result.SUCCESS))
        self.assertTrue(r.daq.busy)
        self.assertEqual(r.daq.stats.stale_replies, 1)

    def test_stop_waiting(self):
        r = Rig()
        r.port.close()                                    # DAQ never answers
        r.link.port = FakePort()
        r.daq.request(Command.START_LOGGING)
        r.run(1.6)
        self.assertGreaterEqual(r.daq.pending.sends, 4)
        r.daq.abandon()
        self.assertFalse(r.daq.busy)
        self.assertIn("stopped waiting", r.logs[-1])

    def test_heartbeats_arrive_once_a_second(self):
        r = Rig()
        r.run(3.05)
        self.assertEqual(r.heartbeats, 4)                 # at 0 s, 1 s, 2 s, 3 s

    def test_request_ids_increase_and_follow_the_clock(self):
        self.assertEqual(next_request_id(0, now_s=1_800_000_000.5), 1_800_000_000)
        self.assertEqual(next_request_id(1_800_000_000, now_s=1_800_000_000.9), 1_800_000_001)
        self.assertEqual(next_request_id(0xFFFFFFFF, now_s=5), 1)


class LinkFramingTests(unittest.TestCase):
    def test_lines_split_across_reads(self):
        port = FakePort()
        link = DaqLink(port, "fake")
        port.incoming += b"heart"
        self.assertEqual(link.poll(), [])
        port.incoming += b"beat\r\n42,ACC"
        self.assertEqual([e.kind for e in link.poll()], ["heartbeat"])
        port.incoming += b"EPTED,NONE\nRTC TIME UNSET\r\n1,BAD,NONE\n7,REQUEST,NONE,EJECT_SD\n"
        events = link.poll()
        self.assertEqual([e.kind for e in events], ["reply", "text", "invalid", "request"])
        self.assertEqual(events[0].message, Message(42, MessageType.ACCEPTED))

    def test_overlong_line_is_dropped_through_the_next_newline(self):
        port = FakePort()
        link = DaqLink(port, "fake")
        port.incoming += b"x" * 300 + b"\n" + b"3,COMPLETED,SUCCESS\n"
        events = link.poll()
        self.assertEqual([e.kind for e in events], ["reply"])
        self.assertEqual(link.discarded, 1)

    def test_send_writes_the_encoded_line(self):
        port = FakePort()
        link = DaqLink(port, "fake")
        self.assertTrue(link.send(proto.request(9, Command.EJECT_SD)))
        self.assertEqual(port.written, [b"9,REQUEST,NONE,EJECT_SD\n"])

    def test_write_error_is_reported_not_raised(self):
        class Broken(FakePort):
            def write(self, data):
                raise OSError("device disconnected")
        link = DaqLink(Broken(), "fake")
        self.assertFalse(link.send(proto.request(1, Command.START_LOGGING)))
        self.assertIn("disconnected", link.last_error)


class SimDaqTests(unittest.TestCase):
    """The simulator follows apps/daq/tests/fsm_uart_test.cpp."""

    def exchange(self, port, text):
        port.write(text.encode())
        return port.read(4096).decode().replace("heartbeat\r\n", "")

    def test_firmware_cases(self):
        clock = Clock()
        port = SimDaqPort(clock=clock)
        self.assertEqual(self.exchange(port, "42,REQUEST,NONE,START_LOGGING\r\n"), "42,ACCEPTED,NONE\n")
        self.assertEqual(self.exchange(port, "42,REQUEST,NONE,START_LOGGING\n"), "42,ACCEPTED,NONE\n")
        self.assertEqual(self.exchange(port, "43,REQUEST,NONE,START_LOGGING\n"),
                         "43,REJECTED,INVALID_STATE\n")
        self.assertEqual(self.exchange(port, "42,REQUEST,NONE,STOP_LOGGING\n"),
                         "42,REJECTED,INVALID_REQUEST\n")
        clock.t += 1
        self.assertEqual(self.exchange(port, ""), "42,COMPLETED,SUCCESS\n")
        self.assertEqual(self.exchange(port, "42,REQUEST,NONE,START_LOGGING\n"), "42,COMPLETED,SUCCESS\n")
        self.assertEqual(self.exchange(port, "2,REQUEST,NONE\n"), "2,REJECTED,INVALID_REQUEST\n")
        self.assertEqual(self.exchange(port, "3,ACCEPTED,NONE\nRTC GET\n4,REQUEST,NONE,BAD\n"), "")
        self.assertEqual(port.posted, [Command.START_LOGGING])


if __name__ == "__main__":
    unittest.main()
