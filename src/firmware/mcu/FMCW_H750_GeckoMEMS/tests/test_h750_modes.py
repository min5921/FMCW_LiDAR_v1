import pathlib
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
import h750_gecko_uart as gecko
import h750_control as wave


class ReplySerial:
    def __init__(self, reply):
        self.reply = bytearray(reply)
        self.sent = []
    def write(self, data):
        self.sent.append(bytes(data))
        return len(data)
    def read(self, size):
        result = bytes(self.reply[:size])
        del self.reply[:size]
        return result


class H750ModeTests(unittest.TestCase):
    def test_mode_acknowledgement(self):
        stream = ReplySerial(b"ACK:MODE GECKO\r\n")
        reply = gecko.UartClient(stream).transact("MODE GECKO")
        self.assertTrue(reply.ok)
        self.assertEqual(stream.sent, [b"MODE GECKO\n"])

    def test_counted_stop_is_normalized_without_losing_count(self):
        stream = ReplySerial(b"ACK:STOP,10388\r\n")
        reply = gecko.UartClient(stream).transact("STOP")
        self.assertEqual(reply.line, "ACK:STOP")
        self.assertEqual(reply.fields["WAVE_POINTS"], 10388)

    def test_invalid_stop_count_is_rejected(self):
        with self.assertRaises(gecko.ProtocolError):
            gecko.UartClient(ReplySerial(b"ACK:STOP,15001\r\n")).transact("STOP")

    def test_waveform_boot_status_can_be_read_before_mode_selection(self):
        status = gecko.DemoSerial()._status().replace("MODE=GECKO", "MODE=WAVEFORM")
        self.assertEqual(gecko.parse_status(status)["MODE"], "WAVEFORM")

    def test_waveform_controller_supports_original_firmware(self):
        class OriginalFirmware(wave.DemoSerial):
            def write(self, data):
                if bytes(data) == b"MODE WAVEFORM\n":
                    self.reply("ERR:UNKNOWN_CMD:MODE WAVEFORM")
                    return len(data)
                return super().write(data)
        stream = OriginalFirmware()
        client = wave.H750Client(stream)
        client.stop()
        client.select_waveform_mode()
        self.assertEqual(client.command("LOAD_DONE"), 0)

    def test_waveform_controller_selects_new_firmware_mode(self):
        stream = wave.DemoSerial()
        client = wave.H750Client(stream)
        client.stop()
        client.select_waveform_mode()
        self.assertIn("MODE WAVEFORM", stream.history)


if __name__ == "__main__":
    unittest.main()
