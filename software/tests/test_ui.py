"""Offscreen window tests against the simulated board; skipped without Qt."""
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
    from ground_controller import MainWindow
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

    def window(self, servos=1, loss=0.0, sim=True):
        ep = Endpoints("127.0.0.1", free_port(), "127.0.0.1", free_port())
        w = MainWindow(sim=sim, sim_servos=servos, sim_loss=loss, store=self.store,
                       sim_endpoints=ep)
        self.windows.append(w)
        return w

    def pump(self, seconds, until=None):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.app.processEvents()
            if until and until():
                return True
            time.sleep(0.005)
        return False

    def test_connects_and_sees_the_board(self):
        w = self.window()
        self.assertFalse(w.rows[0].send_button.isEnabled())
        self.assertTrue(w.connect_link())
        self.assertTrue(w.rows[0].send_button.isEnabled())
        self.assertTrue(self.pump(2, lambda: w.board_last_heartbeat is not None))
        self.assertTrue(self.pump(2, lambda: w.sim_board.ground_connected),
                        "the app's heartbeat (system 250) reaches the board")
        w.update_view()
        self.assertIn("Board: connected", w.board_label.text())
        self.assertIn("Board heartbeat received", w.log_view.toPlainText())

    def test_presets_only_set_the_value_until_send(self):
        w = self.window(servos=1)
        w.connect_link()
        w.rows[0].presets[2].click()                 # 2000 us
        self.assertEqual(w.rows[0].value.value(), 2000)
        self.assertEqual(w.rows[0].slider.value(), 2000)
        self.assertIsNone(w.commander.servo(1).commanded_us, "a preset alone sends nothing")
        self.assertEqual(w.commander.stats.transmissions, 0)
        w.rows[0].send_button.click()
        self.assertEqual(w.commander.servo(1).commanded_us, 2000)
        self.assertTrue(self.pump(2, lambda: not w.commander.servo(1).pending))
        w.rows[0].presets[0].click()                 # 1000 us set, not sent
        w.rows[3].presets[1].click()                 # servo 4 never sent: 1500 set
        w.update_view()
        self.assertIn("1000 µs set, not sent - press Send", w.rows[0].status.text())
        self.assertIn("1500 µs set, not sent - press Send", w.rows[3].status.text())
        self.assertNotIn("not sent", w.rows[1].status.text(), "untouched rows stay quiet")
        self.assertEqual(w.sim_board.pulses_us, [2000])
        w.rows[0].send_button.click()
        w.update_view()
        self.assertNotIn("not sent", w.rows[0].status.text())

    def test_send_and_servo2_is_denied_on_a_one_servo_board(self):
        w = self.window(servos=1)
        w.connect_link()
        w.rows[0].presets[2].click()                 # 2000 us
        w.rows[0].send_button.click()
        w.rows[1].presets[0].click()                 # 1000 us
        w.rows[1].send_button.click()
        self.assertTrue(self.pump(2, lambda: not w.commander.servo(1).pending
                                  and not w.commander.servo(2).pending))
        w.update_view()
        self.assertEqual(w.sim_board.pulses_us, [2000])
        self.assertIn("ACCEPTED", w.rows[0].status.text())
        self.assertIn("DENIED: the board refused servo 2", w.rows[1].status.text())
        self.assertEqual(w.rows[0].value.value(), 2000, "the preset updates the value box")
        self.assertEqual(w.rows[0].slider.value(), 2000)

    def test_four_servo_board(self):
        w = self.window(servos=4)
        w.connect_link()
        for row, us in zip(w.rows, (1100, 1200, 1300, 1400)):
            row.value.setValue(us)
            row.send_button.click()
        self.assertTrue(self.pump(2, lambda: all(not s.pending for s in w.commander.servos)))
        self.assertEqual(w.sim_board.pulses_us, [1100, 1200, 1300, 1400])

    def test_slider_and_value_stay_in_step_and_only_send_sends(self):
        w = self.window()
        w.connect_link()
        row = w.rows[0]
        row.slider.setValue(1730)
        self.assertEqual(row.value.value(), 1730)
        row.value.setValue(1250)
        self.assertEqual(row.slider.value(), 1250)
        row.slider.sliderReleased.emit()             # releasing the slider: no send
        row.value.lineEdit().returnPressed.emit()    # Enter in the box: no send
        self.assertIsNone(w.commander.servo(1).commanded_us)
        self.assertEqual(w.commander.stats.transmissions, 0)
        row.send_button.click()
        self.assertEqual(w.commander.servo(1).commanded_us, 1250)

    def test_retries_show_and_finish_under_packet_loss(self):
        w = self.window(loss=0.5)
        w.retry_ms.setValue(100)
        w.connect_link()
        w.rows[0].send(1600)
        self.assertTrue(self.pump(8, lambda: not w.commander.servo(1).pending))
        self.assertEqual(w.sim_board.pulses_us, [1600])

    def test_names_are_remembered(self):
        w = self.window()
        self.assertEqual(w.rows[0].name.placeholderText(), "Servo 1")
        w.rows[2].name.setText("FILL")
        w.save_names()
        again = self.window()
        self.assertEqual(again.rows[2].name.text(), "FILL")
        w.update_view()
        self.assertTrue(w.rows[2].status.text().startswith("FILL (servo 3)"))

    def test_disconnect_stops_everything(self):
        w = self.window()
        w.connect_link()
        w.rows[0].send(1500)
        w.disconnect_link()
        self.assertFalse(w.rows[0].send_button.isEnabled())
        self.assertFalse(w.commander.servo(1).pending)
        w.update_view()
        self.assertIn("Board: not connected", w.board_label.text())

    def test_real_mode_fields_and_bind_error_message(self):
        w = self.window(sim=False)
        self.assertEqual(w.current_mode(), "direct")
        self.assertEqual((w.local_ip.text(), w.local_port.value(),
                          w.remote_ip.text(), w.remote_port.value()),
                         ("192.168.10.1", 14550, "192.168.10.2", 14551))
        w.mode_combo.setCurrentIndex(w.mode_combo.findData("relay"))
        self.assertEqual((w.local_port.value(), w.remote_port.value()), (14600, 14601))
        w.mode_combo.setCurrentIndex(w.mode_combo.findData("direct"))
        w.local_ip.setText("192.0.2.123")              # not on this PC
        self.assertFalse(w.connect_link())
        self.assertIn("static IP", w.log_view.toPlainText())


if __name__ == "__main__":
    unittest.main()
