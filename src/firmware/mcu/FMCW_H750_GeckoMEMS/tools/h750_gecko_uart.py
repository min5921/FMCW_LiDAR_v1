"""H750 UART4 serial protocol (115200 8-N-1). Real COM access is imported only on connect."""
from __future__ import annotations

import math
import re
import time
from dataclasses import dataclass
from typing import Callable

BAUDRATE = 115200
DELAY_MIN = 1
DELAY_MAX = 3739
Y_AMP_MAX_PM = 1000
Y_AMP_FIELDS = ("Y_AMP_PM", "REQUESTED_Y_AMP_PM", "Y_AMP_MAX_PM")
STATES = {"IDLE", "WAIT_POWER", "WAIT_SPEED", "WAIT_MEMS", "WAIT_SYNC", "RUNNING", "STOPPING", "FAULT"}
POWER_FIELDS = ("POWER_CMD", "SHUTDOWN_PENDING")
MEMS_FIELDS = ("MEMS_EN", "LINE_RAMP_US", "FLYBACK_RAMP_US")
OPTIONAL_NUMERIC_FIELDS = ("SOS_PER_SLOT", "MEMS_SLOTS", "MEMS_FRAMES", "INTERNAL_PERIOD_US")
MODE_FIELDS = ("MODE", "MEMS_SLOTS", "MEMS_FRAMES", "INTERNAL_PERIOD_US")
MODES = {"GECKO", "MEMS_ONLY", "WAVEFORM"}
MEMS_PHASES = {"OFF", "BIAS_HOLD", "MOVE_START", "START_HOLD", "SCANNING", "MOVE_CENTER", "CENTER_HOLD"}
NUMERIC_FIELDS = (
    "READY", "AT_SPEED", "REF_HZ", "Y_LINES", "FRAME_SLOTS", "DELAY_US",
    "REQUESTED_DELAY_US", "SOS_PERIOD_US", "SOS", "LINES", "FRAMES",
)
SIMPLE_COMMANDS = {"MODE GECKO", "STATUS", "START", "MEMS_START", "STOP", "CLEAR", "REF_ON", "REF_OFF"}


def parse_y_amplitude(text: str) -> int:
    """Parse a normalized amplitude exactly in thousandths; never round a float."""
    text = text.strip()
    if len(text) > 20 or not re.fullmatch(r"(?:[0-9]+(?:\.[0-9]{1,3})?|\.[0-9]{1,3})", text):
        raise ValueError("Y amplitude must be 0.000..1.000, with at most three decimal places.")
    whole, _, fraction = text.partition(".")
    value = int(whole or "0") * 1000 + int(fraction.ljust(3, "0") or "0")
    if not 0 <= value <= Y_AMP_MAX_PM:
        raise ValueError("Y amplitude must be 0.000..1.000.")
    return value


def format_y_amplitude(value: int) -> str:
    return f"{value // 1000}.{value % 1000:03d}"


class ProtocolError(RuntimeError):
    """The response is incomplete, mismatched, or no longer synchronized."""


class ResponseTimeout(ProtocolError):
    pass


def normalize_command(text: str) -> str:
    text = text.strip().upper()
    if text in SIMPLE_COMMANDS:
        return text
    amplitude = re.fullmatch(r"YAMP +(.+)", text)
    if amplitude:
        return f"YAMP {format_y_amplitude(parse_y_amplitude(amplitude[1]))}"
    match = re.fullmatch(r"DELAY +([+-]?)([0-9]+)", text)
    if not match:
        raise ValueError("Use STATUS / START / MEMS_START / STOP / CLEAR / REF_ON / REF_OFF / DELAY n / YAMP 0.500.")
    sign, digits = match.groups()
    if len(digits) > 10:
        raise ValueError("Delay number is too large.")
    value = int(digits)
    if value > 0xFFFFFFFF:
        raise ValueError("Delay number exceeds uint32.")
    if not sign and not DELAY_MIN <= value <= DELAY_MAX:
        raise ValueError(f"Absolute delay must be {DELAY_MIN}..{DELAY_MAX} us.")
    return f"DELAY {sign}{value}"


