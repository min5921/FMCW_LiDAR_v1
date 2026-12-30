"""STM32H750 FMCW_LiDAR_MCU controller. Python 3.8+, pyserial 3.5.

Protocol and DAC conversion match min5921/FMCW_LiDAR_v1 commit
5a820daeb3f55f5d3e622f84995cb88c11d52411. Opening a connection sends STOP.
No START is sent until the operator explicitly requests it.
"""
from __future__ import annotations

import argparse
import math
import queue
import threading
import time
from collections import deque
from dataclasses import dataclass
from pathlib import Path

RATE = 100000
MAX_POINTS = 15000
DEFAULT_WAVEFORM = Path(__file__).resolve().with_name("mems_xym_100ksps.txt")


class ProtocolError(RuntimeError):
    pass


class Cancelled(RuntimeError):
    pass


@dataclass
class Waveform:
    frames: list
    source_count: int
    source_rate: float
    marker_edges: int
    name: str

    def summary(self):
        return ("{} points | 100 kS/s | {:.2f} ms/frame | {} marker edges"
                .format(len(self.frames), len(self.frames) / RATE * 1000,
                        self.marker_edges))


def dac_code(normalized):
    # C++ mirrorCode: bias 90 V, differential span 120 V, full scale 200 V.
    voltage = 90.0 + max(-1.0, min(1.0, normalized)) * 60.0
    return int(math.floor(voltage / 200.0 * 65535.0 + 0.5))


def load_waveform(path):
    rows = []
    source_rate = None
    with open(path, "r", encoding="utf-8-sig") as handle:
        for number, line in enumerate(handle, 1):
            fields = line.split()
            if not fields:
                continue
            if source_rate is None:
                if len(fields) != 2 or fields[0].lower() != "sps":
                    raise ValueError("First nonempty line must be: sps 100000")
                source_rate = float(fields[1])
                if not math.isfinite(source_rate) or source_rate <= 0:
                    raise ValueError("Sample rate must be finite and positive")
                continue
            if len(fields) != 3:
                raise ValueError("Line {}: expected X Y M".format(number))
            row = tuple(float(value) for value in fields)
            if not all(math.isfinite(value) for value in row):
                raise ValueError("Line {}: non-finite X/Y/M value".format(number))
            rows.append(row)
    if len(rows) < 2:
        raise ValueError("Waveform requires at least two points")
    count = len(rows) if abs(source_rate - RATE) < 1e-9 else round(len(rows) * RATE / source_rate)
    if not 2 <= count <= MAX_POINTS:
        raise ValueError("Waveform at 100 kS/s must contain 2..15000 points; got {}".format(count))
    frames = []
    for index in range(count):
        if abs(source_rate - RATE) < 1e-9:
            x, y, marker = rows[index]
        else:
            position = index * source_rate / RATE
            lower = math.floor(position)
            if lower >= len(rows) - 1:
                x, y, marker = rows[-1]
            else:
                fraction = position - lower
                left, right = rows[lower], rows[lower + 1]
                x = left[0] + (right[0] - left[0]) * fraction
                y = left[1] + (right[1] - left[1]) * fraction
                # nearbyint in the repository uses ties-to-even, like round().
                marker = rows[min(round(position), len(rows) - 1)][2]
        frames.append((dac_code(x), dac_code(-x), dac_code(y), dac_code(-y),
                       255 if marker >= 0.5 else 0))
    edges = sum(frame[4] >= 200 and frames[index - 1][4] < 200
                for index, frame in enumerate(frames))
    if not edges:
        raise ValueError("Waveform requires at least one cyclic M rising edge")
    return Waveform(frames, len(rows), source_rate, edges, Path(path).name)


