import argparse
import importlib.util
import pathlib
import sys
import tempfile
import threading
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(ROOT))
import h750_control as h


def small_waveform():
    return h.Waveform([(29491, 29491, 29491, 29491, 255),
                       (29491, 29491, 29491, 29491, 0)], 2, 100000, 1, "test")


class OneByteSerial(h.DemoSerial):
    def read(self, size=1):
        return super().read(min(size, 1))


class WrongCountSerial(h.DemoSerial):
    def reply(self, text):
        if text.startswith("ACK:LOAD_DONE,"):
            text = "ACK:LOAD_DONE,1"
        super().reply(text)


class DelayedStopSerial(h.DemoSerial):
    def write(self, data):
        if bytes(data) == b"STOP\n":
            self.reply("ERR:START_FAILED")
        return super().write(data)


class H750Tests(unittest.TestCase):
    def test_reboot_during_start_invalidates_upload(self):
        class Reboot(h.DemoSerial):
            def write(self, data):
                if bytes(data) == b"START\n":
                    self.reply("BOOT:READY")
                    return len(data)
                return super().write(data)
        client = h.H750Client(Reboot(), timeout=0.1)
        client.upload(small_waveform())
        with self.assertRaisesRegex(h.ProtocolError, 'MCU rebooted'):
            client.start()
        self.assertFalse(client.ready or client.running)
        self.assertEqual(client.count, 0)

    def test_start_timeout_invalidates_ready_state(self):
        class NoStartAck(h.DemoSerial):
            def write(self, data):
                return len(data) if bytes(data) == b"START\n" else super().write(data)
        client = h.H750Client(NoStartAck(), timeout=0.01)
        client.upload(small_waveform())
        with self.assertRaisesRegex(h.ProtocolError, 'upload was verified'):
            client.start()
        self.assertFalse(client.ready or client.running)

    def test_async_playback_fault_is_received_while_idle(self):
        stream = h.DemoSerial()
        client = h.H750Client(stream, timeout=0.1)
        client.upload(small_waveform())
        client.start()
        stream.reply('ERR:PLAYBACK_OVERRUN')
        with self.assertRaisesRegex(h.ProtocolError, 'PLAYBACK_OVERRUN'):
            client.poll()
        self.assertFalse(client.ready or client.running)

    def parse(self, contents):
        scratch = pathlib.Path.cwd() / "work"
        scratch.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=scratch) as folder:
            path = pathlib.Path(folder) / "wave.txt"
            path.write_text(contents, encoding="utf-8")
            return h.load_waveform(path)

    def test_differential_mapping_matches_cpp(self):
        self.assertEqual(h.dac_code(0), 29491)
        self.assertEqual(h.dac_code(1), 49151)
        self.assertEqual(h.dac_code(-1), 9830)
        self.assertEqual(h.dac_code(2), h.dac_code(1))
        wave = self.parse("sps 100000\n1 -1 1\n0 0 0\n")
        self.assertEqual(wave.frames[0], (49151, 9830, 9830, 49151, 255))

    def test_bundled_waveform(self):
        wave = h.load_waveform(h.DEFAULT_WAVEFORM)
        self.assertEqual(len(wave.frames), 10388)
        self.assertEqual(wave.marker_edges, 12)
        self.assertEqual(wave.frames[0], (29491, 29491, 29491, 29491, 0))

    def test_linear_resampling_and_nearest_marker(self):
        wave = self.parse("sps 80000\n-1 0 0\n-0.5 0 1\n0.5 0 0\n1 0 0\n")
        self.assertEqual(len(wave.frames), 5)
        self.assertEqual(wave.frames[1][0], h.dac_code(-0.6))
        self.assertEqual([frame[4] for frame in wave.frames], [0, 255, 0, 0, 0])

    def test_wraparound_edges(self):
        wave = self.parse("sps 100000\n0 0 1\n0 0 0\n0 0 1\n")
        self.assertEqual(wave.marker_edges, 1)

    def test_reject_bad_waveform(self):
        for contents in ("sps 100000\n0 0 0\n0 0 0\n",
                         "sps 100000\nnan 0 1\n0 0 0\n",
                         "sps -1\n0 0 1\n0 0 0\n",
                         "bad header\n0 0 1\n0 0 0\n"):
            with self.assertRaises(ValueError):
                self.parse(contents)

    def test_upload_start_stop_and_restart_preserve_waveform(self):
        stream = h.DemoSerial()
        client = h.H750Client(stream, timeout=0.2)
        client.stop()
        self.assertFalse(client.ready)
        client.upload(small_waveform())
        self.assertTrue(client.ready)
        self.assertEqual(client.count, 2)
        client.start()
        self.assertTrue(stream.playing)
        client.stop()
        self.assertFalse(stream.playing)
        self.assertEqual(len(stream.frames), 2)
        client.start()
        client.close()
        self.assertFalse(stream.playing)
        self.assertTrue(stream.closed)

    def test_start_requires_verified_upload(self):
        stream = h.DemoSerial()
        client = h.H750Client(stream)
        with self.assertRaises(h.ProtocolError):
            client.start()
        self.assertNotIn("START", stream.history)

    def test_fragmented_response(self):
        client = h.H750Client(OneByteSerial(), timeout=0.5)
        self.assertEqual(client.stop(), 0)
        client.upload(small_waveform())
        self.assertTrue(client.ready)

    def test_mismatched_count_clears_partial_waveform(self):
        stream = WrongCountSerial()
        client = h.H750Client(stream, timeout=0.2)
        with self.assertRaises(h.ProtocolError):
            client.upload(small_waveform())
        self.assertFalse(client.ready)
        self.assertEqual(stream.frames, [])
        self.assertNotIn("START", stream.history)

    def test_cancelled_upload_clears_partial_waveform(self):
        stream = h.DemoSerial()
        client = h.H750Client(stream)
        cancel = threading.Event()
        wave = small_waveform()
        wave.frames *= 12
        with self.assertRaises(h.Cancelled):
            client.upload(wave, cancel, lambda current, total: cancel.set())
        self.assertFalse(client.ready)
        self.assertEqual(stream.frames, [])
        self.assertFalse(stream.playing)

    def test_stop_is_sent_despite_pending_error(self):
        stream = h.DemoSerial()
        stream.reply("ERR:RX_OVERFLOW")
        client = h.H750Client(stream, timeout=0.2)
        self.assertEqual(client.stop(), 0)
        self.assertIn("STOP", stream.history)

    def test_stop_ignores_delayed_start_error(self):
        client = h.H750Client(DelayedStopSerial(), timeout=0.2)
        self.assertEqual(client.stop(), 0)

    def test_invalid_upload_writes_nothing(self):
        stream = h.DemoSerial()
        client = h.H750Client(stream)
        wave = small_waveform()
        wave.frames[0] = (65536, 0, 0, 0, 0)
        with self.assertRaises(ValueError):
            client.upload(wave)
        self.assertEqual(stream.history, [])


if __name__ == "__main__":
    unittest.main(verbosity=2)