def parse_status(line: str) -> dict[str, str | int]:
    if not line.startswith("STATUS "):
        raise ProtocolError("Not a H750 STATUS response.")
    fields: dict[str, str | int] = {}
    for token in line.split()[1:]:
        key, sep, value = token.partition("=")
        if not sep or not value or key in fields:
            raise ProtocolError("Malformed or duplicate STATUS field.")
        if key in NUMERIC_FIELDS or key in POWER_FIELDS or key in MEMS_FIELDS or key in OPTIONAL_NUMERIC_FIELDS or key in Y_AMP_FIELDS:
            if not re.fullmatch(r"[0-9]{1,10}", value) or int(value) > 0xFFFFFFFF:
                raise ProtocolError(f"Invalid STATUS number: {key}")
            fields[key] = int(value)
        else:
            fields[key] = value
    if not {"STATE", "ERROR", *NUMERIC_FIELDS} <= fields.keys():
        raise ProtocolError("Missing fields: check that the H750 experiment firmware is installed.")
    if fields["STATE"] not in STATES or fields["READY"] not in (0, 1) or fields["AT_SPEED"] not in (0, 1):
        raise ProtocolError("Invalid H750 state/flag.")
    # Older firmware has one physical SOS per Y slot. V11 can decimate for a
    # slow motion comparison without changing the physical SOS supervision.
    divider = fields.get("SOS_PER_SLOT", 1)
    if not isinstance(divider, int) or not 1 <= divider <= 65535:
        raise ProtocolError("Invalid SOS slot divider.")
    ramp_limit = 3800 * divider
    # V1 firmware remains readable; V2 must supply both relay flags together.
    if any(k in fields for k in POWER_FIELDS):
        if not all(fields.get(k) in (0, 1) for k in POWER_FIELDS):
            raise ProtocolError("Invalid or incomplete relay flags.")
    if any(k in fields for k in (*MEMS_FIELDS, "MEMS_PHASE")):
        ramp = fields.get("LINE_RAMP_US")
        if fields.get("MEMS_EN") not in (0, 1) or fields.get("MEMS_PHASE") not in MEMS_PHASES or not isinstance(ramp, int) or not 0 <= ramp < ramp_limit:
            raise ProtocolError("Invalid or incomplete MEMS sequence fields.")
        if "FLYBACK_RAMP_US" in fields and not 0 <= fields["FLYBACK_RAMP_US"] < ramp_limit:
            raise ProtocolError("Invalid flyback ramp duration.")
    # Firmware before MEMS-only operation has none of this group. New firmware
    # supplies the full group so a truncated/mixed response cannot hide its mode.
    if any(k in fields for k in MODE_FIELDS):
        if not all(k in fields for k in MODE_FIELDS) or fields["MODE"] not in MODES:
            raise ProtocolError("Invalid or incomplete scan mode fields.")
        period = fields["INTERNAL_PERIOD_US"]
        if (fields["MODE"] == "GECKO" and period != 0) or (fields["MODE"] == "MEMS_ONLY" and period == 0):
            raise ProtocolError("Invalid internal MEMS period for scan mode.")
    # Older firmware remains usable, but cannot expose live range controls.
    if any(k in fields for k in Y_AMP_FIELDS):
        if not all(k in fields for k in Y_AMP_FIELDS):
            raise ProtocolError("Incomplete Y amplitude fields.")
        maximum = fields["Y_AMP_MAX_PM"]
        if not 0 < maximum <= Y_AMP_MAX_PM or not all(0 <= fields[k] <= maximum for k in Y_AMP_FIELDS[:2]):
            raise ProtocolError("Invalid Y amplitude range.")
    return fields


@dataclass(frozen=True)
class Reply:
    command: str
    line: str
    fields: dict[str, str | int] | None = None

    @property
    def ok(self) -> bool:
        return not self.line.startswith("ERR:")


