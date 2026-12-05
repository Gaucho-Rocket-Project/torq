"""Offscreen window tests for the DAQ panel against the simulated DAQ; skipped without Qt."""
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
    from daq_protocol import Command
    from ground_controller import DAQ_HEARTBEAT_TEXT, SIM_PORT_LABEL, MainWindow
    from torq_link import Endpoints
except ImportError:
    QApplication = None


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


@unittest.skipUnless(QApplication, "PySide6 or native Qt libraries not installed")
class DaqWindowTests(unittest.TestCase):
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
            if w.daq_connected:
                w.disconnect_daq()
            if w.connected:
                w.disconnect_link()
            w.close()
        self.tmp.cleanup()

    def window(self, sim=True, loss=0.0):
        ep = Endpoints("127.0.0.1", free_port(), "127.0.0.1", free_port())
        w = MainWindow(sim=sim, sim_loss=loss, store=self.store, sim_endpoints=ep)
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

    def test_daq_line_without_a_daq(self):
        w = self.window()
        self.assertEqual(w.daq_label.text(), DAQ_HEARTBEAT_TEXT)
        self.assertIn("(USART)", w.daq_label.text())
        self.assertNotIn("USART1", w.daq_label.text())
        for button in w.daq_buttons.values():
            self.assertFalse(button.isEnabled())

    def test_sim_port_listed_only_in_sim_mode(self):
        self.assertEqual(self.window(sim=True).daq_port.itemText(0), SIM_PORT_LABEL)
        real = self.window(sim=False)
        self.assertEqual(real.daq_port.findText(SIM_PORT_LABEL), -1)

    def test_heartbeat_and_full_sequence(self):
        w = self.window()
        self.assertTrue(w.connect_daq())
        self.assertTrue(self.pump(2, lambda: w.daq_last_heartbeat is not None))
        w.update_view()
        self.assertIn("DAQ: connected - heartbeat", w.daq_label.text())
        self.assertIn("unknown", w.daq_state_label.text())

        w.daq_buttons[Command.START_LOGGING].click()
        w.update_view()
        self.assertFalse(w.daq_buttons[Command.EJECT_SD].isEnabled(), "one request at a time")
        self.assertTrue(w.daq_abandon.isEnabled())
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        w.update_view()
        self.assertIn("Start logging: COMPLETED", w.daq_request_label.text())
        self.assertIn("LOGGING", w.daq_state_label.text())

        asked = []
        w.confirm = lambda title, text: asked.append(text) or True
        w.daq_buttons[Command.EJECT_SD].click()
        self.assertEqual(len(asked), 1, "Eject SD asks first")
        self.assertTrue(self.pump(4, lambda: not w.daq.busy))
        w.update_view()
        self.assertIn("Eject SD: COMPLETED", w.daq_request_label.text())
        self.assertIn("safe to remove", w.daq_state_label.text())
        log = w.log_view.toPlainText()
        self.assertIn("DAQ heartbeat received", log)
        self.assertIn("EJECT_SD: COMPLETED,SUCCESS", log)

    def test_rejected_request_shows_why(self):
        w = self.window()
        w.connect_daq()
        w.daq_buttons[Command.STOP_LOGGING].click()      # the simulated DAQ starts IDLE
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        w.update_view()
        self.assertIn("REJECTED (INVALID_STATE)", w.daq_request_label.text())

    def test_request_ids_persist_across_sessions(self):
        w = self.window()
        w.connect_daq()
        first = w.daq.request(Command.START_LOGGING).request_id
        w.disconnect_daq()
        w.connect_daq()
        second = w.daq.request(Command.START_LOGGING).request_id
        self.assertGreater(second, first)
        self.assertEqual(int(self.store.value("daq/last_request_id")), second)

    def test_retries_under_loss(self):
        w = self.window(loss=0.3)
        w.connect_daq()
        w.daq_buttons[Command.START_LOGGING].click()
        self.assertTrue(self.pump(8, lambda: not w.daq.busy))
        self.assertEqual(w.daq.last.reply.type.value, "COMPLETED")
        self.assertEqual(w.sim_daq.posted, [Command.START_LOGGING])

    def test_daq_works_without_the_ground_board(self):
        w = self.window()
        self.assertFalse(w.connected)
        w.connect_daq()
        self.assertTrue(self.pump(2, lambda: w.daq_last_heartbeat is not None))

    def test_disconnect_daq(self):
        w = self.window()
        w.connect_daq()
        w.daq_buttons[Command.START_LOGGING].click()
        w.disconnect_daq()
        w.update_view()
        self.assertFalse(w.daq.busy)
        self.assertEqual(w.daq_label.text(), DAQ_HEARTBEAT_TEXT)
        self.assertEqual(w.daq_connect_button.text(), "Connect DAQ")


    def test_eject_cancelled_sends_nothing(self):
        w = self.window()
        w.connect_daq()
        w.confirm = lambda title, text: False
        w.daq_buttons[Command.EJECT_SD].click()
        self.assertFalse(w.daq.busy)
        self.assertEqual(w.daq.stats.requests, 0)
        self.assertIn("Eject SD cancelled", w.log_view.toPlainText())
        self.assertNotIn("app>", w.daq_terminal.toPlainText())

    def test_start_and_stop_do_not_ask(self):
        w = self.window()
        w.connect_daq()
        w.confirm = lambda title, text: self.fail("only Eject SD asks")
        w.daq_buttons[Command.START_LOGGING].click()
        self.assertTrue(w.daq.busy)

    def test_terminal_shows_both_directions(self):
        w = self.window()
        w.connect_daq()
        w.daq_buttons[Command.START_LOGGING].click()
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        rid = w.daq.last.message.request_id
        text = w.daq_terminal.toPlainText()
        self.assertIn(f"app> {rid},REQUEST,NONE,START_LOGGING", text)
        self.assertIn(f"daq< {rid},ACCEPTED,NONE", text)
        self.assertIn(f"daq< {rid},COMPLETED,SUCCESS", text)
        self.assertIn("daq< heartbeat", text)

    def test_hide_heartbeats(self):
        w = self.window()
        w.daq_show_heartbeats.setChecked(False)
        w.connect_daq()
        self.assertTrue(self.pump(2, lambda: w.daq_last_heartbeat is not None))
        self.assertNotIn("heartbeat", w.daq_terminal.toPlainText())

    def test_typed_lines_are_sent_as_is(self):
        w = self.window()
        self.assertFalse(w.daq_raw_input.isEnabled())
        w.connect_daq()
        w.update_view()
        w.daq_raw_input.setText("77,REQUEST,NONE,START_LOGGING")
        w.daq_raw_send.click()
        self.assertEqual(w.daq_raw_input.text(), "", "cleared after sending")
        self.assertTrue(self.pump(3, lambda: "77,COMPLETED,SUCCESS" in w.daq_terminal.toPlainText()))
        self.assertIn("you> 77,REQUEST,NONE,START_LOGGING", w.daq_terminal.toPlainText())
        self.assertEqual(w.sim_daq.posted, [Command.START_LOGGING])
        self.assertEqual(w.daq.stats.requests, 0, "typed lines aren't button requests")
        w.daq_raw_input.setText("garbage")
        w.daq_raw_input.returnPressed.emit()
        self.assertIn("you> garbage", w.daq_terminal.toPlainText())
        self.assertEqual(w.daq_raw_input.maxLength(), 127)

    def test_session_log_file(self):
        w = self.window()
        self.assertIsNotNone(w.session_log, "on by default")
        path = w.session_log.path
        self.assertTrue(path.startswith(os.path.join(self.tmp.name, "logs")))
        self.assertTrue(path.endswith("-sim.log"))
        w.connect_daq()
        w.daq_buttons[Command.START_LOGGING].click()
        self.assertTrue(self.pump(3, lambda: not w.daq.busy))
        w.daq_raw_input.setText("hello")
        w.send_daq_raw()
        w.close()
        with open(path, encoding="utf-8") as f:
            content = f.read()
        self.assertIn("LOG   Session started", content)
        self.assertIn("LOG   DAQ: opened Simulated DAQ", content)
        self.assertIn("APP>  ", content)
        self.assertIn(",REQUEST,NONE,START_LOGGING", content)
        self.assertIn(",COMPLETED,SUCCESS", content)
        self.assertIn("DAQ<  heartbeat", content)
        self.assertIn("YOU>  hello", content)
        self.assertIn("Session log closed (window closed)", content)

    def test_session_log_can_be_turned_off(self):
        w = self.window()
        path = w.session_log.path
        w.session_log_check.setChecked(False)
        self.assertIsNone(w.session_log)
        self.assertIn("Not saving", w.log_path_label.text())
        w.log("after turning off")
        with open(path, encoding="utf-8") as f:
            self.assertNotIn("after turning off", f.read())
        second = self.window()
        self.assertIsNone(second.session_log, "the choice is remembered")

    def test_unwritable_folder_turns_logging_off(self):
        blocker = os.path.join(self.tmp.name, "a_file")
        open(blocker, "w").close()
        self.store.setValue("log/folder", os.path.join(blocker, "logs"))   # parent is a file
        w = self.window()
        self.assertIsNone(w.session_log)
        self.assertFalse(w.session_log_check.isChecked())
        self.assertIn("Session log: can't write", w.log_view.toPlainText())


if __name__ == "__main__":
    unittest.main()