class DemoSerial:
    """In-memory implementation of the firmware line protocol; no hardware I/O."""
    demo = True

    def __init__(self):
        self.rx = bytearray(b"BOOT:FMCW_MCU_DIAG_V1\r\nBOOT:READY\r\n")
        self.tx = bytearray()
        self.frames = []
        self.history = []
        self.playing = False
        self.closed = False

    @property
    def in_waiting(self):
        return len(self.rx)

    def reply(self, text):
        self.rx.extend((text + "\r\n").encode("ascii"))

    def write(self, data):
        data = bytes(data)
        self.tx.extend(data)
        while b"\n" in self.tx:
            line, _, rest = self.tx.partition(b"\n")
            self.tx = bytearray(rest)
            text = line.decode("ascii").replace("\r", "")
            self.history.append(text)
            if text == "STOP":
                self.playing = False
                self.reply("ACK:STOP,{}".format(len(self.frames)))
            elif text == "CLR":
                self.playing = False
                self.frames.clear()
                self.reply("ACK:CLR")
            elif text == "LOAD_DONE":
                self.reply("ACK:LOAD_DONE,{}".format(len(self.frames)))
            elif text == "MODE WAVEFORM":
                self.reply("ACK:MODE WAVEFORM" if not self.playing else "ERR:BAD_STATE")
            elif text == "START":
                if not self.frames:
                    self.reply("ERR:START_NO_DATA")
                elif self.playing:
                    self.reply("ERR:START_FAILED")
                else:
                    self.playing = True
                    self.reply("ACK:START")
            elif text.startswith("DATA,"):
                try:
                    values = tuple(int(value) for value in text.split(",")[1:])
                    if len(values) != 5:
                        raise ValueError()
                    if any(not 0 <= value <= 65535 for value in values[:4]) or not 0 <= values[4] <= 255:
                        self.reply("ERR:DATA_RANGE")
                    elif self.playing:
                        self.reply("ERR:BUSY")
                    elif len(self.frames) >= MAX_POINTS:
                        self.reply("ERR:BUFFER_FULL")
                    else:
                        self.frames.append(values)  # No ACK for individual DATA.
                except ValueError:
                    self.reply("ERR:BAD_DATA")
            else:
                self.reply("ERR:UNKNOWN_CMD:" + text)
        return len(data)

    def read(self, size=1):
        result = bytes(self.rx[:size])
        del self.rx[:size]
        return result

    def flush(self):
        pass

    def close(self):
        self.closed = True


def open_serial(port):
    try:
        import serial
    except ImportError as exc:
        raise RuntimeError("Install pyserial: python -m pip install -r requirements.txt") from exc
    stream = serial.Serial(port=None, baudrate=115200, bytesize=8,
                           parity="N", stopbits=1, timeout=0.05,
                           write_timeout=2, xonxoff=False, rtscts=False, dsrdtr=False)
    stream.dtr = False
    stream.rts = False
    stream.port = port
    stream.open()
    return stream


def available_ports():
    try:
        from serial.tools import list_ports
        return [(port.device, port.description) for port in list_ports.comports()]
    except ImportError:
        return []


