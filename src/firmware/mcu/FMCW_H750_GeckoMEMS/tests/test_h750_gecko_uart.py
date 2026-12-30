"""No physical ports are opened. Run with unittest discovery from the project."""
import queue
import sys
import time
import unittest
from unittest.mock import patch
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from h750_gecko_uart import DemoSerial, ProtocolError, ResponseTimeout, UartClient, list_ports, normalize_command, open_serial, parse_status, parse_y_amplitude
from h750_gecko_test import Job, Worker


STATUS = ("STATUS STATE=RUNNING ERROR=OK READY=1 AT_SPEED=1 REF_HZ=1500 "
          "Y_LINES=24 FRAME_SLOTS=25 DELAY_US=500 REQUESTED_DELAY_US=510 "
          "SOS_PERIOD_US=4000 SOS=254 LINES=240 FRAMES=10")


class UartPortTests(unittest.TestCase):
    def test_adapter_port_metadata_without_opening_the_device(self):
        fake = [SimpleNamespace(device="COM8", description="USB Serial Port",
                                product="USB-UART Adapter", vid=0x0403, pid=0x6001),
                SimpleNamespace(device="COM3", description="Existing serial port")]
        with patch("serial.tools.list_ports.comports", return_value=fake), patch("serial.Serial") as opened:
            ports = list_ports()
            opened.assert_not_called()
        self.assertEqual(ports[0], ("COM3", "Existing serial port"))
        self.assertIn("USB-UART Adapter", ports[1][1])
        self.assertNotIn("STM32 USB CDC", ports[1][1])


class Clock:
    def __init__(self):
        self.now = 0.0

    def __call__(self):
        return self.now


class Stream:
    def __init__(self, chunks=(), clock=None, partial=False):
        self.chunks = list(chunks)
        self.writes = []
        self.clock = clock
        self.partial = partial
        self.closed = False

    def write(self, data):
        self.writes.append(data)
        return len(data) - int(self.partial)

    def read(self, size):
        if self.clock:
            self.clock.now += 0.01
        return self.chunks.pop(0) if self.chunks else b""

    def close(self):
        self.closed = True


