"""Exercise mode selection and real hidden Tk controllers with virtual MCUs."""
from pathlib import Path
import sys
import time
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from h750_gui import ModeLauncher, WAVEFORM, GECKO


class ModeLauncherTests(unittest.TestCase):
    def setUp(self):
        import gc
        gc.collect()  # Finalize any prior Tk interpreter on this UI thread.
        import tkinter as tk
        self.root = tk.Tk()
        self.root.withdraw()
        self.launcher = ModeLauncher(self.root, demo=True)

    def root_exists(self):
        try:
            return bool(self.root.winfo_exists())
        except Exception:
            return False

    def wait_for(self, predicate, timeout=10):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.root_exists():
                self.root.update()
            if predicate():
                return
            time.sleep(0.01)
        self.fail('GUI operation did not finish')

    def tearDown(self):
        if self.root_exists():
            self.launcher.on_close()
            self.wait_for(lambda: not self.root_exists())
        self.launcher = self.root = None
        import gc
        gc.collect()

    def test_async_playback_fault_is_reported_without_another_button(self):
        from unittest.mock import patch
        self.launcher.open_mode()
        gui = self.launcher.controller
        gui.root.withdraw()
        gui.connect()
        self.wait_for(lambda: gui.state['connected'] and gui.pending == 0)
        gui.submit('upload', gui.path.get())
        self.wait_for(lambda: gui.state['ready'] and gui.pending == 0)
        gui.submit('start')
        self.wait_for(lambda: gui.state['running'] and gui.pending == 0)
        with patch('tkinter.messagebox.showerror') as shown:
            gui.worker.client.stream.reply('ERR:PLAYBACK_OVERRUN')
            self.wait_for(lambda: not gui.state['connected'])
            self.assertTrue(shown.called)
            self.assertEqual(shown.call_args[0][0], 'H750 재생 오류')

    def test_waveform_requires_upload_and_close_stops_playback(self):
        self.launcher.mode.set(WAVEFORM)
        self.launcher.open_mode()
        gui = self.launcher.controller
        gui.root.withdraw()
        gui.connect()
        self.wait_for(lambda: gui.state['connected'] and gui.pending == 0)
        self.assertFalse(gui.state['ready'])
        self.assertFalse(gui.state['running'])
        self.assertEqual(str(gui.start_button['state']), 'disabled')
        gui.submit('upload', gui.path.get())
        self.wait_for(lambda: gui.state['ready'] and gui.pending == 0)
        self.assertEqual(gui.state['count'], 10388)
        gui.submit('start')
        self.wait_for(lambda: gui.state['running'] and gui.pending == 0)
        stream = gui.worker.client.stream
        self.launcher.on_close()
        self.wait_for(lambda: not self.root_exists())
        self.assertFalse(stream.playing)
        self.assertTrue(stream.closed)

    def test_gecko_is_idle_on_connect_and_only_one_controller_can_open(self):
        self.launcher.mode.set(GECKO)
        self.launcher.update_description()
        self.launcher.open_mode()
        gui = self.launcher.controller
        gui.root.withdraw()
        gui.auto_status.set(False)
        gui.connect()
        self.wait_for(lambda: gui.connected and not gui.pending)
        self.assertEqual(gui.last_status['STATE'], 'IDLE')
        self.assertEqual(gui.last_status['MODE'], 'GECKO')
        self.launcher.mode.set(WAVEFORM)
        self.launcher.open_mode()
        self.assertIs(self.launcher.controller, gui)
        gui.on_close()
        self.wait_for(lambda: self.launcher.child is None)
        self.launcher.open_mode()
        second = self.launcher.controller
        second.root.withdraw()
        self.assertIsNot(second, gui)
        self.assertFalse(second.state['connected'])


if __name__ == '__main__':
    unittest.main()
