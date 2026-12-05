"""gse_mavlink.py (generated) against protocols/gse.xml and the firmware's C headers.

If one of these fails, gse.xml changed: run python tools/generate_dialect.py.
"""
import glob
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "src"))
import gse_mavlink as mav                                   # noqa: E402

XML = os.path.join(HERE, "..", "..", "protocols", "gse.xml")
HEADERS = os.path.join(HERE, "..", "..", "generated", "mavlink", "gse")
APP_MESSAGES = ("GSE_STATUS", "DAQ_SENSORS", "DAQ_CONTROL", "DAQ_CONTROL_ACK",
                "GSE_RELAY_CONTROL", "GSE_RELAY_STATUS", "DAQ_LOAD_CELL")


def module_message(name):
    return mav.mavlink_map[getattr(mav, f"MAVLINK_MSG_ID_{name}")]


def parser():
    m = mav.MAVLink(None, srcSystem=250, srcComponent=1)
    m.robust_parsing = True
    return m


class GeneratedDialectTests(unittest.TestCase):
    def test_has_every_message_the_app_uses(self):
        for name in APP_MESSAGES:
            self.assertEqual(module_message(name).msgname, name)

    @unittest.skipUnless(os.path.exists(XML), "protocols/gse.xml not present")
    def test_matches_protocols_gse_xml(self):
        from pymavlink.generator import mavparse
        xml = mavparse.MAVXML(XML, "2.0")
        for m in xml.message:
            with self.subTest(m.name):
                cls = mav.mavlink_map.get(m.id)
                self.assertIsNotNone(cls, f"{m.name} missing: run tools/generate_dialect.py")
                self.assertEqual((cls.msgname, cls.crc_extra, cls.unpacker.size),
                                 (m.name, m.crc_extra, m.wire_length))
        missing = [n for n in APP_MESSAGES if n not in {m.name for m in xml.message}]
        if missing:
            self.skipTest("protocols/gse.xml in this checkout is older than the app's dialect "
                          f"(no {', '.join(missing)}): merge torq's daq_connection branch")

    def test_matches_the_firmware_headers(self):
        headers = glob.glob(os.path.join(HEADERS, "mavlink_msg_*.h"))
        if not headers:
            self.skipTest("torq's generated MAVLink headers not present")
        for path in headers:
            with open(path, encoding="utf-8") as f:
                text = f.read()
            name = re.search(r"#define MAVLINK_MSG_ID_([A-Z0-9_]+) (\d+)", text).group(1)

            def define(suffix):
                return int(re.search(rf"#define MAVLINK_MSG_ID_{name}{suffix}\s+(\d+)", text).group(1))

            with self.subTest(name):
                cls = module_message(name)
                self.assertEqual(cls.id, define(""))
                self.assertEqual(cls.unpacker.size, define("_LEN"))
                self.assertEqual(cls.crc_extra, define("_CRC"))


class RoundTripTests(unittest.TestCase):
    def setUp(self):
        self.board = mav.MAVLink(None, srcSystem=1, srcComponent=1)

    def one(self, msg):
        out = parser().parse_buffer(msg.pack(self.board))
        self.assertEqual(len(out), 1)
        return out[0]

    def test_daq_control_ack(self):
        m = self.one(self.board.daq_control_ack_encode(
            4000000000, 250, 1, mav.DAQ_CONTROL_ACTION_EJECT, mav.DAQ_CONTROL_STAGE_COMPLETED,
            mav.DAQ_CONTROL_RESULT_SUCCESS))
        self.assertEqual((m.get_type(), m.request_id, m.action, m.stage, m.result),
                         ("DAQ_CONTROL_ACK", 4000000000, 3, 2, 1))

    def test_relay_status(self):
        m = self.one(self.board.gse_relay_status_encode(0xFFFFFFFF, 7, 1234, 250, 1,
                                                         mav.RELAY_OUTPUT_STATE_ON, 0))
        self.assertEqual((m.next_token, m.request_token, m.remaining_ms, m.state),
                         (0xFFFFFFFF, 7, 1234, 1))

    def test_sensors_and_load_cell(self):
        m = self.one(self.board.daq_sensors_encode(
            9, 1000, 990, 995, 998, [21500, -1, 0, 0], [22000] * 4, [4000, 20000, 0, 12000],
            [0, 0, 1000], [645, 3227, 0, 1936], [0, 0, 250], [0, 0, 1, 0],
            0b0111, 0b0011, 0b0111, 0b0111, 0b1111, 1, 1))
        self.assertEqual((m.get_type(), list(m.temperature_mc[:2]), list(m.pressure_ua)),
                         ("DAQ_SENSORS", [21500, -1], [4000, 20000, 0, 12000]))
        m = self.one(self.board.daq_load_cell_encode(9, 1000, 997, -8388608, -2500000, 0, -116, 0b0101))
        self.assertEqual((m.raw, m.input_uv, m.error, m.flags), (-8388608, -2500000, -116, 5))

    def test_corrupted_frame_is_rejected(self):
        data = bytearray(self.board.daq_control_ack_encode(1, 250, 1, 1, 0, 0).pack(self.board))
        data[12] ^= 0xFF
        msgs = parser().parse_buffer(bytes(data)) or []
        self.assertFalse([m for m in msgs if m.get_type() == "DAQ_CONTROL_ACK"])


if __name__ == "__main__":
    unittest.main()
