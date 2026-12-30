"""Hidden-window GUI smoke tests using only the virtual MCU."""
import sys
import time
import unittest
from unittest.mock import patch
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from h750_gecko_test import DEMO_PORT, Tester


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
        from h750_gecko_uart import parse_status
        from test_h750_gecko_uart import STATUS
        self.app.show_status(parse_status(STATUS))
        self.assertEqual(self.app.values["MODE"].get(), "—")
        self.assertEqual(self.app.values["MEMS_SLOTS"].get(), "—")
        self.assertIn("Gecko + MEMS", self.app.observed.get())

    def test_y_amplitude_idle_controls_never_start_scanner(self):
        self.app.connect()
        self.spin(lambda: self.app.connected and not self.app.pending)
        stream = self.app.worker.client.stream
        self.assertEqual(str(self.app.y_apply_button["state"]), "normal")
        self.assertEqual(self.app.y_amplitude.get(), "0.500")
        self.app.y_amplitude.set("1")
        self.app.y_apply_button.invoke()
        self.spin(lambda: not self.app.pending)
        self.assertEqual((stream.y_amp, stream.requested_y_amp), (1000, 1000))
        self.assertIsNone(stream.started)
        self.assertEqual(stream.state, "IDLE")
        self.assertIn("적용 ±1.000", self.app.y_range_status.get())
        self.assertIn("허용 0.000~1.000", self.app.y_range_status.get())
        self.app.adjust_y_amplitude(-50)
        self.spin(lambda: not self.app.pending)
        self.assertEqual(stream.y_amp, 950)
        self.assertIn("TX YAMP 0.950", self.app.log_box.get("1.0", "end"))
        for bad in ("1.001", "+0.05", "0.0001"):
            self.app.y_amplitude.set(bad)
            with patch("tkinter.messagebox.showerror") as error:
                self.app.y_apply_button.invoke()
                error.assert_called_once()
            self.assertFalse(self.app.pending)
            self.assertEqual(stream.y_amp, 950)

    def test_y_amplitude_shows_waiting_until_frame_boundary_or_stopped_idle(self):
        self.app.connect()
        self.spin(lambda: self.app.connected and not self.app.pending)
        stream = self.app.worker.client.stream
        now = [0.0]
        stream.clock = lambda: now[0]
        self.app.mems_start_button.invoke()
        self.spin(lambda: not self.app.pending)
        now[0] = 0.25
        self.app.y_amplitude.set("0.300")
        self.app.y_apply_button.invoke()
        self.spin(lambda: not self.app.pending)
        self.assertIn("적용 ±0.500 · 요청 ±0.300", self.app.y_range_status.get())
        self.assertIn("적용 대기", self.app.y_range_status.get())
        now[0] = 0.33601
        self.app.send_command("STATUS")
        self.spin(lambda: not self.app.pending)
        self.assertIn("적용 ±0.300 · 요청 ±0.300", self.app.y_range_status.get())
        self.assertIn("적용 완료", self.app.y_range_status.get())
        self.app.y_amplitude.set("0")
        self.app.y_apply_button.invoke()
        self.spin(lambda: not self.app.pending)
        self.app.send_command("STOP")
        self.spin(lambda: not self.app.pending)
        self.app.send_command("STATUS")
        self.spin(lambda: not self.app.pending)
        self.assertEqual(self.app.values["STATE"].get(), "STOPPING")
        self.assertIn("적용 ±0.300 · 요청 ±0.000", self.app.y_range_status.get())
        now[0] += 0.221
        self.app.send_command("STATUS")
        self.spin(lambda: not self.app.pending)
        self.assertEqual(self.app.values["STATE"].get(), "IDLE")
        self.assertIn("적용 ±0.000 · 요청 ±0.000", self.app.y_range_status.get())

    def test_older_firmware_disables_only_range_controls_without_connection_error(self):
        from h750_gecko_uart import parse_status
        from test_h750_gecko_uart import STATUS
        self.app.connect()
        self.spin(lambda: self.app.connected and not self.app.pending)
        self.app.show_status(parse_status(STATUS))
        self.app.update_buttons()
        self.assertTrue(self.app.connected)
        self.assertEqual(str(self.app.y_amplitude_entry["state"]), "disabled")
        self.assertTrue(all(str(button["state"]) == "disabled" for button in self.app.range_buttons))
        self.assertEqual(str(self.app.stop_button["state"]), "normal")
        self.assertIn("범위 조절을 지원하지 않습니다", self.app.y_range_status.get())
        self.assertIn("연결됨", self.app.connection.get())


if __name__ == "__main__":
    unittest.main()
