"""sensors.py: DAQ_SENSORS / DAQ_LOAD_CELL parsing, settings, status texts, CSV."""
import csv
import os
import sys
import tempfile
import unittest
from datetime import datetime

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import gse_mavlink as mav                                    # noqa: E402
import sensors as SN                                         # noqa: E402

BOARD = mav.MAVLink(None, srcSystem=1, srcComponent=1)


def parse(msg):
    m = mav.MAVLink(None, 250, 1)
    return m.parse_buffer(msg.pack(BOARD))[0]


def sensors_msg(seq=1, pressure=(4000, 12000, 3000, 21000), p_valid=0b1011, tc_enabled=0b0111,
                tc_valid=0b0011, faults=(0, 0, 0x01, 0), accel_flags=1, logging=0):
    return parse(BOARD.daq_sensors_encode(
        seq, 5000, 4990, 4995, 4998, [21500, -3250, 0, 0], [22000, 22100, 22200, 0],
        list(pressure), [10, -20, 1000], [645, 1936, 484, 3388], [2, -5, 250], list(faults),
        tc_enabled, tc_valid, 0b0111, 0b0111, p_valid, accel_flags, logging))


def load_msg(flags=0b1011, force_mn=150250, error=0, seq=1):
    return parse(BOARD.daq_load_cell_encode(seq, 5000, 4997, 315000, 93870, force_mn, error, flags))


class Clock:
    def __init__(self):
        self.t = 0.0

    def __call__(self):
        return self.t


class ParsingTests(unittest.TestCase):
    def test_invalid_values_are_none_not_zero(self):
        s = SN.SensorSnapshot.from_message(sensors_msg(), 0.0)
        self.assertEqual(s.temp_c, [21.5, -3.25, None, None])
        self.assertEqual(s.pressure_ua, [4000, 12000, None, 21000])
        self.assertEqual(s.pressure_raw[2], None)
        self.assertEqual(s.tc_fault, [0, 0, 1, None])
        self.assertEqual(s.tc_enabled, [True, True, True, False])
        self.assertEqual(s.accel_mg, [10, -20, 1000])
        self.assertIsNone(SN.SensorSnapshot.from_message(sensors_msg(accel_flags=2), 0).accel_mg)

    def test_load_cell_flags(self):
        s = SN.LoadSnapshot.from_message(load_msg(), 0.0)
        self.assertEqual((s.raw, s.input_uv, s.force_n, s.enabled), (315000, 93870, 150.25, True))
        s = SN.LoadSnapshot.from_message(load_msg(flags=0b1001), 0.0)
        self.assertIsNone(s.force_n, "uncalibrated: force not valid")
        s = SN.LoadSnapshot.from_message(load_msg(flags=0b1000), 0.0)
        self.assertIsNone(s.raw)


class SettingsTests(unittest.TestCase):
    def test_ranges_start_unset(self):
        s = SN.SensorSettings()
        self.assertFalse(any(ch.has_range for ch in s.pressure))
        self.assertEqual(s.validate(), [])
        self.assertEqual((s.p_label(0), s.tc_label(0), s.load_label()), ("P0", "TC1", "Load cell"))

    def test_validation(self):
        s = SN.SensorSettings()
        s.pressure[1] = SN.PressureChannel("Tank", 0.0, None)
        s.pressure[2] = SN.PressureChannel("", 100.0, 50.0)
        errs = s.validate()
        self.assertIn("P1: fill in both psi values, or leave both empty", errs)
        self.assertIn("P2: psi at 20 mA must be greater than psi at 4 mA", errs)

    def test_round_trip_and_bad_input(self):
        s = SN.SensorSettings()
        s.pressure[0] = SN.PressureChannel("Tank (N2O)", 0.0, 1600.0)
        s.tc_names[3] = "Spare"
        s.load_name = "Thrust"
        s.temp_unit = "F"
        again = SN.SensorSettings.from_dict(s.to_dict())
        self.assertEqual(again, s)
        self.assertEqual(SN.SensorSettings.from_dict({"pressure": [{"min_psi": 5}]}), SN.SensorSettings())
        self.assertEqual(SN.SensorSettings.from_dict(None), SN.SensorSettings())