class H750Client:
    def __init__(self, stream, log=lambda text: None, timeout=3.0):
        self.stream, self.log, self.timeout = stream, log, timeout
        self.partial = bytearray()
        self.lines = deque()
        self.count = 0
        self.ready = False
        self.running = False
        self.waveform_name = ""

    def _read(self, wait=False):
        pending = self.stream.in_waiting
        if pending or wait:
            data = self.stream.read(min(4096, max(1, pending)))
            self.partial.extend(data)
            if len(self.partial) > 16384:
                raise ProtocolError("MCU response exceeded line buffer limit")
            while b"\n" in self.partial:
                line, _, rest = self.partial.partition(b"\n")
                self.partial = bytearray(rest)
                text = line.decode("ascii", errors="replace").strip()
                if text:
                    self.lines.append(text)
                    self.log("RX < " + text)
            if not data and wait:
                time.sleep(0.002)

    def _check_errors(self, strict=True):
        self._read()
        while self.lines:
            line = self.lines.popleft()
            if strict and line.startswith("ERR:"):
                self.ready = self.running = False
                raise ProtocolError(line)
            if line.startswith("BOOT:"):
                self.ready = self.running = False
                self.count = 0
                self.waveform_name = ""

    def poll(self):
        self._check_errors()

    def _write(self, data):
        view = memoryview(data)
        while view:
            sent = self.stream.write(view)
            if not sent:
                raise ProtocolError("Serial write made no progress")
            view = view[sent:]

    def command(self, command, cancel=None):
        # An earlier command error must never prevent sending STOP.
        self._check_errors(strict=command != "STOP")
        if cancel is not None and cancel.is_set():
            raise Cancelled("Operation cancelled")
        self.log("TX > " + command)
        self._write((command + "\n").encode("ascii"))
        deadline = time.monotonic() + self.timeout
        prefix = "ACK:" + command
        while time.monotonic() < deadline:
            if cancel is not None and cancel.is_set():
                raise Cancelled("Operation cancelled")
            self._read(wait=True)
            while self.lines:
                line = self.lines.popleft()
                if line.startswith("ERR:") and command != "STOP":
                    self.ready = self.running = False
                    raise ProtocolError(line)
                if line.startswith("BOOT:"):
                    self.ready = self.running = False
                    self.count = 0
                    self.waveform_name = ""
                    if command in ("START", "LOAD_DONE"):
                        raise ProtocolError("MCU rebooted while waiting for " + prefix + "; upload the waveform again")
                if command in ("STOP", "LOAD_DONE") and line.startswith(prefix + ","):
                    try:
                        count = int(line[len(prefix) + 1:])
                    except ValueError as exc:
                        raise ProtocolError("Invalid MCU count: " + line) from exc
                    if not 0 <= count <= MAX_POINTS:
                        raise ProtocolError("Invalid MCU count: " + line)
                    return count
                if (command in ("START", "CLR") or command.startswith("MODE ")) and line == prefix:
                    return None
                # BOOT diagnostics and ACKs for other commands are logged, not accepted.
        detail = ("; upload was verified. Check MCU Run/Resume (F8) and playback error log"
                  if command == "START" else "; check UART4/115200 and firmware")
        raise ProtocolError("Timeout waiting for " + prefix + detail)

    def stop(self):
        count = self.command("STOP")
        self.running = False
        if count != self.count:
            self.ready = False
        self.count = count
        return count

    def select_waveform_mode(self):
        # New combined firmware has modes; the original H750 has only waveform mode.
        try:
            self.command("MODE WAVEFORM")
        except ProtocolError as exc:
            if str(exc) not in ("ERR:UNKNOWN_CMD:MODE WAVEFORM", "ERR:UNKNOWN_COMMAND"):
                raise
            self.log("Original H750 waveform firmware detected")

    def clear(self):
        self.ready = False
        self.command("CLR")
        self.count = 0
        self.running = False
        self.waveform_name = ""

    def upload(self, waveform, cancel=None, progress=lambda current, total: None):
        frames = waveform.frames
        if not 1 <= len(frames) <= MAX_POINTS:
            raise ValueError("Upload requires 1..15000 points")
        for frame in frames:
            if (len(frame) != 5 or any(type(value) is not int for value in frame)
                    or any(not 0 <= value <= 65535 for value in frame[:4])
                    or not 0 <= frame[4] <= 255):
                raise ValueError("Invalid DAC/marker frame")
        self.ready = False
        self.stop()
        self.clear()
        try:
            for offset in range(0, len(frames), 8):
                if cancel is not None and cancel.is_set():
                    raise Cancelled("Upload cancelled; partial waveform will be cleared")
                chunk = frames[offset:offset + 8]
                data = "".join("DATA,{},{},{},{},{}\n".format(*frame) for frame in chunk)
                self._write(data.encode("ascii"))
                self.stream.flush()
                self._check_errors()
                progress(min(offset + 8, len(frames)), len(frames))
                if not getattr(self.stream, "demo", False):
                    if cancel is not None:
                        cancel.wait(0.003)
                    else:
                        time.sleep(0.003)
            count = self.command("LOAD_DONE", cancel)
            if count != len(frames):
                raise ProtocolError("Uploaded {} points but MCU reports {}".format(len(frames), count))
            self.count = count
            self.ready = True
            self.waveform_name = waveform.name
            self.log("Upload verified: " + waveform.summary())
        except BaseException:
            self.ready = False
            try:
                self.stop()
                self.clear()
            except Exception as cleanup_error:
                self.log("Upload cleanup failed: " + str(cleanup_error))
            raise

    def start(self, cancel=None):
        if not self.ready or not self.count:
            raise ProtocolError("Upload and verify a waveform before START")
        if self.running:
            raise ProtocolError("Already running")
        try:
            self.command("START", cancel)
        except Exception:
            self.ready = self.running = False
            raise
        self.running = True

    def close(self):
        try:
            self.stop()
        finally:
            self.stream.close()


