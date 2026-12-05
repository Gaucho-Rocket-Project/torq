"""GSE_STATUS (protocols/gse.xml): the parser and the simulated board.

The window no longer shows GSE_STATUS; the parser still decodes it, so the
message arrives as GSE_STATUS rather than BAD_DATA if the firmware sends it.
"""
import os
import re
import socket
import sys
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "src"))
from pymavlink.dialects.v20 import common as mavlink2      # noqa: E402

import gse_dialect                                          # noqa: E402
from gse_dialect import gse_status_encode                   # noqa: E402
from sim_board import SimBoard                              # noqa: E402
from torq_link import Endpoints, MavlinkUdpLink             # noqa: E402

HEADER = os.path.join(HERE, "..", "..", "generated", "mavlink", "gse", "mavlink_msg_gse_status.h")


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def parser():
    mav = mavlink2.MAVLink(None, srcSystem=250, srcComponent=1)
    mav.robust_parsing = True
    return mav


class DialectTests(unittest.TestCase):
    @unittest.skipUnless(os.path.exists(HEADER), "torq's generated MAVLink headers not present")
    def test_matches_the_firmware_header(self):
        with open(HEADER, encoding="utf-8") as f:
            text = f.read()

        def define(name):
            return int(re.search(rf"#define {name}\s+(\d+)", text).group(1))

        self.assertEqual(define("MAVLINK_MSG_ID_GSE_STATUS"), gse_dialect.MAVLINK_MSG_ID_GSE_STATUS)
        self.assertEqual(define("MAVLINK_MSG_ID_GSE_STATUS_LEN"), gse_dialect.GSE_STATUS_LEN)
        self.assertEqual(define("MAVLINK_MSG_ID_GSE_STATUS_CRC"), gse_dialect.GSE_STATUS_CRC_EXTRA)
        self.assertEqual(gse_dialect.MAVLink_gse_status_message.unpacker.size,
                         gse_dialect.GSE_STATUS_LEN)

    def test_round_trip(self):
        board = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)
        data = gse_status_encode(123456, 651.25, 3).pack(board)
        msgs = parser().parse_buffer(data)
        self.assertEqual(len(msgs), 1)
        msg = msgs[0]
        self.assertEqual(msg.get_type(), "GSE_STATUS")
        self.assertEqual((msg.time_boot_ms, msg.pressure_psi, msg.system_state), (123456, 651.25, 3))
        self.assertEqual((msg.get_srcSystem(), msg.get_srcComponent()), (1, 1))

    def test_corrupted_frame_is_rejected(self):
        data = bytearray(gse_status_encode(1, 2.0, 0).pack(mavlink2.MAVLink(None, 1, 1)))
        data[12] ^= 0xFF
        msgs = parser().parse_buffer(bytes(data)) or []
        self.assertFalse([m for m in msgs if m.get_type() == "GSE_STATUS"])


class LinkTests(unittest.TestCase):
    def pair(self, status_hz):
        gp, bp = free_port(), free_port()
        link = MavlinkUdpLink(Endpoints("127.0.0.1", gp, "127.0.0.1", bp))
        link.open()
        board = SimBoard(board=("127.0.0.1", bp), ground=("127.0.0.1", gp), status_hz=status_hz)
        board.open()
        self.addCleanup(link.close)
        self.addCleanup(board.close)
        return link, board

    def collect(self, link, board, seconds):
        received = []
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            board.poll()
            received += link.poll()
            time.sleep(0.002)
        return [m for m in received if m.get_type() == "GSE_STATUS"]

    def test_link_receives_gse_status_from_the_board(self):
        link, board = self.pair(status_hz=20)
        status = self.collect(link, board, 0.5)
        self.assertGreaterEqual(len(status), 5)
        self.assertAlmostEqual(status[-1].pressure_psi, 650.0, delta=5)
        times = [m.time_boot_ms for m in status]
        self.assertEqual(times, sorted(times), "time_boot_ms counts up")

    def test_torq_main_default_sends_none(self):
        link, board = self.pair(status_hz=0)
        self.assertEqual(self.collect(link, board, 0.3), [])
        self.assertEqual(board.status_sent, 0)


if __name__ == "__main__":
    unittest.main()
