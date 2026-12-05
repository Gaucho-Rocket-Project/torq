"""SessionLog: file naming, line format, flushing."""
import os
import sys
import tempfile
import unittest
from datetime import datetime

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
from session_log import SessionLog                           # noqa: E402

FIXED = datetime(2026, 12, 4, 15, 29, 19, 42000)


class SessionLogTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)

    def test_name_format_and_flush(self):
        log = SessionLog(os.path.join(self.tmp.name, "new", "folder"), now=lambda: FIXED)
        path = log.open()
        self.assertEqual(os.path.basename(path), "session-20261204-152919.log")
        log.write("LOG", "Servo 1 -> 1500 µs")
        log.write("DAQ<", "1,ACCEPTED,NONE")
        with open(path, encoding="utf-8") as f:       # readable before close: flushed
            self.assertEqual(f.read(),
                             "2026-12-04 15:29:19.042  LOG   Servo 1 -> 1500 µs\n"
                             "2026-12-04 15:29:19.042  DAQ<  1,ACCEPTED,NONE\n")
        log.close()
        self.assertFalse(log.is_open)

    def test_same_second_gets_a_new_file(self):
        a = SessionLog(self.tmp.name, sim=True, now=lambda: FIXED)
        b = SessionLog(self.tmp.name, sim=True, now=lambda: FIXED)
        pa, pb = a.open(), b.open()
        self.assertTrue(pa.endswith("session-20261204-152919-sim.log"))
        self.assertTrue(pb.endswith("session-20261204-152919-sim-2.log"))
        a.close()
        b.close()

    def test_multiline_text_keeps_one_entry_per_line(self):
        log = SessionLog(self.tmp.name, now=lambda: FIXED)
        log.open()
        log.write("LOG", "first\nsecond")
        log.close()
        with open(log.path, encoding="utf-8") as f:
            self.assertEqual(len(f.read().splitlines()), 2)

    def test_write_before_open_does_nothing(self):
        SessionLog(self.tmp.name).write("LOG", "ignored")
        self.assertEqual(os.listdir(self.tmp.name), [])


if __name__ == "__main__":
    unittest.main()