class Worker(threading.Thread):
    def __init__(self, events):
        super().__init__(daemon=True)
        self.events = events
        self.jobs = queue.PriorityQueue()
        self.cancel = threading.Event()
        self.client = None
        self.serial_number = 0

    def submit(self, action, argument=None):
        if action in ("stop", "disconnect", "close"):
            self.cancel.set()
        elif action != "poll":
            self.cancel.clear()
        self.serial_number += 1
        self.jobs.put((0 if action in ("stop", "disconnect", "close") else 2 if action == "poll" else 1,
                       self.serial_number, action, argument))

    def log(self, text):
        self.events.put(("log", text))

    def publish(self):
        client = self.client
        self.events.put(("state", dict(connected=client is not None,
                                      ready=bool(client and client.ready),
                                      running=bool(client and client.running),
                                      count=client.count if client else 0,
                                      waveform=client.waveform_name if client else "")))

    def disconnect(self):
        if self.client is not None:
            try:
                self.client.close()
            except Exception as exc:
                self.events.put(("error", "STOP 응답 미확인: " + str(exc)))
            finally:
                self.client = None

    def run(self):
        while True:
            _, _, action, argument = self.jobs.get()
            try:
                if action == "connect":
                    stream = DemoSerial() if argument == "DEMO" else open_serial(argument)
                    self.client = H750Client(stream, self.log)
                    self.client.stop()
                    self.client.select_waveform_mode()
                    self.log("Connected. Upload a waveform before START.")
                elif action in ("close", "disconnect"):
                    self.disconnect()
                    if action == "close":
                        self.events.put(("closed", None))
                        return
                elif action == "poll":
                    if self.client is not None:
                        self.client.poll()
                elif self.client is None:
                    raise ProtocolError("먼저 COM 포트에 연결하세요.")
                elif action in ("upload", "start") and self.cancel.is_set():
                    raise Cancelled("Queued operation cancelled")
                elif action == "upload":
                    waveform = load_waveform(argument)
                    self.log(waveform.summary())
                    self.client.upload(waveform, self.cancel,
                                       lambda current, total: self.events.put(("progress", (current, total))))
                elif action == "start":
                    self.client.start(self.cancel)
                elif action == "stop":
                    self.client.stop()
                elif action == "clear":
                    self.client.stop()
                    self.client.clear()
                elif action == "count":
                    count = self.client.command("LOAD_DONE")
                    if count != self.client.count:
                        self.client.ready = False
                    self.client.count = count
            except Cancelled as exc:
                self.log(str(exc))
                if self.client is not None:
                    try:
                        self.client.stop()
                    except Exception as stop_error:
                        self.events.put(("error", "STOP 응답 미확인: " + str(stop_error)))
                        self.disconnect()
            except Exception as exc:
                self.events.put(("error", str(exc)))
                self.disconnect()
            finally:
                self.publish()
                self.events.put(("polled" if action == "poll" else "done", action))


