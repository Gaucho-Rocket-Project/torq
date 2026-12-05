"""daq_protocol against the firmware's own cases (shared/protocols/tests/demo_protocol_test.cpp)."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import daq_protocol as proto                                 # noqa: E402
from daq_protocol import Command, Message, MessageType, Result  # noqa: E402

VALID = [
    "1,REQUEST,NONE",
    "1,ACCEPTED,NONE",
    "1,COMPLETED,SUCCESS",
    "2,FAILED,INTERNAL_ERROR",
    "3,REJECTED,INVALID_STATE",
    "4294967295,REQUEST,NONE",
    "1,REQUEST,NONE\r\n",
    "42,REQUEST,NONE,START_LOGGING\n",
    "43,REQUEST,NONE,STOP_LOGGING\r\n",
    "44,REQUEST,NONE,EJECT_SD\n",
]
INVALID = [
    "abc,REQUEST,NONE", "-1,REQUEST,NONE", "+1,REQUEST,NONE", "4294967296,REQUEST,NONE",
    ",REQUEST,NONE",
    "1,INVALID,NONE", "1,REQUEST,INVALID", "1,REQUEST,SUCCESS", "1,COMPLETED,NONE",
    "1,FAILED,SUCCESS",
    "", "1", "1,REQUEST", "1,,NONE", "1,REQUEST,", "1,REQUEST,NONE,EXTRA",
    "1,REQUEST,NONE garbage", "1,REQUEST,NONE\nEXTRA", " 1,REQUEST,NONE", "1,REQUEST,NONE,",
    "1,REQUEST,NONE,NONE", "1,REQUEST,NONE,START_LOGGING,EXTRA", "1,ACCEPTED,NONE,START_LOGGING",
    "1,COMPLETED,SUCCESS,EJECT_SD", "1,REQUEST,,START_LOGGING",
    "1,REQUEST,NONE,START_LOGGING garbage",
    "42,REQUEST,NONE,BAD_COMMAND",
    # Python-side extras: one terminator only, CR without LF, embedded NUL, too long.
    "1,REQUEST,NONE\n\n", "1,REQUEST,NONE\r", "5,REQUEST,NONE,START_LOGGING\0bad\n",
    "1,REQUEST,NONE," + "X" * 130,
]


class ProtocolTests(unittest.TestCase):
    def test_valid_frames(self):
        for text in VALID:
            with self.subTest(text=text):
                self.assertIsNotNone(proto.decode(text))

    def test_invalid_frames(self):
        for text in INVALID:
            with self.subTest(text=text):
                self.assertIsNone(proto.decode(text))

    def test_decoded_fields(self):
        self.assertEqual(proto.decode(b"42,REQUEST,NONE,START_LOGGING\n"),
                         Message(42, MessageType.REQUEST, Result.NONE, Command.START_LOGGING))
        self.assertEqual(proto.decode(b"7,REJECTED,INVALID_STATE\n"),
                         Message(7, MessageType.REJECTED, Result.INVALID_STATE))

    def test_round_trips(self):
        for message in (
                proto.request(42, Command.START_LOGGING), proto.request(43, Command.STOP_LOGGING),
                proto.request(44, Command.EJECT_SD), Message(1, MessageType.REQUEST),
                Message(2, MessageType.ACCEPTED), Message(3, MessageType.COMPLETED, Result.SUCCESS),
                Message(4, MessageType.FAILED, Result.INTERNAL_ERROR),
                Message(5, MessageType.REJECTED, Result.INVALID_STATE)):
            with self.subTest(message=message):
                self.assertEqual(proto.decode(proto.encode(message)), message)

    def test_encoding_matches_the_firmware(self):
        self.assertEqual(proto.encode(proto.request(42, Command.START_LOGGING)),
                         b"42,REQUEST,NONE,START_LOGGING\n")
        self.assertEqual(proto.encode(Message(42, MessageType.ACCEPTED)), b"42,ACCEPTED,NONE\n")

    def test_encoder_refuses_what_the_firmware_refuses(self):
        for bad in (Message(1, MessageType.ACCEPTED, Result.NONE, Command.START_LOGGING),
                    Message(1, MessageType.REQUEST, Result.SUCCESS),
                    Message(-1, MessageType.REQUEST), Message(2 ** 32, MessageType.REQUEST)):
            with self.subTest(message=bad):
                with self.assertRaises(proto.ProtocolError):
                    proto.encode(bad)

    def test_heartbeat_line(self):
        self.assertTrue(proto.is_heartbeat(b"heartbeat\r\n"))
        self.assertTrue(proto.is_heartbeat(b"heartbeat\n"))
        self.assertFalse(proto.is_heartbeat(b"heartbeats\n"))
        self.assertIsNone(proto.decode(b"heartbeat\r\n"))


if __name__ == "__main__":
    unittest.main()
