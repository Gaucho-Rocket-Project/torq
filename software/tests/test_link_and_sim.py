"""MavlinkUdpLink and SimBoard over real UDP on localhost."""
import os
import socket
import sys
import time
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import gse_mavlink as mavlink2                              # noqa: E402

from servo_commands import ServoCommander, RESULT_ACCEPTED, RESULT_DENIED  # noqa: E402
from sim_board import SimBoard                              # noqa: E402
from torq_link import (Endpoints, LinkError, MavlinkUdpLink,  # noqa: E402
                       DEFAULT_ENDPOINTS, bind_help)


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class Pair:
    """An app-side link and a simulated board on free localhost ports."""

    def __init__(self, servos=1, loss=0.0, seed=1):
        ground_port, board_port = free_port(), free_port()
        self.ep = Endpoints("127.0.0.1", ground_port, "127.0.0.1", board_port)
        self.link = MavlinkUdpLink(self.ep)
        self.link.open()
        self.board = SimBoard(board=("127.0.0.1", board_port), ground=("127.0.0.1", ground_port),
                              servo_count=servos, loss=loss, seed=seed)
        self.board.open()
        self.received = []

    def pump(self, seconds=0.05, until=None):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.board.poll()
            self.received += self.link.poll()
            if until and until():
                return True
            time.sleep(0.002)
        return False

    def close(self):
        self.link.close()
        self.board.close()


