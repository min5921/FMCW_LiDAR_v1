"""Hidden-window GUI smoke tests using only the virtual MCU."""
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from g474_test import DEMO_PORT, Tester


class GuiTests(unittest.TestCase):
    def setUp(self):
        try:
            import tkinter as tk
            self.root = tk.Tk()
        except (ImportError, RuntimeError) as exc:
            self.skipTest(f"Tk display is unavailable: {exc}")
        except Exception as exc:
            self.skipTest(f"Tk display is unavailable: {exc}")
        self.root.withdraw()
        self.app = Tester(self.root)
        self.app.auto_status.set(False)
        self.app.port.set(DEMO_PORT)

    def spin(self, predicate, timeout=2):
        deadline = time.monotonic() + timeout
        while not predicate() and time.monotonic() < deadline:
            self.root.update()
            time.sleep(0.005)
        self.assertTrue(predicate())

    def tearDown(self):
        if self.app.worker.is_alive():
            self.app.on_close()
            deadline = time.monotonic() + 2
            while self.app.worker.is_alive() and time.monotonic() < deadline:
                try:
                    self.root.update()
                except Exception:
                    break
                time.sleep(0.005)
            self.app.worker.join(timeout=2)
        self.assertFalse(self.app.worker.is_alive())

    def test_buttons_status_delay_and_stop_on_window_close(self):
        self.app.connect()
        self.spin(lambda: self.app.connected and not self.app.pending)
        stream = self.app.worker.client.stream
        self.assertEqual(self.app.values["STATE"].get(), "IDLE")
        self.assertEqual(self.app.values["LINE_RAMP_US"].get(), "0")
        self.assertEqual(self.app.values["FLYBACK_RAMP_US"].get(), "500")
        self.app.send_command("START")
        self.spin(lambda: not self.app.pending)
        self.app.send_command("DELAY +10")
        self.spin(lambda: not self.app.pending)
        self.app.send_command("STATUS")
        self.spin(lambda: not self.app.pending)
        self.assertEqual(self.app.values["REQUESTED_DELAY_US"].get(), "510")
        self.assertIn("ACK:START", self.app.log_box.get("1.0", "end"))
        self.assertIn("DEMO", self.app.connection.get())
        self.app.on_close()
        self.spin(lambda: not self.app.worker.is_alive())
        self.assertTrue(stream.closed)
        self.assertEqual(stream.state, "IDLE")

    def test_close_while_connect_is_pending(self):
        self.app.connect()
        self.app.on_close()
        self.spin(lambda: not self.app.worker.is_alive())
        self.assertIsNone(self.app.worker.client)

    def test_mems_only_button_and_distinct_motion_counters(self):
        self.app.connect()
        self.spin(lambda: self.app.connected and not self.app.pending)
        stream = self.app.worker.client.stream
        now = [0.0]
        stream.clock = lambda: now[0]
        self.app.mems_start_button.invoke()
        self.spin(lambda: not self.app.pending)
        self.assertIn("ACK:MEMS_START", self.app.log_box.get("1.0", "end"))
        self.assertFalse(stream.power_on)
        now[0] = 1.2401
        self.app.send_command("STATUS")
        self.spin(lambda: not self.app.pending)
        self.assertEqual(self.app.values["MODE"].get(), "MEMS_ONLY")
        self.assertEqual(self.app.values["MEMS_SLOTS"].get(), "250")
        self.assertEqual(self.app.values["MEMS_FRAMES"].get(), "10")
        self.assertEqual(self.app.values["LINES"].get(), "0")
        self.assertEqual(self.app.values["FRAMES"].get(), "0")
        self.assertIn("B-trigger 없음", self.app.observed.get())
        self.assertIn("4 ms/슬롯", self.app.observed.get())
        self.assertIn("0.1 s/프레임", self.app.observed.get())
        self.app.send_command("STOP")
        self.spin(lambda: not self.app.pending)
        self.assertEqual(stream.state, "IDLE")
        self.assertIsNone(stream.started)

    def test_status_from_firmware_without_mems_only_fields_still_displays(self):
        from g474_uart import parse_status
        from test_g474_uart import STATUS
        self.app.show_status(parse_status(STATUS))
        self.assertEqual(self.app.values["MODE"].get(), "—")
        self.assertEqual(self.app.values["MEMS_SLOTS"].get(), "—")
        self.assertIn("Gecko + MEMS", self.app.observed.get())


if __name__ == "__main__":
    unittest.main()