class ProtocolTests(unittest.TestCase):
    def test_y_amplitude_exact_decimal_normalization_and_bounds(self):
        for text, expected in (("yamp .5", "YAMP 0.500"), ("YAMP 0", "YAMP 0.000"),
                               ("YAMP 0.001", "YAMP 0.001"), ("YAMP 1", "YAMP 1.000"),
                               ("YAMP 1.000", "YAMP 1.000"), ("YAMP 0.999", "YAMP 0.999")):
            with self.subTest(text=text):
                self.assertEqual(normalize_command(text), expected)
        for value in ("-0.1", "+0.1", "NaN", "inf", "1e-3", "1.001", "0.0001", "1.0000", "０.５", "0."):
            with self.subTest(value=value), self.assertRaises(ValueError):
                normalize_command("YAMP " + value)
        self.assertEqual(parse_y_amplitude("0.123"), 123)

    def test_y_amplitude_status_group_is_optional_but_must_be_complete(self):
        self.assertNotIn("Y_AMP_PM", parse_status(STATUS))
        suffix = " Y_AMP_PM=500 REQUESTED_Y_AMP_PM=1000 Y_AMP_MAX_PM=1000"
        fields = parse_status(STATUS + suffix)
        self.assertEqual((fields["Y_AMP_PM"], fields["REQUESTED_Y_AMP_PM"], fields["Y_AMP_MAX_PM"]), (500, 1000, 1000))
        for bad in (suffix.replace(" Y_AMP_PM=500", ""), suffix.replace(" REQUESTED_Y_AMP_PM=1000", ""),
                    suffix.replace(" Y_AMP_MAX_PM=1000", ""), suffix.replace("Y_AMP_PM=500", "Y_AMP_PM=-1"),
                    suffix.replace("Y_AMP_PM=500", "Y_AMP_PM=1001"), suffix.replace("REQUESTED_Y_AMP_PM=1000", "REQUESTED_Y_AMP_PM=1001"),
                    suffix.replace("Y_AMP_MAX_PM=1000", "Y_AMP_MAX_PM=0"), suffix.replace("Y_AMP_MAX_PM=1000", "Y_AMP_MAX_PM=1001")):
            with self.subTest(suffix=bad), self.assertRaises(ProtocolError):
                parse_status(STATUS + bad)

    def test_y_amplitude_ack_matches_absolute_request_and_reports_applied(self):
        stream = Stream([b"ACK:YAMP REQUESTED_PM=1000 APPLIED_PM=500\r\n"])
        reply = UartClient(stream).transact("YAMP 1")
        self.assertEqual(stream.writes, [b"YAMP 1.000\n"])
        self.assertEqual(reply.fields, {"REQUESTED_PM": 1000, "APPLIED_PM": 500})
        for line in ("ACK:YAMP", "ACK:YAMP REQUESTED_PM=300", "ACK:YAMP REQUESTED_PM=301 APPLIED_PM=500",
                     "ACK:YAMP REQUESTED_PM=300 APPLIED_PM=1001", "ACK:YAMP REQUESTED_PM=300 APPLIED_PM=-1"):
            with self.subTest(line=line):
                client = UartClient(Stream([(line + "\r\n").encode()]))
                with self.assertRaises(ProtocolError):
                    client.transact("YAMP 0.300")
                self.assertFalse(client.synchronized)

    def test_demo_y_amplitude_idle_then_deferred_at_flyback(self):
        for mode, divider, first_slot in (("START", 1, 1.256), ("MEMS_START", 1, 0.24), ("MEMS_START", 25, 0.24)):
            with self.subTest(mode=mode, divider=divider):
                clock = Clock()
                stream = DemoSerial(clock, sos_per_slot=divider)
                client = UartClient(stream)
                self.assertEqual(client.transact("YAMP 0.600").fields, {"REQUESTED_PM": 600, "APPLIED_PM": 600})
                self.assertIsNone(stream.started)  # Range controls never start a scan.
                client.transact(mode)
                clock.now = first_slot + 0.010
                self.assertEqual(client.transact("YAMP 1.000").fields, {"REQUESTED_PM": 1000, "APPLIED_PM": 600})
                boundary = first_slot + 24 * 0.004 * divider
                clock.now = boundary - 0.00001
                self.assertEqual(client.transact("STATUS").fields["Y_AMP_PM"], 600)
                clock.now = boundary + 0.00001
                self.assertEqual(client.transact("STATUS").fields["Y_AMP_PM"], 1000)
                # An edit during flyback waits for the following flyback.
                client.transact("YAMP 0.200")
                clock.now = boundary + 0.0004
                self.assertEqual(client.transact("STATUS").fields["Y_AMP_PM"], 1000)
                clock.now = boundary + 25 * 0.004 * divider + 0.00001
                self.assertEqual(client.transact("STATUS").fields["Y_AMP_PM"], 200)

    def test_demo_stop_keeps_pending_amplitude_until_park_reaches_idle(self):
        clock = Clock()
        stream = DemoSerial(clock)
        client = UartClient(stream)
        client.transact("MEMS_START")
        clock.now = 0.25
        client.transact("YAMP 0")
        client.transact("STOP")
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["STATE"], fields["Y_AMP_PM"], fields["REQUESTED_Y_AMP_PM"]), ("STOPPING", 500, 0))
        clock.now += 0.1
        client.transact("STOP")  # A second STOP cannot bypass or restart the park.
        self.assertEqual(client.transact("STATUS").fields["STATE"], "STOPPING")
        self.assertEqual(client.transact("START").line, "ERR:BAD_STATE")
        self.assertEqual(client.transact("YAMP 0.300").line, "ERR:BAD_STATE")
        self.assertEqual(stream.requested_y_amp, 0)
        clock.now += 0.121
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["STATE"], fields["Y_AMP_PM"], fields["REQUESTED_Y_AMP_PM"]), ("IDLE", 0, 0))

    def test_slow_status_and_older_firmware_ramp_limits(self):
        suffix = " MEMS_EN=1 MEMS_PHASE=SCANNING LINE_RAMP_US=80000 FLYBACK_RAMP_US=80000"
        fields = parse_status(STATUS + suffix + " SOS_PER_SLOT=25")
        self.assertEqual(fields["SOS_PER_SLOT"], 25)
        self.assertEqual(fields["LINE_RAMP_US"], 80000)
        self.assertEqual(fields["FLYBACK_RAMP_US"], 80000)
        for divider in ("", " SOS_PER_SLOT=1", " SOS_PER_SLOT=0", " SOS_PER_SLOT=65536",
                        " SOS_PER_SLOT=-1", " SOS_PER_SLOT=nan"):
            with self.subTest(divider=divider), self.assertRaises(ProtocolError):
                parse_status(STATUS + suffix + divider)
        for name in ("LINE_RAMP_US", "FLYBACK_RAMP_US"):
            with self.subTest(name=name), self.assertRaises(ProtocolError):
                parse_status(STATUS + suffix.replace(name + "=80000", name + "=95000") + " SOS_PER_SLOT=25")

    def test_commands_are_whitelisted_and_one_line(self):
        self.assertEqual(normalize_command(" start "), "START")
        self.assertEqual(normalize_command(" mems_start "), "MEMS_START")
        self.assertEqual(normalize_command("delay +10"), "DELAY +10")
        self.assertEqual(normalize_command("DELAY 000500"), "DELAY 500")
        self.assertEqual(normalize_command("DELAY 1"), "DELAY 1")
        self.assertEqual(normalize_command("DELAY 99"), "DELAY 99")
        for text in ("START\nSTOP", "MEMS_START\nSTOP", "MEMS_START 1", "LOAD_DONE", "DELAY 0", "DELAY 3740", "DELAY 2.5", "DELAY +4294967296"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                normalize_command(text)

    def test_status_fields_and_requested_vs_applied_delay(self):
        fields = parse_status(STATUS)
        self.assertEqual(fields["STATE"], "RUNNING")
        self.assertEqual(fields["DELAY_US"], 500)
        self.assertEqual(fields["REQUESTED_DELAY_US"], 510)
        self.assertEqual(fields["FRAMES"], 10)
        for line in (STATUS + " STATE=IDLE", STATUS.replace("READY=1", "READY=2"),
                     STATUS.replace("FRAMES=10", "FRAMES=-1"), "STATUS STATE=IDLE ERROR=OK"):
            with self.subTest(line=line), self.assertRaises(ProtocolError):
                parse_status(line)

    def test_mems_only_status_group_and_older_firmware(self):
        self.assertNotIn("MODE", parse_status(STATUS))
        suffix = " MODE=MEMS_ONLY MEMS_SLOTS=250 MEMS_FRAMES=10 INTERNAL_PERIOD_US=4000"
        fields = parse_status(STATUS + suffix)
        self.assertEqual((fields["MODE"], fields["MEMS_SLOTS"], fields["MEMS_FRAMES"], fields["INTERNAL_PERIOD_US"]),
                         ("MEMS_ONLY", 250, 10, 4000))
        self.assertEqual(parse_status(STATUS + suffix.replace("4000", "100000"))["INTERNAL_PERIOD_US"], 100000)
        self.assertEqual(parse_status(STATUS + suffix.replace("MODE=MEMS_ONLY", "MODE=GECKO").replace("4000", "0"))["MODE"], "GECKO")
        for broken in (suffix.replace(" MODE=MEMS_ONLY", ""), suffix.replace(" MEMS_FRAMES=10", ""),
                       suffix.replace("MEMS_ONLY", "OTHER"), suffix.replace("MEMS_SLOTS=250", "MEMS_SLOTS=-1"),
                       suffix.replace("MEMS_FRAMES=10", "MEMS_FRAMES=4294967296"),
                       suffix.replace("4000", "0"), suffix.replace("MEMS_ONLY", "GECKO")):
            with self.subTest(suffix=broken), self.assertRaises(ProtocolError):
                parse_status(STATUS + broken)

    def test_mems_start_requires_its_own_acknowledgement(self):
        stream = Stream([b"ACK:MEMS_START\r\n"])
        self.assertEqual(UartClient(stream).transact("MEMS_START").line, "ACK:MEMS_START")
        self.assertEqual(stream.writes, [b"MEMS_START\n"])
        with self.assertRaises(ProtocolError):
            UartClient(Stream([b"ACK:START\r\n"])).transact("MEMS_START")

    def test_fragmented_status_and_boot_during_read_only_query(self):
        data = ("BOOT:FMCW_F411_GECKO_V1\r\n" + STATUS + "\r\n").encode()
        stream = Stream([data[:8], data[8:30], data[30:150], data[150:]])
        seen = []
        reply = UartClient(stream, seen.append).transact("STATUS")
        self.assertEqual(reply.fields["FRAMES"], 10)
        self.assertEqual(stream.writes, [b"STATUS\n"])
        self.assertEqual(len(seen), 2)

    def test_power_states_and_flags(self):
        for state in ("WAIT_POWER", "STOPPING", "FAULT"):
            fields = parse_status(STATUS.replace("STATE=RUNNING", f"STATE={state}") +
                                  " POWER_CMD=1 SHUTDOWN_PENDING=1")
            self.assertEqual(fields["STATE"], state)
            self.assertEqual(fields["POWER_CMD"], 1)
            self.assertEqual(fields["SHUTDOWN_PENDING"], 1)
        for suffix in (" POWER_CMD=1", " POWER_CMD=2 SHUTDOWN_PENDING=0",
                       " POWER_CMD=0 SHUTDOWN_PENDING=-1"):
            with self.subTest(suffix=suffix), self.assertRaises(ProtocolError):
                parse_status(STATUS + suffix)

    def test_mems_sequence_status_and_legacy_compatibility(self):
        fields = parse_status(STATUS.replace("STATE=RUNNING", "STATE=WAIT_MEMS") +
                              " MEMS_EN=1 MEMS_PHASE=MOVE_START LINE_RAMP_US=500")
        self.assertEqual(fields["MEMS_EN"], 1)
        self.assertEqual(fields["MEMS_PHASE"], "MOVE_START")
        self.assertEqual(fields["LINE_RAMP_US"], 500)
        for suffix in (" MEMS_EN=1", " MEMS_EN=2 MEMS_PHASE=OFF LINE_RAMP_US=500",
                       " MEMS_EN=1 MEMS_PHASE=OTHER LINE_RAMP_US=500"):
            with self.subTest(suffix=suffix), self.assertRaises(ProtocolError):
                parse_status(STATUS + suffix)

    def test_boot_status_is_not_start_ack(self):
        stream = Stream([(STATUS + "\r\nACK:START\r\n").encode()])
        self.assertEqual(UartClient(stream).transact("START").line, "ACK:START")

    def test_step_line_and_independent_flyback_status(self):
        line = STATUS + " MEMS_EN=1 MEMS_PHASE=SCANNING LINE_RAMP_US=0 FLYBACK_RAMP_US=500"
        fields = parse_status(line)
        self.assertEqual((fields["LINE_RAMP_US"], fields["FLYBACK_RAMP_US"]), (0, 500))
        self.assertEqual(parse_status(line.replace("FLYBACK_RAMP_US=500", "FLYBACK_RAMP_US=0"))["FLYBACK_RAMP_US"], 0)
        for bad in (line.replace(" LINE_RAMP_US=0", ""),
                    line.replace("FLYBACK_RAMP_US=500", "FLYBACK_RAMP_US=3800"),
                    line.replace("LINE_RAMP_US=0", "LINE_RAMP_US=3800")):
            with self.subTest(line=bad), self.assertRaises(ProtocolError):
                parse_status(bad)

    def test_reset_during_mutation_fails_without_retry(self):
        stream = Stream([b"BOOT:FMCW_F411_GECKO_V1\r\nACK:DELAY REQUESTED_US=510\r\n"])
        client = UartClient(stream)
        with self.assertRaises(ProtocolError):
            client.transact("DELAY +10")
        with self.assertRaises(ProtocolError):
            client.transact("START")
        self.assertEqual(stream.writes, [b"DELAY +10\n"])

    def test_timeout_invalidates_session_and_does_not_repeat_delta(self):
        clock = Clock()
        stream = Stream(clock=clock)
        client = UartClient(stream, timeout=0.03, clock=clock)
        with self.assertRaises(ResponseTimeout):
            client.transact("DELAY +10")
        with self.assertRaises(ProtocolError):
            client.transact("DELAY +10")
        self.assertEqual(stream.writes, [b"DELAY +10\n"])

    def test_uart_receive_loss_invalidates_session_without_retry(self):
        for error in (b"ERR:UART_RX\r\n", b"ERR:RX_OVERFLOW\r\n"):
            with self.subTest(error=error):
                stream = Stream([error])
                client = UartClient(stream)
                with self.assertRaises(ProtocolError):
                    client.transact("DELAY +10")
                with self.assertRaises(ProtocolError):
                    client.transact("START")
                client.best_effort_stop()
                self.assertEqual(stream.writes, [b"DELAY +10\n", b"\nSTOP\n"])

    def test_mismatched_ack_and_partial_write(self):
        for stream in (Stream([b"ACK:START\r\n"]), Stream(partial=True),
                       Stream([b"ACK:DELAY REQUESTED_US=9999999999\r\n"])):
            with self.subTest(stream=stream), self.assertRaises(ProtocolError):
                UartClient(stream).transact("DELAY +1")

    def test_mcu_rejection_keeps_session_usable(self):
        stream = Stream([b"ERR:BAD_STATE\r\n", (STATUS + "\r\n").encode()])
        client = UartClient(stream)
        self.assertFalse(client.transact("START").ok)
        self.assertEqual(client.transact("STATUS").fields["STATE"], "RUNNING")

    def test_demo_start_delay_and_stop(self):
        clock = Clock()
        stream = DemoSerial(clock)
        client = UartClient(stream)
        self.assertEqual(client.transact("STATUS").fields["STATE"], "IDLE")

        self.assertTrue(client.transact("START").ok)
        self.assertEqual(client.transact("STATUS").fields["STATE"], "WAIT_POWER")
        self.assertTrue(client.transact("DELAY +10").ok)
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["DELAY_US"], fields["REQUESTED_DELAY_US"]), (500, 510))
        clock.now = 2.2561
        fields = client.transact("STATUS").fields
        self.assertEqual(fields["STATE"], "RUNNING")
        self.assertEqual((fields["LINES"], fields["FRAMES"]), (240, 10))
        self.assertTrue(client.transact("STOP").ok)
        self.assertEqual(client.transact("STATUS").fields["STATE"], "IDLE")

    def test_one_microsecond_delay_and_lower_bound(self):
        client = UartClient(DemoSerial())
        self.assertEqual(client.transact("DELAY 1").line, "ACK:DELAY REQUESTED_US=1")
        self.assertEqual(client.transact("STATUS").fields["DELAY_US"], 1)
        self.assertFalse(client.transact("DELAY -1").ok)
        self.assertEqual(client.transact("STATUS").fields["REQUESTED_DELAY_US"], 1)
        self.assertEqual(client.transact("DELAY +1").line, "ACK:DELAY REQUESTED_US=2")

    def test_demo_reports_mems_start_phases(self):
        clock = Clock()
        client = UartClient(DemoSerial(clock))
        self.assertTrue(client.transact("START").ok)
        for now, phase in ((1.01, "BIAS_HOLD"), (1.1, "MOVE_START"), (1.235, "START_HOLD")):
            clock.now = now
            fields = client.transact("STATUS").fields
            self.assertEqual(fields["STATE"], "WAIT_MEMS")
            self.assertEqual((fields["MEMS_EN"], fields["MEMS_PHASE"], fields["LINE_RAMP_US"], fields["FLYBACK_RAMP_US"]), (1, phase, 0, 500))

    def test_demo_mems_only_skips_polygon_and_counts_internal_slots(self):
        clock = Clock()
        client = UartClient(DemoSerial(clock))
        self.assertEqual(client.transact("MEMS_START").line, "ACK:MEMS_START")
        for now, phase in ((0.01, "BIAS_HOLD"), (0.1, "MOVE_START"), (0.235, "START_HOLD")):
            clock.now = now
            fields = client.transact("STATUS").fields
            self.assertEqual((fields["STATE"], fields["MEMS_PHASE"]), ("WAIT_MEMS", phase))
            self.assertEqual((fields["MODE"], fields["POWER_CMD"], fields["AT_SPEED"]), ("MEMS_ONLY", 0, 0))
        clock.now = 1.2401
        fields = client.transact("STATUS").fields
        self.assertEqual(fields["STATE"], "RUNNING")
        self.assertEqual((fields["MEMS_SLOTS"], fields["MEMS_FRAMES"], fields["INTERNAL_PERIOD_US"]), (250, 10, 4000))
        self.assertEqual(tuple(fields[key] for key in ("POWER_CMD", "AT_SPEED", "SOS_PERIOD_US", "SOS", "LINES", "FRAMES")),
                         (0, 0, 0, 0, 0, 0))
        self.assertEqual(client.transact("START").line, "ERR:BAD_STATE")
        self.assertEqual(client.transact("MEMS_START").line, "ERR:BAD_STATE")
        client.transact("STOP")
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["STATE"], fields["MEMS_EN"], fields["MODE"], fields["MEMS_SLOTS"]),
                         ("IDLE", 0, "MEMS_ONLY", 250))
        self.assertTrue(client.transact("START").ok)
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["MODE"], fields["POWER_CMD"], fields["INTERNAL_PERIOD_US"], fields["MEMS_SLOTS"]),
                         ("GECKO", 1, 0, 0))

    def test_demo_mems_only_slow_profile_frame_has_25_slots(self):
        clock = Clock()
        client = UartClient(DemoSerial(clock, sos_per_slot=25))
        client.transact("MEMS_START")
        clock.now = 2.6401  # 24 accepted 100 ms slots; flyback is still outstanding.
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["MEMS_SLOTS"], fields["MEMS_FRAMES"]), (24, 0))
        clock.now = 2.7401
        fields = client.transact("STATUS").fields
        self.assertEqual((fields["MEMS_SLOTS"], fields["MEMS_FRAMES"], fields["INTERNAL_PERIOD_US"]), (25, 1, 100000))
        self.assertEqual((fields["LINES"], fields["FRAMES"], fields["POWER_CMD"]), (0, 0, 0))