class StateTests(unittest.TestCase):
    def setUp(self):
        self.clock = Clock()
        self.st = SN.SensorState(clock=self.clock)

    def test_psi_only_with_a_range(self):
        self.st.handle_sensors(sensors_msg())
        self.assertIsNone(self.st.psi(1, 12000))
        self.assertEqual(self.st.pressure_status(1), ("ok (no psi range set)", "none"))
        self.st.settings.pressure[1] = SN.PressureChannel("", 0.0, 1600.0)
        self.assertEqual(self.st.psi(1, 12000), 800.0)
        self.assertEqual(self.st.psi(1, 4000), 0.0)
        self.assertEqual(self.st.pressure_status(1), ("ok", "ok"))

    def test_pressure_status(self):
        self.st.handle_sensors(sensors_msg(pressure=(4000, 19000, 3000, 21000)))
        self.st.settings.pressure[1] = SN.PressureChannel("", 0.0, 1000.0)
        self.assertEqual(self.st.pressure_status(2), ("NO READING", "bad"))
        self.assertIn("ABOVE 20 mA", self.st.pressure_status(3)[0])
        self.assertIn("NEAR MAX (94% of range)", self.st.pressure_status(1)[0])
        self.st.handle_sensors(sensors_msg(seq=2, pressure=(3000, 0, 0, 0), p_valid=0b0001))
        self.assertIn("BELOW 4 mA", self.st.pressure_status(0)[0])

    def test_thermocouple_status(self):
        self.st.handle_sensors(sensors_msg())
        self.assertEqual(self.st.tc_status(0), ("ok", "ok"))
        self.assertEqual(self.st.tc_status(2), ("FAULT 0x01: open circuit", "bad"))
        self.assertEqual(self.st.tc_status(3), ("disabled", "none"))
        self.st.settings.temp_unit = "F"
        self.assertAlmostEqual(self.st.temp(100.0), 212.0)

    def test_stale_after_3_seconds(self):
        self.assertEqual(self.st.pressure_status(0), ("no data", "none"))
        self.st.handle_sensors(sensors_msg())
        self.clock.t = 3.5
        self.assertIsNone(self.st.fresh())
        self.assertEqual(self.st.tc_status(0), ("STALE (4 s)", "bad"))

    def test_load_status(self):
        cases = [(load_msg(), ("ok", "ok")),
                 (load_msg(flags=0b1001), ("uncalibrated (shows mV)", "none")),
                 (load_msg(flags=0b0000), ("disabled (loadcell.ini)", "none")),
                 (load_msg(flags=0b1101), ("SATURATED - ADC at its rail", "bad")),
                 (load_msg(flags=0b1000, error=-116), ("ERROR -116 (DAQ errno)", "bad"))]
        for msg, expected in cases:
            with self.subTest(expected):
                self.st.handle_load(msg)
                self.assertEqual(self.st.load_status(), expected)

    def test_sequence_gaps_and_restarts(self):
        for seq in (1, 2, 5, 6, 1):
            self.st.handle_sensors(sensors_msg(seq=seq))
        self.assertEqual((self.st.missed, self.st.restarts), (2, 1))
        self.assertEqual(len(self.st.history), 5)

    def test_history_keeps_the_chart_window(self):
        for i in range(200):
            self.clock.t = float(i)
            self.st.handle_sensors(sensors_msg(seq=i + 1))
        self.assertLessEqual(len(self.st.history), SN.HISTORY_S + 1)

    def test_summary_line(self):
        snap = self.st.handle_sensors(sensors_msg(logging=1))
        line = self.st.summary(snap)
        self.assertIn("P0 4.00 mA", line)
        self.assertIn("P2 - mA", line)
        self.assertIn("TC3 - C", line)
        self.assertIn("logging 1", line)


class CsvTests(unittest.TestCase):
    def test_rows(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = SN.SensorCsv(tmp, sim=True, now=lambda: datetime(2026, 12, 5, 10, 0, 0))
            path = out.open()
            self.assertTrue(path.endswith("sensors-20261205-100000-sim.csv"))
            settings = SN.SensorSettings()
            settings.pressure[1] = SN.PressureChannel("Tank", 0.0, 1600.0)
            out.write_sensors(SN.SensorSnapshot.from_message(sensors_msg(), 0), settings)
            out.write_load(SN.LoadSnapshot.from_message(load_msg(), 0))
            out.close()
            with open(path, newline="", encoding="utf-8") as f:
                rows = list(csv.DictReader(f))
            again = SN.SensorCsv(tmp, sim=True, now=lambda: datetime(2026, 12, 5, 10, 0, 0))
            self.assertTrue(again.open().endswith("-sim-2.csv"))
            again.close()
        self.assertEqual(len(rows), 2)
        s, load = rows
        self.assertEqual((s["message"], s["p1_ua"], s["p1_psi"], s["p1_range_psi"]),
                         ("DAQ_SENSORS", "12000", "800.00", "0-1600"))
        self.assertEqual((s["p0_psi"], s["p2_ua"], s["tc3_c"], s["tc3_fault"]), ("", "", "", "1"))
        self.assertEqual((load["message"], load["load_force_n"], load["p0_ua"]),
                         ("DAQ_LOAD_CELL", "150.25", ""))


if __name__ == "__main__":
    unittest.main()
