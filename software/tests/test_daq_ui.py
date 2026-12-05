"""Offscreen window tests: DAQ logging, IGN, sensors and the session files, against the
simulated board and DAQ; skipped without Qt."""
import csv
import os
import socket
import sys
import tempfile
import time
import unittest

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
try:
    from PySide6.QtCore import QSettings
    from PySide6.QtWidgets import QApplication
    from daq_control import Action, Stage
    from ground_controller import MainWindow
    from relay_control import Output
    from sensor_panel import SensorSettingsDialog
    from sensors import PressureChannel
    from torq_link import Endpoints
except ImportError:
    QApplication = None


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


@unittest.skipUnless(QApplication, "PySide6 or native Qt libraries not installed")
class WindowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.store = QSettings(os.path.join(self.tmp.name, "s.ini"), QSettings.IniFormat)
        self.store.setValue("log/folder", os.path.join(self.tmp.name, "logs"))
        self.windows = []

    def tearDown(self):
        for w in self.windows:
            if w.connected:
                w.disconnect_link()
            w.close()
        self.tmp.cleanup()

    def window(self, loss=0.0, daq=True, daq_timeout_s=30.0, connect=True):
        ep = Endpoints("127.0.0.1", free_port(), "127.0.0.1", free_port())
        w = MainWindow(sim=True, sim_loss=loss, store=self.store, sim_endpoints=ep,
                       sim_daq=daq, sim_daq_timeout_s=daq_timeout_s)
        w.confirm = lambda title, text: True
        self.windows.append(w)
        if connect:
            self.assertTrue(w.connect_link())
        return w

    def pump(self, seconds, until=None):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.app.processEvents()
            if until and until():
                return True
            time.sleep(0.005)
        return False

    def ready(self, w):
        """Board heartbeat, relay status and DAQ readings all in."""
        self.assertTrue(self.pump(3, lambda: w.board_ok() and w.relay.status is not None
                                  and w.sensors.latest is not None))
        w.update_view()

    # ------------------------------------------------------------------ DAQ
    def test_daq_buttons_need_a_fresh_board_heartbeat(self):
        w = self.window()
        w.update_view()
        self.assertFalse(w.daq_buttons[Action.START].isEnabled())
        self.ready(w)
        self.assertTrue(w.daq_buttons[Action.START].isEnabled())
        self.assertFalse(w.daq_retry.isEnabled())

    def test_daq_sequence(self):
        w = self.window()
        self.ready(w)
        w.daq_buttons[Action.START].click()
        w.update_view()
        self.assertFalse(w.daq_buttons[Action.EJECT].isEnabled(), "one request at a time")
        self.assertTrue(w.daq_retry.isEnabled())
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        self.assertTrue(self.pump(2, lambda: w.sensors.latest.logging))
        w.update_view()
        self.assertIn("Start logging: COMPLETED", w.daq_request_label.text())
        self.assertIn("DAQ SD logging (from its readings): ON", w.daq_state_label.text())
        asked = []
        w.confirm = lambda title, text: asked.append(text) or True
        w.daq_buttons[Action.EJECT].click()
        self.assertEqual(len(asked), 1, "Eject SD asks first")
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        w.update_view()
        self.assertIn("Eject SD: COMPLETED", w.daq_request_label.text())
        self.assertIn("safe to remove", w.daq_state_label.text())
        log = w.log_view.toPlainText()
        self.assertIn("START: QUEUED", log)
        self.assertIn("EJECT: COMPLETED,SUCCESS", log)

    def test_eject_cancelled_sends_nothing(self):
        w = self.window()
        self.ready(w)
        w.confirm = lambda title, text: False
        w.daq_buttons[Action.EJECT].click()
        self.assertFalse(w.daq.busy)
        self.assertEqual(w.daq.stats.requests, 0)
        self.assertIn("Eject SD cancelled", w.log_view.toPlainText())

    def test_no_daq_times_out_and_retry_is_manual(self):
        w = self.window(daq=False, daq_timeout_s=0.5)
        self.assertTrue(self.pump(3, lambda: w.board_ok()))
        w.update_view()
        w.daq_buttons[Action.START].click()
        self.assertTrue(self.pump(3, lambda: w.daq.pending.stage is Stage.TIMEOUT))
        w.update_view()
        self.assertIn("TIMEOUT", w.daq_request_label.text())
        self.assertEqual(w.daq.stats.transmissions, 1, "never resent by itself")
        w.sim_board.daq.connected = True
        w.daq_retry.click()
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        self.assertEqual(w.daq.last.stage, Stage.COMPLETED)
        self.assertEqual(w.daq.stats.transmissions, 2)

    def test_disconnect_while_waiting_is_unknown(self):
        w = self.window(daq=False)
        self.ready_board_only(w)
        w.daq_buttons[Action.STOP].click()
        w.disconnect_link()
        w.update_view()
        self.assertIn("outcome unknown", w.daq_request_label.text())

    def ready_board_only(self, w):
        self.assertTrue(self.pump(3, lambda: w.board_ok()))
        w.update_view()

    def test_request_ids_persist_across_sessions(self):
        w = self.window()
        self.ready(w)
        first = w.daq.request(Action.START).request_id
        w.disconnect_link()
        w.connect_link()
        second = w.daq.request(Action.STOP).request_id
        self.assertGreater(second, first)
        self.assertEqual(int(self.store.value("daq/last_request_id")), second)

    # ------------------------------------------------------------------ IGN
    def test_ign_needs_arm_and_confirmation_and_disarms(self):
        w = self.window()
        self.ready(w)
        self.assertFalse(w.ign_fire.isEnabled())
        self.assertIn("not armed", w.ign_gate_label.text())
        w.ign_arm.click()
        w.update_view()
        self.assertTrue(w.ign_fire.isEnabled())
        self.assertEqual(w.ign_arm.text(), "ARMED")
        asked = []
        w.confirm = lambda title, text: asked.append(text) or True
        w.ign_duration.setValue(300)
        w.ign_fire.click()
        self.assertIn("300 ms", asked[0])
        self.assertTrue(self.pump(2, lambda: w.relay.known_state() is Output.ON))
        w.update_view()
        self.assertFalse(w.relay.armed, "ARM is good for one IGN")
        self.assertFalse(w.ign_fire.isEnabled())
        self.assertIn("ON - ", w.ign_state_label.text())
        self.assertEqual(w.sim_board.relay.pulses, [300])
        self.assertTrue(self.pump(3, lambda: w.relay.known_state() is Output.OFF))

    def test_ign_cancelled_disarms_and_sends_nothing(self):
        w = self.window()
        self.ready(w)
        w.ign_arm.click()
        w.confirm = lambda title, text: False
        w.ign_fire.click()
        self.assertFalse(w.relay.armed)
        self.pump(0.3)
        self.assertEqual(w.sim_board.relay.pulses, [])

    def test_turn_off_now_cuts_the_pulse(self):
        w = self.window()
        self.ready(w)
        w.ign_duration.setValue(60000)
        w.ign_arm.click()
        w.ign_fire.click()
        self.assertTrue(self.pump(2, lambda: w.relay.known_state() is Output.ON))
        w.update_view()
        self.assertTrue(w.ign_off.isEnabled())
        w.ign_off.click()
        self.assertTrue(self.pump(2, lambda: w.relay.known_state() is Output.OFF))
        self.assertEqual(w.sim_board.relay.output, 0)

    def test_escape_disarms(self):
        from PySide6.QtCore import Qt
        from PySide6.QtTest import QTest
        w = self.window()
        self.ready(w)
        w.ign_arm.click()
        QTest.keyClick(w, Qt.Key_Escape)
        self.assertFalse(w.relay.armed)

    def test_closing_the_window_sends_off(self):
        w = self.window()
        self.ready(w)
        w.ign_duration.setValue(60000)
        w.ign_arm.click()
        w.ign_fire.click()
        self.assertTrue(self.pump(2, lambda: w.relay.known_state() is Output.ON))
        sent, send = [], w.link.send_relay_control
        w.link.send_relay_control = lambda token, ms: sent.append(ms) or send(token, ms)
        w.close()
        self.assertEqual(sent, [0], "an OFF went out before the link closed")
        self.assertIn("Window closing: sending IGN OFF", w.log_view.toPlainText())

    def test_ign_unavailable_without_connection(self):
        w = self.window(connect=False)
        w.update_view()
        self.assertFalse(w.ign_arm.isEnabled())
        self.assertFalse(w.ign_off.isEnabled())

    # -------------------------------------------------------------- sensors
    def test_sensor_table_without_ranges_shows_ma(self):
        w = self.window()
        self.ready(w)
        rows = w.sensor_panel.rows
        self.assertTrue(rows["P1"]["now"].text().endswith(" mA"))
        self.assertEqual(rows["P1"]["detail"].text(), "no range")
        self.assertIn("BELOW 4 mA", rows["P2"]["status"].text())
        self.assertIn("FAULT 0x01: open circuit", rows["TC3"]["status"].text())
        self.assertEqual(rows["TC3"]["now"].text(), "-", "invalid is '-', never 0")
        self.assertEqual(rows["TC4"]["status"].text(), "disabled")
        self.assertTrue(rows["LOAD"]["now"].text().endswith(" N"))
        self.assertIn("DAQ: alive", w.daq_label.text())

    def test_ranges_dialog_and_psi(self):
        w = self.window()
        self.ready(w)
        dlg = SensorSettingsDialog(w.sensors.settings, w)
        name, lo, hi = dlg.p_rows[1]
        name.setText("Tank")
        lo.setText("0")
        self.assertFalse(dlg.save(), "one psi value alone is refused")
        self.assertIn("fill in both", dlg.error.text())
        hi.setText("1600")
        self.assertTrue(dlg.save())
        self.assertEqual(w.sensor_panel.apply_settings(dlg.result_settings), [])
        w.update_view()
        row = w.sensor_panel.rows["P1"]
        self.assertEqual(row["name"].text(), "P1 Tank")
        self.assertTrue(row["now"].text().endswith(" psi"))
        self.assertIn("0-1600 psi", row["detail"].text())
        self.assertIn("P1: 'Tank' 0-1600 psi (was '' no range)", w.log_view.toPlainText())
        again = self.window(connect=False)
        self.assertEqual(again.sensors.settings.pressure[1], PressureChannel("Tank", 0.0, 1600.0),
                         "remembered")

    def test_sensor_data_goes_stale(self):
        w = self.window()
        self.ready(w)
        w.sim_board.daq.connected = False
        self.assertTrue(self.pump(5, lambda: w.sensors.fresh() is None))
        self.pump(0.2)
        w.update_view()
        self.assertIn("STALE", w.sensor_panel.link_label.text())
        self.assertIn("DAQ: LOST", w.daq_label.text())
        self.assertEqual(w.sensor_panel.rows["TC1"]["now"].text(), "-")
        self.assertIn("DAQ sensor data LOST", w.log_view.toPlainText())

    # ---------------------------------------------------------------- files
    def test_session_log_and_sensor_csv(self):
        w = self.window()
        self.ready(w)
        path = w.session_log.path
        self.assertTrue(self.pump(2.5, lambda: w.sensors.received >= 2))
        csv_path = w.sensor_csv.path
        self.assertTrue(os.path.basename(csv_path).startswith("sensors-"))
        w.close()
        with open(path, encoding="utf-8") as f:
            content = f.read()
        self.assertIn("LOG   Session started", content)
        self.assertIn("SENS  seq ", content)
        self.assertIn("LOAD  seq ", content)
        self.assertIn("Session log closed (window closed)", content)
        with open(csv_path, newline="", encoding="utf-8") as f:
            rows = list(csv.DictReader(f))
        kinds = {r["message"] for r in rows}
        self.assertEqual(kinds, {"DAQ_SENSORS", "DAQ_LOAD_CELL"})

    def test_turning_logging_off_closes_both_files(self):
        w = self.window()
        self.ready(w)
        self.assertIsNotNone(w.sensor_csv)
        w.session_log_check.setChecked(False)
        self.assertIsNone(w.session_log)
        self.assertIsNone(w.sensor_csv)
        received = w.sensors.received
        self.assertTrue(self.pump(2, lambda: w.sensors.received > received))
        self.assertIsNone(w.sensor_csv, "no CSV while logging is off")

    def test_unwritable_folder_turns_logging_off(self):
        blocker = os.path.join(self.tmp.name, "a_file")
        open(blocker, "w").close()
        self.store.setValue("log/folder", os.path.join(blocker, "logs"))
        w = self.window(connect=False)
        self.assertIsNone(w.session_log)
        self.assertFalse(w.session_log_check.isChecked())
        self.assertIn("Session log: can't write", w.log_view.toPlainText())


if __name__ == "__main__":
    unittest.main()