class App:
    def __init__(self, root, args):
        import tkinter as tk
        from tkinter import ttk
        self.root = root
        self.events = queue.Queue()
        self.worker = Worker(self.events)
        self.worker.start()
        self.pending = 0
        self.closing = False
        self.stop_pending = False
        self.poll_pending = False
        self.last_poll = 0.0
        self.state = dict(connected=False, ready=False, running=False, count=0, waveform="")
        root.title("STM32H750 · WAVEFORM · 업로드 파형 재생")
        root.geometry("900x600")
        root.minsize(760, 480)
        root.protocol("WM_DELETE_WINDOW", self.on_close)
        panel = ttk.Frame(root, padding=14)
        panel.pack(fill="both", expand=True)
        self.port = tk.StringVar(value="DEMO" if args.demo else args.port)
        self.path = tk.StringVar(value=str(args.waveform))
        self.status = tk.StringVar(value="연결 대기 · 연결 시 STOP을 전송합니다.")
        row = ttk.Frame(panel)
        row.pack(fill="x", pady=(0, 10))
        ttk.Label(row, text="UART4 · 115200 8-N-1    COM 포트").pack(side="left")
        self.port_box = ttk.Combobox(row, textvariable=self.port, width=16)
        self.port_box.pack(side="left", padx=8)
        self.refresh_button = ttk.Button(row, text="새로고침", command=self.refresh_ports)
        self.refresh_button.pack(side="left")
        self.connect_button = ttk.Button(row, text="연결", command=self.connect)
        self.connect_button.pack(side="left", padx=8)
        self.disconnect_button = ttk.Button(row, text="연결 해제", command=lambda: self.submit("disconnect"))
        self.disconnect_button.pack(side="left")
        row = ttk.Frame(panel)
        row.pack(fill="x", pady=(0, 10))
        ttk.Label(row, text="X/Y/M 파형").pack(side="left")
        ttk.Entry(row, textvariable=self.path).pack(side="left", fill="x", expand=True, padx=8)
        ttk.Button(row, text="파일 선택", command=self.browse).pack(side="left")
        ttk.Label(panel, text="WAVEFORM · 연결 → 파형 업로드 → 검증 → START → STOP", font=("맑은 고딕", 11)).pack(anchor="w", pady=5)
        ttk.Label(panel, text="업로드한 X/Y/M 데이터를 사용합니다. 폴리곤 제어와 SOS 동기는 GECKO 모드에서 사용하세요.").pack(anchor="w")
        row = ttk.Frame(panel)
        row.pack(fill="x", pady=10)
        self.upload_button = ttk.Button(row, text="파형 업로드", command=lambda: self.submit("upload", self.path.get()))
        self.upload_button.pack(side="left", padx=(0, 8))
        self.start_button = ttk.Button(row, text="START", command=lambda: self.submit("start"))
        self.start_button.pack(side="left", padx=8)
        self.stop_button = tk.Button(row, text="STOP / 업로드 취소", bg="#b42318", fg="white",
                                     activebackground="#912018", activeforeground="white",
                                     command=lambda: self.submit("stop"), padx=14, pady=4)
        self.stop_button.pack(side="left", padx=8)
        self.count_button = ttk.Button(row, text="적재 수 확인", command=lambda: self.submit("count"))
        self.count_button.pack(side="left", padx=8)
        self.clear_button = ttk.Button(row, text="버퍼 지우기", command=lambda: self.submit("clear"))
        self.clear_button.pack(side="left", padx=8)
        self.progress = ttk.Progressbar(panel, maximum=100)
        self.progress.pack(fill="x", pady=5)
        ttk.Label(panel, textvariable=self.status, wraplength=840).pack(anchor="w", pady=(5, 10))
        box = ttk.Frame(panel)
        box.pack(fill="both", expand=True)
        self.log_box = tk.Text(box, height=16, font=("Consolas", 10), wrap="word", state="disabled")
        self.log_box.pack(side="left", fill="both", expand=True)
        scroll = ttk.Scrollbar(box, command=self.log_box.yview)
        scroll.pack(side="right", fill="y")
        self.log_box.configure(yscrollcommand=scroll.set)
        self.refresh_ports()
        self.update_controls()
        self.pump_id = root.after(40, self.pump)

    def refresh_ports(self):
        ports = available_ports()
        self.port_box["values"] = [name for name, _ in ports] + ["DEMO"]
        if not self.port.get() and ports:
            self.port.set(ports[0][0])

    def browse(self):
        from tkinter import filedialog
        path = filedialog.askopenfilename(parent=self.root, title="X/Y/M waveform",
                                          filetypes=[("Waveform", "*.txt"), ("All files", "*.*")])
        if path:
            self.path.set(path)

    def connect(self):
        port = self.port.get().strip()
        if port:
            self.submit("connect", port)

    def submit(self, action, argument=None):
        self.pending += 1
        if action in ("stop", "disconnect", "close"):
            self.stop_pending = True
        if action == "upload":
            self.progress["value"] = 0
        self.status.set("처리 중: " + action)
        self.worker.submit(action, argument)
        self.update_controls()

    def update_controls(self):
        idle = not self.pending and not self.closing
        connected = self.state["connected"]
        def enable(widget, allowed):
            widget.configure(state="normal" if allowed else "disabled")
        enable(self.connect_button, idle and not connected)
        enable(self.port_box, idle and not connected)
        enable(self.refresh_button, idle and not connected)
        enable(self.disconnect_button, connected and idle)
        enable(self.upload_button, connected and idle and not self.state["running"])
        enable(self.start_button, connected and idle and self.state["ready"] and not self.state["running"])
        enable(self.stop_button, connected and not self.closing and not self.stop_pending)
        enable(self.count_button, connected and idle and not self.state["running"])
        enable(self.clear_button, connected and idle and not self.state["running"])

    def append_log(self, text):
        self.log_box.configure(state="normal")
        self.log_box.insert("end", time.strftime("%H:%M:%S ") + text + "\n")
        self.log_box.see("end")
        self.log_box.configure(state="disabled")

    def pump(self):
        from tkinter import messagebox
        try:
            while True:
                kind, value = self.events.get_nowait()
                if kind == "log":
                    self.append_log(value)
                elif kind == "progress":
                    current, total = value
                    self.progress["value"] = current / total * 100
                    self.status.set("업로드: {} / {} points".format(current, total))
                elif kind == "state":
                    self.state = value
                    if self.pending == 0 or not value['connected']:
                        self.refresh_status()
                elif kind == "error":
                    self.append_log("ERROR: " + value)
                    if not self.closing:
                        title = "H750 재생 오류" if value.startswith("ERR:PLAYBACK_") else "H750 통신 오류"
                        messagebox.showerror(title, value, parent=self.root)
                elif kind == "polled":
                    self.poll_pending = False
                elif kind == "done":
                    self.pending -= 1
                    if value in ("stop", "disconnect", "close"):
                        self.stop_pending = False
                    if not self.pending:
                        self.refresh_status()
                elif kind == "closed":
                    self.root.destroy()
                    return
                self.update_controls()
        except queue.Empty:
            pass
        if (self.state['connected'] and not self.closing and self.pending == 0 and
                not self.poll_pending and time.monotonic() - self.last_poll >= 0.25):
            self.poll_pending = True
            self.last_poll = time.monotonic()
            self.worker.submit('poll')
        self.pump_id = self.root.after(40, self.pump)

    def refresh_status(self):
        state = self.state
        label = ("START 응답 확인" if state["running"] else
                 "업로드 검증 완료" if state["ready"] else "파형 업로드 필요")
        self.status.set(("{} · {} points · {}".format(label, state["count"], state["waveform"]))
                        if state["connected"] else "연결 대기")

    def on_close(self):
        if not self.closing:
            self.closing = True
            self.submit("close")