class WorkerTests(unittest.TestCase):
    def test_failed_initial_handshake_sends_only_status(self):
        events = queue.Queue()
        worker = Worker(events)
        stream = Stream([b"STATUS STATE=OTHER_BOARD\r\n"])
        worker.jobs.put(Job(1, 1, "connect", "COM_TEST"))
        messages = []
        with patch("h750_gecko_test.open_serial", return_value=stream):
            worker.start()
            deadline = time.monotonic() + 2
            while not any(kind == "done" for kind, _ in messages) and time.monotonic() < deadline:
                messages.append(events.get(timeout=1))
        self.assertEqual(stream.writes, [b"STATUS\n"])
        self.assertTrue(stream.closed)
        self.assertTrue(any(kind == "error" for kind, _ in messages))
        worker.jobs.put(Job(-1, 2, "shutdown"))
        worker.join(timeout=2)

    def test_stop_cancels_queued_start(self):
        events = queue.Queue()
        worker = Worker(events)
        stream = DemoSerial()
        worker.client = UartClient(stream)
        worker.jobs.put(Job(1, 1, "command", "START"))
        worker.jobs.put(Job(1, 3, "command", "MEMS_START"))
        worker.jobs.put(Job(1, 4, "command", "YAMP 1.000"))
        worker.jobs.put(Job(0, 2, "command", "STOP"))
        worker.start()
        deadline = time.monotonic() + 2
        done = set()
        while done != {1, 2, 3, 4} and time.monotonic() < deadline:
            kind, data = events.get(timeout=1)
            if kind == "done":
                done.add(data)
        self.assertEqual(done, {1, 2, 3, 4})
        self.assertIsNone(stream.started)
        self.assertEqual(stream.state, "IDLE")
        self.assertEqual((stream.y_amp, stream.requested_y_amp), (500, 500))
        worker.jobs.put(Job(-1, 3, "shutdown"))
        worker.join(timeout=2)
        self.assertFalse(worker.is_alive())

    def test_normal_close_acknowledges_stop_and_cancels_poll(self):
        events = queue.Queue()
        worker = Worker(events)
        stream = DemoSerial()
        worker.client = UartClient(stream)
        worker.client.transact("START")
        worker.jobs.put(Job(2, 1, "command", "STATUS"))
        worker.jobs.put(Job(0, 2, "close"))
        worker.start()
        messages = []
        deadline = time.monotonic() + 2
        while not any(kind == "done" and data == 2 for kind, data in messages) and time.monotonic() < deadline:
            messages.append(events.get(timeout=1))
        self.assertIn(("closed", (True, "")), messages)
        self.assertEqual(stream.state, "IDLE")
        self.assertTrue(stream.closed)
        self.assertIn(("done", 1), messages)
        worker.jobs.put(Job(-1, 3, "shutdown"))
        worker.join(timeout=2)


class SerialLibraryTests(unittest.TestCase):
    def test_pyserial_configuration_without_a_physical_port(self):
        try:
            import serial
        except ImportError:
            self.skipTest("Optional pyserial library is not installed.")
        loop = serial.serial_for_url("loop://", do_not_open=True, timeout=0.02, write_timeout=0.5)
        with patch("serial.Serial", return_value=loop) as factory:
            stream = open_serial("loop://")
        try:
            options = factory.call_args.kwargs
            self.assertEqual(options["baudrate"], 115200)
            self.assertEqual(options["bytesize"], serial.EIGHTBITS)
            self.assertEqual(options["parity"], serial.PARITY_NONE)
            self.assertEqual(options["stopbits"], serial.STOPBITS_ONE)
            self.assertFalse(stream.dtr)
            self.assertFalse(stream.rts)
            stream.write((STATUS + "\r\n").encode())
            self.assertEqual(UartClient(stream).transact("STATUS").fields["FRAMES"], 10)
        finally:
            stream.close()


if __name__ == "__main__":
    unittest.main()