class UartClient:
    """Single-threaded request/reply client; caller serializes all transactions.

    Never retries a command: relative DELAY must not be applied twice. After a
    ProtocolError the caller must close/reconnect before issuing more commands.
    """

    def __init__(self, stream, on_line: Callable[[str], None] | None = None,
                 timeout: float = 1.5, clock: Callable[[], float] = time.monotonic):
        if not math.isfinite(timeout) or timeout <= 0:
            raise ValueError("Response timeout must be positive and finite.")
        self.stream = stream
        self.on_line = on_line or (lambda line: None)
        self.timeout = timeout
        self.clock = clock
        self.buffer = bytearray()
        self.synchronized = True

    def _line(self, deadline: float) -> str:
        while self.clock() < deadline:
            if b"\n" in self.buffer:
                raw, _, remaining = self.buffer.partition(b"\n")
                self.buffer = bytearray(remaining)
                if len(raw) > 1024:
                    raise ProtocolError("Serial line exceeds 1024 bytes.")
                try:
                    line = raw.rstrip(b"\r").decode("ascii")
                except UnicodeDecodeError as exc:
                    raise ProtocolError("Non-ASCII serial data: check the COM port and MCU firmware.") from exc
                if line:
                    self.on_line(line)
                    return line
            else:
                if len(self.buffer) > 1024:
                    raise ProtocolError("Serial line exceeds 1024 bytes.")
                self.buffer.extend(self.stream.read(256))
        raise ResponseTimeout("MCU response timeout; command was not retried.")

    def transact(self, command: str) -> Reply:
        command = normalize_command(command)
        if not self.synchronized:
            raise ProtocolError("Reconnect before sending another command.")
        payload = (command + "\n").encode("ascii")
        try:
            if self.stream.write(payload) != len(payload):
                raise ProtocolError("Incomplete serial write.")
            deadline = self.clock() + self.timeout
            base = command.split()[0]
            while True:
                line = self._line(deadline)
                if line.startswith("BOOT:"):
                    if command != "STATUS":
                        raise ProtocolError("MCU restarted during the command; reconnect and check STATUS.")
                    continue
                if line.startswith("ERR:"):
                    if line in ("ERR:UART_RX", "ERR:RX_OVERFLOW"):
                        raise ProtocolError(f"MCU receive stream was lost ({line}); reconnect and check STATUS.")
                    return Reply(command, line)
                if line.startswith("STATUS "):
                    fields = parse_status(line)
                    if command == "STATUS":
                        return Reply(command, line, fields)
                    continue  # A boot-time STATUS is not acknowledgement of START/DELAY.
                if line.startswith("ACK:"):
                    if base == "MODE" and line == "ACK:" + command:
                        return Reply(command, line)
                    elif base == "STOP" and re.fullmatch(r"ACK:STOP,[0-9]{1,5}", line):
                        count = int(line.partition(",")[2])
                        if count <= 15000:
                            return Reply(command, "ACK:STOP", {"WAVE_POINTS": count})
                    elif base == "YAMP":
                        amplitude = re.fullmatch(r"ACK:YAMP REQUESTED_PM=([0-9]{1,4}) APPLIED_PM=([0-9]{1,4})", line)
                        if amplitude:
                            requested, applied = map(int, amplitude.groups())
                            if requested == parse_y_amplitude(command.split()[1]) and 0 <= applied <= Y_AMP_MAX_PM:
                                return Reply(command, line, {"REQUESTED_PM": requested, "APPLIED_PM": applied})
                    elif base == "DELAY":
                        if re.fullmatch(r"ACK:DELAY REQUESTED_US=[0-9]{1,10}", line):
                            requested = int(line.partition("REQUESTED_US=")[2])
                            if DELAY_MIN <= requested <= DELAY_MAX:
                                return Reply(command, line)
                    elif line == f"ACK:{base}" and base != "STATUS":
                        return Reply(command, line)
                    raise ProtocolError(f"Unexpected acknowledgement while waiting for {base}: {line}")
                # Diagnostic text is logged, but cannot satisfy the request.
        except Exception:
            self.synchronized = False
            raise

    def best_effort_stop(self) -> None:
        """Attempt one STOP without claiming it was acknowledged."""
        try:
            # Finish a damaged/partial line first so STOP is a separate command.
            self.stream.write(b"\nSTOP\n")
        except Exception:
            pass

    def close(self) -> None:
        self.stream.close()


def list_ports() -> list[tuple[str, str]]:
    try:
        from serial.tools import list_ports as ports
    except ImportError:
        return []
    result = []
    for p in sorted(ports.comports(), key=lambda p: p.device):
        label = p.description or "Serial port"
        product = getattr(p, "product", None)
        if product and product not in label:
            label += f" · {product}"
        result.append((p.device, label))
    return result


def open_serial(port: str):
    try:
        import serial
    except ImportError as exc:
        raise RuntimeError("Install pyserial: python -m pip install -r requirements.txt") from exc
    stream = serial.Serial(port=None, baudrate=BAUDRATE, bytesize=serial.EIGHTBITS,
                           parity=serial.PARITY_NONE, stopbits=serial.STOPBITS_ONE,
                           timeout=0.02, write_timeout=0.5,
                           xonxoff=False, rtscts=False, dsrdtr=False)
    # No modem flow control. Leave adapter DTR/RTS disconnected from the MCU.
    stream.dtr = False
    stream.rts = False
    stream.port = port
    try:
        stream.open()
        stream.reset_input_buffer()
    except Exception:
        stream.close()
        raise
    return stream