def run_cli(args):
    if not args.demo and not args.port:
        raise ValueError("--cli requires --port COMn or --demo")
    stream = DemoSerial() if args.demo else open_serial(args.port)
    client = H750Client(stream, print)
    try:
        client.stop()
        client.select_waveform_mode()
        print("Commands: upload, start, stop, count, clear, quit")
        print("Waveform: " + str(args.waveform))
        while True:
            try:
                command = input("H750> ").strip().lower()
            except EOFError:
                break
            if command in ("quit", "exit", "q"):
                break
            try:
                if command == "upload":
                    waveform = load_waveform(args.waveform)
                    print(waveform.summary())
                    client.upload(waveform)
                elif command == "start":
                    client.start()
                elif command == "stop":
                    client.stop()
                elif command == "count":
                    print("Loaded points:", client.command("LOAD_DONE"))
                elif command == "clear":
                    client.stop()
                    client.clear()
                elif command:
                    print("Unknown command; use upload/start/stop/count/clear/quit")
            except (ProtocolError, ValueError) as exc:
                # Close the link on transaction errors; the outer finally sends STOP.
                print("ERROR:", exc)
                return 1
    except KeyboardInterrupt:
        print("\nStopping...")
    finally:
        client.close()
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="", help="USB-UART port, for example COM4")
    parser.add_argument("--waveform", type=Path, default=DEFAULT_WAVEFORM, help="sps + X Y M file")
    parser.add_argument("--demo", action="store_true", help="Virtual MCU; does not open a physical port")
    parser.add_argument("--cli", action="store_true", help="Interactive command-line controller")
    parser.add_argument("--list-ports", action="store_true", help="List COM ports and exit")
    parser.add_argument("--dry-run", action="store_true", help="Validate/convert waveform without serial I/O")
    args = parser.parse_args()
    try:
        if args.list_ports:
            for name, description in available_ports():
                print("{}: {}".format(name, description))
            return 0
        if args.dry_run:
            waveform = load_waveform(args.waveform)
            print(waveform.summary())
            print("Source: {} points at {} sps".format(waveform.source_count, waveform.source_rate))
            print("First DATA frame:", waveform.frames[0])
            return 0
        if args.cli:
            return run_cli(args)
        import tkinter as tk
        root = tk.Tk()
        App(root, args)
        root.mainloop()
        return 0
    except Exception as exc:
        print("ERROR:", exc)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