class LinkTests(unittest.TestCase):
    def setUp(self):
        self.p = None

    def tearDown(self):
        if self.p:
            self.p.close()

    def acks(self):
        return [m for m in self.p.received if m.get_type() == "COMMAND_ACK"]

    def test_board_heartbeat_reaches_the_app(self):
        self.p = Pair()
        self.assertTrue(self.p.pump(1.0, lambda: any(m.get_type() == "HEARTBEAT" for m in self.p.received)))
        hb = next(m for m in self.p.received if m.get_type() == "HEARTBEAT")
        self.assertEqual((hb.get_srcSystem(), hb.get_srcComponent()), (1, 1))

    def test_app_heartbeat_marks_the_ground_connected_on_the_board(self):
        self.p = Pair()
        self.assertFalse(self.p.board.ground_connected)
        self.assertTrue(self.p.link.send_heartbeat())
        self.assertTrue(self.p.pump(0.5, lambda: self.p.board.ground_connected))

    def test_set_servo_on_a_one_servo_board(self):
        self.p = Pair(servos=1)
        self.p.link.send_set_servo(1, 1800)
        self.p.link.send_set_servo(2, 1200)
        self.assertTrue(self.p.pump(1.0, lambda: len(self.acks()) == 2))
        a1, a2 = self.acks()
        self.assertEqual((a1.command, a1.result), (mavlink2.MAV_CMD_DO_SET_SERVO, RESULT_ACCEPTED))
        self.assertEqual(a2.result, RESULT_DENIED, "a board with one servo output")
        self.assertEqual(self.p.board.pulses_us, [1800])
        self.assertEqual((a1.target_system, a1.target_component), (250, 1))

    def test_four_servo_board_accepts_all(self):
        self.p = Pair(servos=4)
        for n in range(1, 5):
            self.p.link.send_set_servo(n, 1000 + n * 100)
        self.assertTrue(self.p.pump(1.0, lambda: len(self.acks()) == 4))
        self.assertTrue(all(a.result == RESULT_ACCEPTED for a in self.acks()))
        self.assertEqual(self.p.board.pulses_us, [1100, 1200, 1300, 1400])

    def test_board_firmware_checks(self):
        """Values the app never sends, checked against torq/main's rules."""
        self.p = Pair(servos=1)
        mav = self.p.link.mav
        sock = self.p.link._sock
        dest = (self.p.ep.remote_ip, self.p.ep.remote_port)
        sock.sendto(mav.command_long_encode(1, 1, 183, 0, 1, 1500.5, 0, 0, 0, 0, 0).pack(mav), dest)
        sock.sendto(mav.command_long_encode(1, 1, 183, 0, 1, 3000, 0, 0, 0, 0, 0).pack(mav), dest)
        sock.sendto(mav.command_long_encode(1, 1, 400, 0, 1, 0, 0, 0, 0, 0, 0).pack(mav), dest)
        sock.sendto(mav.command_long_encode(7, 1, 183, 0, 1, 1500, 0, 0, 0, 0, 0).pack(mav), dest)
        self.assertTrue(self.p.pump(1.0, lambda: len(self.acks()) == 3))
        self.p.pump(0.1)
        self.assertEqual([a.result for a in self.acks()],
                         [RESULT_DENIED, RESULT_DENIED, mavlink2.MAV_RESULT_UNSUPPORTED],
                         "non-integer or out of range -> DENIED (decode_servo_request), other "
                         "command -> UNSUPPORTED, wrong target system -> no reply")

    def test_board_ignores_other_source_addresses(self):
        self.p = Pair(servos=1)
        self.p.board.ground = ("127.0.0.9", self.p.ep.local_port)
        self.p.link.send_set_servo(1, 1500)
        self.p.pump(0.2)
        self.assertEqual(self.p.board.commands_received, 0)

    def test_commander_retries_through_packet_loss(self):
        self.p = Pair(servos=1, loss=0.5, seed=7)
        cmd = ServoCommander(self.p.link.send_set_servo, retry_interval_s=0.05)
        cmd.command(1, 1700)

        def step():
            for m in self.p.link.poll():
                if m.get_type() == "COMMAND_ACK":
                    cmd.handle_ack(m.command, m.result)
            cmd.tick()
            return not cmd.servo(1).pending

        end = time.monotonic() + 5
        done = False
        while time.monotonic() < end and not done:
            self.p.board.poll()
            done = step()
            time.sleep(0.002)
        self.assertTrue(done, "retries got through 50% loss")
        self.assertEqual(cmd.servo(1).result, RESULT_ACCEPTED)
        self.assertEqual(self.p.board.pulses_us, [1700])

    def test_bind_errors_explain_the_fix(self):
        taken = Pair()
        self.p = taken
        with self.assertRaises(LinkError) as ctx:
            MavlinkUdpLink(taken.ep).open()        # same local port again
        self.assertIn("already in use", str(ctx.exception))
        missing = Endpoints("192.0.2.123", 14550, "192.0.2.1", 14551)  # TEST-NET, not on this PC
        with self.assertRaises(LinkError) as ctx:
            MavlinkUdpLink(missing).open()
        self.assertIn("static IP", str(ctx.exception))
        self.assertIn("192.168.10.1", bind_help(DEFAULT_ENDPOINTS["direct"], OSError(10049, "x")))

    def of(self, kind):
        return [m for m in self.p.received if m.get_type() == kind]

    def test_default_board_has_four_servos_and_the_firmware_range(self):
        self.p = Pair(servos=4)
        self.p.link.send_set_servo(4, 500)
        self.p.link.send_set_servo(3, 2500)
        self.assertTrue(self.p.pump(1.0, lambda: len(self.acks()) == 2))
        self.assertEqual([a.result for a in self.acks()], [RESULT_ACCEPTED, RESULT_ACCEPTED])
        self.assertEqual(self.p.board.pulses_us, [None, None, 2500, 500])

    def test_relay_status_and_a_timed_pulse(self):
        self.p = Pair()
        self.assertTrue(self.p.pump(1.0, lambda: self.of("GSE_RELAY_STATUS")))
        status = self.of("GSE_RELAY_STATUS")[-1]
        self.assertEqual((status.target_system, status.target_component, status.state), (250, 1, 0))
        self.p.link.send_relay_control(status.next_token, 200)
        self.assertTrue(self.p.pump(1.0, lambda: any(m.request_token == status.next_token
                                                     for m in self.of("GSE_RELAY_STATUS"))))
        reply = [m for m in self.of("GSE_RELAY_STATUS") if m.request_token == status.next_token][0]
        self.assertEqual((reply.state, reply.result, reply.next_token),
                         (1, RESULT_ACCEPTED, (status.next_token + 1) & 0xFFFFFFFF))
        self.assertGreater(reply.remaining_ms, 100)
        self.p.pump(0.3)
        self.assertEqual(self.p.board.relay.output, 0, "the board turns it off by itself")
        self.assertEqual(self.p.board.relay.pulses, [200])

    def test_relay_and_daq_commands_from_another_system_are_ignored(self):
        self.p = Pair()
        stranger = mavlink2.MAVLink(None, srcSystem=7, srcComponent=1)
        sock, dest = self.p.link._sock, (self.p.ep.remote_ip, self.p.ep.remote_port)
        sock.sendto(stranger.gse_relay_control_encode(self.p.board.relay.next_token, 500, 1, 1)
                    .pack(stranger), dest)
        sock.sendto(stranger.daq_control_encode(5, 1, 1, 1).pack(stranger), dest)
        self.p.pump(0.3)
        self.assertEqual(self.p.board.relay.pulses, [])
        self.assertEqual(self.of("DAQ_CONTROL_ACK"), [])

    def test_daq_control_through_the_board(self):
        self.p = Pair()
        self.p.link.send_daq_control(77, mavlink2.DAQ_CONTROL_ACTION_START)
        self.assertTrue(self.p.pump(2.0, lambda: any(m.stage == mavlink2.DAQ_CONTROL_STAGE_COMPLETED
                                                     for m in self.of("DAQ_CONTROL_ACK"))))
        stages = [m.stage for m in self.of("DAQ_CONTROL_ACK")]
        self.assertEqual(stages, [0, 1, 2], "QUEUED, ACCEPTED, COMPLETED")
        ack = self.of("DAQ_CONTROL_ACK")[-1]
        self.assertEqual((ack.request_id, ack.action, ack.result, ack.target_system), (77, 1, 1, 250))

    def test_daq_readings_once_a_second(self):
        self.p = Pair()
        self.assertTrue(self.p.pump(1.5, lambda: self.of("DAQ_SENSORS") and self.of("DAQ_LOAD_CELL")))
        s, load = self.of("DAQ_SENSORS")[0], self.of("DAQ_LOAD_CELL")[0]
        self.assertEqual(s.sequence, load.sequence)
        self.assertEqual((s.get_srcSystem(), s.get_srcComponent()), (1, 1))

    def test_no_daq_no_readings(self):
        self.p = Pair()
        self.p.board.daq.connected = False
        self.p.pump(1.3)
        self.assertEqual(self.of("DAQ_SENSORS"), [])

    def test_send_without_open_and_poll_without_open(self):
        link = MavlinkUdpLink(DEFAULT_ENDPOINTS["sim"])
        self.assertFalse(link.send_set_servo(1, 1500))
        self.assertEqual(link.poll(), [])


if __name__ == "__main__":
    unittest.main()