class DemoSerial:
    """UI/protocol demonstration only; this does not model physical mirror motion."""

    def __init__(self, clock: Callable[[], float] = time.monotonic, *, sos_per_slot: int = 1):
        if not isinstance(sos_per_slot, int) or not 1 <= sos_per_slot <= 65535:
            raise ValueError("SOS slot divider must be 1..65535.")
        self.clock = clock
        self.rx = bytearray()
        self.closed = False
        self.state = "IDLE"
        self.error = "OK"
        self.delay = self.requested_delay = 500
        self.started: float | None = None
        self.power_on = False
        self.counts = (0, 0, 0)
        self.mode = "GECKO"
        self.sos_per_slot = sos_per_slot
        self.mems_slots = self.mems_frames = 0
        self.y_amp = self.requested_y_amp = 500
        self.y_amp_due: float | None = None
        self.stop_due: float | None = None

    @property
    def slot_period_us(self) -> int:
        return 4000 * self.sos_per_slot

    def _advance(self) -> None:
        if self.stop_due is not None and self.clock() >= self.stop_due:
            self.state = "IDLE"
            self.stop_due = None
            self.y_amp = self.requested_y_amp
            self.y_amp_due = None
        if self.y_amp_due is not None and self.started is not None and self.clock() >= self.y_amp_due:
            self.y_amp = self.requested_y_amp
            self.y_amp_due = None
        if self.started is None:
            return
        elapsed = self.clock() - self.started
        if self.mode == "MEMS_ONLY":
            self.state = "WAIT_MEMS" if elapsed < 0.24 else "RUNNING"
            self.mems_slots = max(0, int((elapsed - 0.24) / (self.slot_period_us / 1_000_000)))
            self.mems_frames = self.mems_slots // 25
            self.counts = (0, 0, 0)  # This test never emits a digitizer trigger.
            self.delay = self.requested_delay
            return
        if elapsed < 0.5:
            self.state = "WAIT_POWER"
        elif elapsed < 1.0:
            self.state = "WAIT_SPEED"
        elif elapsed < 1.24:
            self.state = "WAIT_MEMS"
        elif elapsed < 1.256:
            self.state = "WAIT_SYNC"
            self.delay = self.requested_delay
        else:
            self.state = "RUNNING"
            raw_sos = max(0, int((elapsed - 1.256) / 0.004))
            slots = raw_sos // self.sos_per_slot
            cycles, slot = divmod(slots, 25)
            self.counts = (raw_sos + 4, cycles * 24 + min(slot, 24), cycles + int(slot == 24))
            self.delay = self.requested_delay

    def _status(self) -> str:
        at_speed = int(self.mode == "GECKO" and self.started is not None and self.clock() - self.started >= 0.9)
        sos, lines, frames = self.counts
        period = 4000 if self.mode == "GECKO" and self.state in {"WAIT_SYNC", "RUNNING"} else 0
        phase = "SCANNING" if self.state in {"WAIT_SYNC", "RUNNING"} else "OFF"
        if self.state == "STOPPING":
            phase = "MOVE_CENTER"
        if self.state == "WAIT_MEMS":
            elapsed = self.clock() - self.started - (1.0 if self.mode == "GECKO" else 0)
            phase = "BIAS_HOLD" if elapsed < 0.02 else ("MOVE_START" if elapsed < 0.22 else "START_HOLD")
        line_ramp = 80000 if self.sos_per_slot == 25 else 0
        flyback_ramp = 80000 if self.sos_per_slot == 25 else 500
        internal_period = self.slot_period_us if self.mode == "MEMS_ONLY" else 0
        return (f"STATUS STATE={self.state} ERROR={self.error} READY=1 AT_SPEED={at_speed} "
                f"REF_HZ=1500 Y_LINES=24 FRAME_SLOTS=25 DELAY_US={self.delay} "
                f"REQUESTED_DELAY_US={self.requested_delay} SOS_PERIOD_US={period} "
                f"SOS={sos} LINES={lines} FRAMES={frames} POWER_CMD={int(self.power_on)} SHUTDOWN_PENDING={int(self.state == 'STOPPING')} "
                f"MEMS_EN={int(phase != 'OFF')} MEMS_PHASE={phase} LINE_RAMP_US={line_ramp} FLYBACK_RAMP_US={flyback_ramp} "
                f"SOS_PER_SLOT={self.sos_per_slot} MODE={self.mode} MEMS_SLOTS={self.mems_slots} "
                f"MEMS_FRAMES={self.mems_frames} INTERNAL_PERIOD_US={internal_period} "
                f"Y_AMP_PM={self.y_amp} REQUESTED_Y_AMP_PM={self.requested_y_amp} Y_AMP_MAX_PM={Y_AMP_MAX_PM}")

    def write(self, data: bytes) -> int:
        if self.closed:
            raise OSError("Demo connection is closed.")
        self._advance()
        command = data.decode("ascii").strip()
        if command == "MODE GECKO":
            reply = "ACK:MODE GECKO"  # This simulator covers only the Gecko controls.
        elif command == "STATUS":
            reply = self._status()
        elif command in {"START", "MEMS_START"}:
            if self.state != "IDLE":
                reply = "ERR:BAD_STATE"
            else:
                self.started = self.clock()
                self.mode = "MEMS_ONLY" if command == "MEMS_START" else "GECKO"
                self.state = "WAIT_MEMS" if self.mode == "MEMS_ONLY" else "WAIT_POWER"
                self.power_on = self.mode == "GECKO"
                self.counts = (0, 0, 0)
                self.mems_slots = self.mems_frames = 0
                reply = f"ACK:{command}"
        elif command == "STOP":
            pending_range = self.stop_due is not None or (self.y_amp != self.requested_y_amp and self.started is not None)
            self.started = None
            self.power_on = False
            # Model the park wait when a deferred range is outstanding, so the
            # UI does not claim that STOP applied it before IDLE is reached.
            if self.state != "FAULT":
                self.state = "STOPPING" if pending_range else "IDLE"
                self.stop_due = (self.stop_due or self.clock() + 0.22) if pending_range else None
                self.delay = self.requested_delay
                if not pending_range:
                    self.y_amp = self.requested_y_amp
                    self.y_amp_due = None
            reply = "ACK:STOP,0"
        elif command == "CLEAR":
            if self.state == "FAULT":
                self.state, self.error = "IDLE", "OK"
            reply = "ACK:CLEAR"
        elif command in {"REF_ON", "REF_OFF"}:
            reply = f"ACK:{command}" if self.state == "IDLE" else "ERR:BAD_STATE"
        elif command.startswith("DELAY "):
            value = command.split()[1]
            delay = self.requested_delay + int(value) if value.startswith(("+", "-")) else int(value)
            if self.state == "FAULT":
                reply = "ERR:BAD_STATE"
            elif not DELAY_MIN <= delay <= DELAY_MAX:
                reply = "ERR:BAD_CONFIG"
            else:
                self.requested_delay = delay
                if self.state == "IDLE":
                    self.delay = delay
                reply = f"ACK:DELAY REQUESTED_US={delay}"
        elif command.startswith("YAMP "):
            try:
                amplitude = parse_y_amplitude(command.split()[1])
            except (ValueError, IndexError):
                reply = "ERR:BAD_CONFIG"
            else:
                if self.state in {"FAULT", "STOPPING"}:
                    reply = "ERR:BAD_STATE"
                else:
                    self.requested_y_amp = amplitude
                    if self.state == "IDLE":
                        self.y_amp = amplitude
                        self.y_amp_due = None
                    elif self.started is not None:
                        first_slot = self.started + (0.24 if self.mode == "MEMS_ONLY" else 1.256)
                        slot_period = self.slot_period_us / 1_000_000
                        frame_period = slot_period * 25
                        first_flyback = first_slot + slot_period * 24
                        if self.clock() < first_flyback:
                            self.y_amp_due = first_flyback
                        else:
                            next_frame = math.floor((self.clock() - first_flyback) / frame_period) + 1
                            self.y_amp_due = first_flyback + next_frame * frame_period
                    reply = f"ACK:YAMP REQUESTED_PM={amplitude} APPLIED_PM={self.y_amp}"
        else:
            reply = "ERR:UNKNOWN_COMMAND"
        self.rx.extend((reply + "\r\n").encode("ascii"))
        return len(data)

    def read(self, size: int = 1) -> bytes:
        result = bytes(self.rx[:size])
        del self.rx[:size]
        if not result:
            time.sleep(0.005)
        return result

    def close(self) -> None:
        self.closed = True
