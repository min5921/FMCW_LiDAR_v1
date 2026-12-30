"""Button/terminal tester for FMCW H750 Gecko/MEMS experiment firmware."""
from __future__ import annotations

import argparse
import itertools
import queue
import threading
import time
from dataclasses import dataclass, field

from h750_gecko_uart import (
    DELAY_MAX, DELAY_MIN, DemoSerial, ProtocolError, Reply, UartClient,
    Y_AMP_FIELDS, format_y_amplitude, parse_y_amplitude,
    list_ports, normalize_command, open_serial, parse_status,
)

DEMO_PORT = "DEMO (가상 MCU)"


@dataclass(order=True)
class Job:
    priority: int
    number: int
    action: str = field(compare=False)
    argument: str = field(default="", compare=False)


class Worker(threading.Thread):
    """Only this thread owns serial I/O; STOP/close precede queued status polls."""

    def __init__(self, events: queue.Queue):
        super().__init__(daemon=True)
        self.events = events
        self.jobs: queue.PriorityQueue[Job] = queue.PriorityQueue()
        self.client: UartClient | None = None

    def send(self, command: str) -> Reply:
        if self.client is None:
            raise RuntimeError("연결되지 않았습니다.")
        self.events.put(("tx", command))
        return self.client.transact(command)

    def close_link(self) -> None:
        if self.client is not None:
            try:
                self.client.close()
            except Exception as exc:
                self.events.put(("info", f"포트 닫기: {exc}"))
            self.client = None

    def cancel_queued_commands(self) -> None:
        """Queued START/MEMS_START must never execute after the user's STOP/close."""
        retained = []
        while True:
            try:
                queued = self.jobs.get_nowait()
            except queue.Empty:
                break
            if queued.action == "command":
                self.events.put(("info", f"대기 명령 취소: {queued.argument}"))
                self.events.put(("done", queued.number))
            else:
                retained.append(queued)
        for queued in retained:
            self.jobs.put(queued)

    def run(self) -> None:
        while True:
            job = self.jobs.get()
            if job.action == "shutdown":
                self.close_link()
                return
            try:
                if job.action == "close" or (job.action == "command" and job.argument == "STOP"):
                    self.cancel_queued_commands()
                if job.action == "connect":
                    stream = DemoSerial() if job.argument == DEMO_PORT else open_serial(job.argument)
                    self.client = UartClient(stream, lambda line: self.events.put(("rx", line)))
                    for setup in ("STATUS", "STOP", "MODE GECKO"):
                        response = self.send(setup)
                        if not response.ok:
                            raise ProtocolError(response.line)
                    reply = self.send("STATUS")  # Opening a port never starts the scanner.
                    if not reply.ok:
                        raise ProtocolError(reply.line)
                    self.events.put(("connected", job.argument))
                    self.events.put(("reply", reply))
                elif job.action == "command":
                    if self.client is None:
                        self.events.put(("info", f"연결 해제로 명령 취소: {job.argument}"))
                    else:
                        self.events.put(("reply", self.send(job.argument)))
                elif job.action == "close":
                    confirmed, reason = False, ""
                    if self.client is not None:
                        try:
                            reply = self.send("STOP")
                            confirmed = reply.ok and reply.line == "ACK:STOP"
                            if not confirmed:
                                reason = reply.line
                        except Exception as exc:
                            reason = str(exc)
                            self.client.best_effort_stop()
                        finally:
                            self.close_link()
                    self.events.put(("closed", (confirmed, reason)))
            except Exception as exc:
                unconfirmed = self.client is not None and job.action != "connect"
                if self.client is not None and job.action != "connect":
                    self.client.best_effort_stop()
                self.close_link()
                self.cancel_queued_commands()
                self.events.put(("error", (str(exc), unconfirmed)))
            finally:
                self.events.put(("done", job.number))


class Tester:
    def __init__(self, root, port: str = "", demo: bool = False):
        import tkinter as tk
        from tkinter import ttk

        self.tk, self.ttk, self.root = tk, ttk, root
        self.events: queue.Queue = queue.Queue()
        self.worker = Worker(self.events)
        self.worker.start()
        self.numbers = itertools.count(1)
        self.pending: dict[int, tuple[str, str]] = {}
        self.connected = False
        self.closing = False
        self.last_status: dict | None = None
        self.port = tk.StringVar(value=DEMO_PORT if demo else port)
        self.connection = tk.StringVar(value="연결 안 됨 · USB-UART 어댑터의 COM 포트를 선택하세요.")
        self.observed = tk.StringVar(value="아직 MCU 상태를 조회하지 않았습니다.")
        self.auto_status = tk.BooleanVar(value=True)
        self.delay = tk.StringVar(value="500")
        self.y_amplitude = tk.StringVar(value="0.500")
        self.y_range_status = tk.StringVar(value="범위 조절 지원 여부는 연결 후 STATUS로 확인합니다.")
        self.values = {}
        self.control_buttons = []
        self.range_buttons = []

        root.title("FMCW H750 · UART · Gecko / MEMS 테스트")
        root.geometry("1040x1020")
        root.minsize(980, 900)
        root.columnconfigure(0, weight=1)
        root.rowconfigure(5, weight=1)

        connection = ttk.LabelFrame(root, text="UART 연결", padding=10)
        connection.grid(row=0, column=0, sticky="ew", padx=12, pady=(12, 6))
        ttk.Label(connection, text="포트").grid(row=0, column=0, padx=(0, 6))
        self.port_box = ttk.Combobox(connection, textvariable=self.port, width=29)
        self.port_box.grid(row=0, column=1, padx=4)
        self.refresh_button = ttk.Button(connection, text="새로고침", command=self.refresh_ports)
        self.refresh_button.grid(row=0, column=2, padx=4)
        self.connect_button = ttk.Button(connection, text="연결", command=self.connect)
        self.connect_button.grid(row=0, column=3, padx=4)
        self.disconnect_button = ttk.Button(connection, text="STOP 후 연결 해제", command=self.disconnect)
        self.disconnect_button.grid(row=0, column=4, padx=4)
        ttk.Label(connection, textvariable=self.connection).grid(row=1, column=0, columnspan=5, sticky="w", pady=(8, 0))

        controls = ttk.LabelFrame(root, text="스캔 제어", padding=10)
        controls.grid(row=1, column=0, sticky="ew", padx=12, pady=6)
        for column, command in enumerate(("START", "MEMS_START", "STOP", "CLEAR", "REF_ON", "REF_OFF", "STATUS")):
            label = "MEMS_START (단독)" if command == "MEMS_START" else command
            button = ttk.Button(controls, text=label, command=lambda c=command: self.send_command(c))
            button.grid(row=0, column=column, padx=4)
            if command == "MEMS_START":
                self.mems_start_button = button
            if command == "STOP":
                self.stop_button = button
            else:
                self.control_buttons.append(button)
        ttk.Checkbutton(controls, text="상태 자동 조회 (0.5초)", variable=self.auto_status).grid(row=0, column=7, padx=12)
        ttk.Label(controls, text="START: Gecko + MEMS · MEMS_START: MEMS만 구동, Gecko 전원 OFF / B-trigger 출력 없음").grid(
            row=1, column=0, columnspan=8, sticky="w", pady=(8, 0))
        ttk.Label(controls, text="GECKO · 내장 24라인 패턴 / YAMP 사용 · 파형 파일 업로드는 사용하지 않습니다.").grid(
            row=2, column=0, columnspan=8, sticky="w", pady=(6, 0))

        delay = ttk.LabelFrame(root, text=f"Trigger delay · {DELAY_MIN}~{DELAY_MAX} µs", padding=10)
        delay.grid(row=2, column=0, sticky="ew", padx=12, pady=6)
        self.delay_entry = ttk.Entry(delay, textvariable=self.delay, width=10)
        self.delay_entry.grid(row=0, column=0, padx=4)
        self.delay_entry.bind("<Return>", lambda event: self.apply_delay())
        self.apply_button = ttk.Button(delay, text="절대값 적용", command=self.apply_delay)
        self.apply_button.grid(row=0, column=1, padx=4)
        self.control_buttons.append(self.apply_button)
        for column, delta in enumerate((-10, -1, 1, 10), start=2):
            button = ttk.Button(delay, text=f"{delta:+d} µs", command=lambda d=delta: self.send_command(f"DELAY {d:+d}"))
            button.grid(row=0, column=column, padx=4)
            self.control_buttons.append(button)
        ttk.Label(delay, text="Gecko 스캔에서는 다음 SOS 경계부터 적용됩니다. MEMS 단독 모드는 B-trigger를 출력하지 않습니다.").grid(
            row=1, column=0, columnspan=6, sticky="w", pady=(6, 0))

        y_range = ttk.LabelFrame(root, text="Y축 스캔 범위 ± (정규화값)", padding=10)
        y_range.grid(row=3, column=0, sticky="ew", padx=12, pady=6)
        self.y_amplitude_entry = ttk.Entry(y_range, textvariable=self.y_amplitude, width=10)
        self.y_amplitude_entry.grid(row=0, column=0, padx=4)
        self.y_amplitude_entry.bind("<Return>", lambda event: self.apply_y_amplitude())
        self.y_apply_button = ttk.Button(y_range, text="범위 적용", command=self.apply_y_amplitude)
        self.y_apply_button.grid(row=0, column=1, padx=4)
        self.range_buttons.append(self.y_apply_button)
        for column, delta in enumerate((-50, -10, 10, 50), start=2):
            button = ttk.Button(y_range, text=f"{delta / 1000:+.2f}", command=lambda d=delta: self.adjust_y_amplitude(d))
            button.grid(row=0, column=column, padx=4)
            self.range_buttons.append(button)
        ttk.Label(y_range, text="0 = 중앙 고정 · 0.5 = ±0.5 · 1.0 = ±1.0 · 24개 측정 위치 + 복귀 1슬롯 유지").grid(
            row=1, column=0, columnspan=6, sticky="w", pady=(6, 0))
        ttk.Label(y_range, textvariable=self.y_range_status).grid(row=2, column=0, columnspan=6, sticky="w", pady=(4, 0))

        status = ttk.LabelFrame(root, text="MCU가 응답한 상태", padding=10)
        status.grid(row=4, column=0, sticky="ew", padx=12, pady=6)
        labels = (
            ("STATE", "스캔 상태"), ("ERROR", "MCU 오류"), ("READY", "프로파일 준비"), ("AT_SPEED", "At Speed"),
            ("DELAY_US", "적용 delay (µs)"), ("REQUESTED_DELAY_US", "요청 delay (µs)"),
            ("SOS_PERIOD_US", "SOS 주기 (µs)"), ("REF_HZ", "설정 기준 PWM (Hz)"),
            ("Y_LINES", "Y 라인 / 프레임"), ("FRAME_SLOTS", "Y 슬롯 / 프레임"),
            ("SOS", "SOS 누적"), ("LINES", "라인 trigger 완료"), ("FRAMES", "프레임 trigger 완료"),
            ("POWER_CMD", "Gecko 전원 명령"), ("SHUTDOWN_PENDING", "전원 OFF 대기"),
            ("MEMS_EN", "MEMS Enable"), ("MEMS_PHASE", "MEMS 동작 단계"),
            ("LINE_RAMP_US", "라인 램프 (µs, 0=step)"), ("FLYBACK_RAMP_US", "프레임 복귀 램프 (µs)"),
            ("SOS_PER_SLOT", "Y 슬롯당 SOS 횟수"),
            ("MODE", "구동 모드"), ("INTERNAL_PERIOD_US", "MEMS 단독 슬롯 주기 (µs)"),
            ("MEMS_SLOTS", "MEMS 단독 슬롯 명령 누적"), ("MEMS_FRAMES", "MEMS 단독 프레임 명령 완료"),
        )
        for index, (key, label) in enumerate(labels):
            row, column = divmod(index, 4)
            cell = ttk.Frame(status, padding=(5, 4))
            cell.grid(row=row, column=column, sticky="nsew")
            status.columnconfigure(column, weight=1, uniform="status")
            ttk.Label(cell, text=label).pack(anchor="w")
            self.values[key] = tk.StringVar(value="—")
            ttk.Label(cell, textvariable=self.values[key], font=("Segoe UI", 12, "bold")).pack(anchor="w")
        ttk.Label(status, textvariable=self.observed).grid(row=(len(labels) + 3) // 4, column=0, columnspan=4, sticky="w", pady=(8, 0))

        logs = ttk.LabelFrame(root, text="송수신 기록", padding=8)
        logs.grid(row=5, column=0, sticky="nsew", padx=12, pady=6)
        logs.columnconfigure(0, weight=1)
        logs.rowconfigure(0, weight=1)
        self.log_box = tk.Text(logs, wrap="word", height=10, state="disabled", font=("Consolas", 10))
        self.log_box.grid(row=0, column=0, sticky="nsew")
        scrollbar = ttk.Scrollbar(logs, orient="vertical", command=self.log_box.yview)
        scrollbar.grid(row=0, column=1, sticky="ns")
        self.log_box.configure(yscrollcommand=scrollbar.set)
        footer = ttk.Frame(root, padding=(12, 4, 12, 10))
        footer.grid(row=6, column=0, sticky="ew")
        ttk.Label(footer, text="3.3 V UART · PA0 TX → RX / PA1 RX ← TX · 공통 GND · 115200 8-N-1").pack(side="left")
        ttk.Button(footer, text="로그 저장", command=self.save_log).pack(side="right", padx=4)
        ttk.Button(footer, text="로그 지우기", command=self.clear_log).pack(side="right", padx=4)

        self.refresh_ports()
        self.update_buttons()
        root.protocol("WM_DELETE_WINDOW", self.on_close)
        self.pump_timer = root.after(30, self.pump)
        self.poll_timer = root.after(500, self.poll_status)
        if demo:
            root.after(50, self.connect)

    def log(self, direction: str, text: str) -> None:
        self.log_box.configure(state="normal")
        self.log_box.insert("end", f"[{time.strftime('%H:%M:%S')}] {direction} {text}\n")
        if int(self.log_box.index("end-1c").split(".")[0]) > 600:
            self.log_box.delete("1.0", "100.0")
        self.log_box.see("end")
        self.log_box.configure(state="disabled")

    def refresh_ports(self) -> None:
        ports = [DEMO_PORT] + [f"{device} | {description}" for device, description in list_ports()]
        self.port_box.configure(values=ports)
        if not self.port.get():
            self.port.set(ports[1] if len(ports) > 1 else DEMO_PORT)

    def request(self, action: str, argument: str = "", priority: int = 1) -> None:
        number = next(self.numbers)
        self.pending[number] = (action, argument)
        self.worker.jobs.put(Job(priority, number, action, argument))
        self.update_buttons()

    def connect(self) -> None:
        if self.pending or self.connected or self.closing:
            return
        port = self.port.get().split(" | ", 1)[0].strip()
        if not port:
            return
        self.last_status = None
        self.y_range_status.set("범위 조절 지원 여부를 STATUS로 확인하는 중입니다.")
        for value in self.values.values():
            value.set("—")
        self.observed.set("STATUS 응답을 기다리는 중입니다.")
        self.connection.set("연결 중 · 정지 확인 후 MODE GECKO를 선택합니다.")
        self.request("connect", port)

    def send_command(self, command: str) -> None:
        from tkinter import messagebox
        if not self.connected or self.closing or (self.pending and command != "STOP"):
            return
        if command == "STOP" and any(a == "close" or c == "STOP" for a, c in self.pending.values()):
            return
        try:
            command = normalize_command(command)
        except ValueError as exc:
            messagebox.showerror("명령 입력", str(exc), parent=self.root)
            return
        self.request("command", command, 0 if command == "STOP" else 1)

    def apply_delay(self) -> None:
        text = self.delay.get().strip()
        from tkinter import messagebox
        if not text.isascii() or not text.isdigit():
            messagebox.showerror("Delay 입력", "절대 지연값은 정수 µs로 입력하세요.", parent=self.root)
            return
        self.send_command(f"DELAY {text}")

    def apply_y_amplitude(self) -> None:
        from tkinter import messagebox
        if not self.last_status or not all(k in self.last_status for k in Y_AMP_FIELDS):
            return
        try:
            amplitude = parse_y_amplitude(self.y_amplitude.get())
            if amplitude > self.last_status["Y_AMP_MAX_PM"]:
                raise ValueError(f"MCU 허용 범위는 0.000~{format_y_amplitude(self.last_status['Y_AMP_MAX_PM'])}입니다.")
        except ValueError as exc:
            messagebox.showerror("Y축 범위 입력", str(exc), parent=self.root)
            return
        self.send_command(f"YAMP {format_y_amplitude(amplitude)}")

    def adjust_y_amplitude(self, delta_pm: int) -> None:
        from tkinter import messagebox
        try:
            amplitude = parse_y_amplitude(self.y_amplitude.get()) + delta_pm
            if not self.last_status or not 0 <= amplitude <= self.last_status.get("Y_AMP_MAX_PM", -1):
                raise ValueError("MCU 허용 범위를 벗어납니다.")
        except ValueError as exc:
            messagebox.showerror("Y축 범위 입력", str(exc), parent=self.root)
            return
        self.y_amplitude.set(format_y_amplitude(amplitude))
        self.apply_y_amplitude()

    def show_y_amplitude(self) -> None:
        if not self.last_status or not all(k in self.last_status for k in Y_AMP_FIELDS):
            self.y_range_status.set("현재 펌웨어는 Y 범위 조절을 지원하지 않습니다. 새 H750 펌웨어를 올려주세요.")
            return
        fields = self.last_status
        applied, requested, maximum = (fields[k] for k in Y_AMP_FIELDS)
        progress = "적용 완료" if applied == requested else "다음 프레임 복귀에서 적용 대기 · STOP 시 중앙 복귀 후 적용"
        self.y_range_status.set(f"적용 ±{format_y_amplitude(applied)} · 요청 ±{format_y_amplitude(requested)} · "
                                f"허용 0.000~{format_y_amplitude(maximum)} · {progress}")

    def disconnect(self) -> None:
        if not self.connected or any(a == "close" for a, _ in self.pending.values()):
            return
        self.connection.set("STOP 응답 확인 후 연결을 해제합니다.")
        self.request("close", priority=0)

    def update_buttons(self) -> None:
        available = self.connected and not self.pending and not self.closing
        for button in self.control_buttons:
            button.configure(state="normal" if available else "disabled")
        stopping = any(a == "close" or c == "STOP" for a, c in self.pending.values())
        self.stop_button.configure(state="normal" if self.connected and not stopping and not self.closing else "disabled")
        self.disconnect_button.configure(state="normal" if self.connected and not stopping and not self.closing else "disabled")
        connect_available = not self.connected and not self.pending and not self.closing
        for widget in (self.connect_button, self.refresh_button, self.port_box):
            widget.configure(state="normal" if connect_available else "disabled")
        # A status poll must not interrupt typing; only sending waits for ACK.
        self.delay_entry.configure(state="normal" if self.connected and not self.closing else "disabled")
        range_supported = self.last_status is not None and all(k in self.last_status for k in Y_AMP_FIELDS)
        for button in self.range_buttons:
            button.configure(state="normal" if available and range_supported else "disabled")
        self.y_amplitude_entry.configure(state="normal" if self.connected and range_supported and not self.closing else "disabled")

    def show_status(self, fields: dict) -> None:
        first = self.last_status is None
        self.last_status = fields
        for key, value in self.values.items():
            value.set(str(fields.get(key, 1 if key == "SOS_PER_SLOT" else "—")))
        if first or self.root.focus_get() is not self.delay_entry:
            self.delay.set(str(fields["REQUESTED_DELAY_US"]))
        if "REQUESTED_Y_AMP_PM" in fields and (first or self.root.focus_get() is not self.y_amplitude_entry):
            self.y_amplitude.set(format_y_amplitude(fields["REQUESTED_Y_AMP_PM"]))
        self.show_y_amplitude()
        divider = fields.get("SOS_PER_SLOT", 1)
        timing = ""
        mems_only = fields.get("MODE", "GECKO") == "MEMS_ONLY"
        period = fields.get("INTERNAL_PERIOD_US", 0) if mems_only else fields["SOS_PERIOD_US"] * divider
        if period:
            slot_ms = period / 1000
            timing = f" · {slot_ms:g} ms/슬롯 · {slot_ms * fields['FRAME_SLOTS'] / 1000:g} s/프레임"
        if mems_only:
            mode = "MEMS 단독 · Gecko OFF / B-trigger 없음"
            counters = "MEMS 카운터는 이동 명령 기준 · SOS/LINES/FRAMES는 0"
        else:
            mode = "Gecko + MEMS · 느린 움직임 시험" if divider > 1 else "Gecko + MEMS 스캔"
            counters = "LINES/FRAMES는 MCU trigger 기준"
        self.observed.set(f"마지막 STATUS: {time.strftime('%H:%M:%S')} · {mode}{timing} · {counters}")

    def pump(self) -> None:
        from tkinter import messagebox
        try:
            while True:
                kind, data = self.events.get_nowait()
                if kind in {"tx", "rx", "info"}:
                    self.log(kind.upper(), data)
                    if kind == "rx" and data.startswith("STATUS "):
                        try:
                            self.show_status(parse_status(data))
                        except ProtocolError:
                            pass  # Worker handles the protocol error and closes the link.
                elif kind == "connected":
                    self.connected = True
                    self.connection.set("DEMO · 가상 MCU에 연결됨" if data == DEMO_PORT else f"연결됨: {data} · UART")
                    self.root.title("DEMO · FMCW H750 테스트" if data == DEMO_PORT else "FMCW H750 · UART · Gecko / MEMS 테스트")
                elif kind == "reply":
                    if not data.ok:
                        self.connection.set(f"MCU 명령 거부: {data.line} · 연결 유지")
                    elif data.command.startswith("DELAY "):
                        requested = data.line.partition("REQUESTED_US=")[2]
                        self.values["REQUESTED_DELAY_US"].set(requested)
                        if self.root.focus_get() is not self.delay_entry:
                            self.delay.set(requested)
                    elif data.command.startswith("YAMP ") and self.last_status is not None:
                        self.last_status["Y_AMP_PM"] = data.fields["APPLIED_PM"]
                        self.last_status["REQUESTED_Y_AMP_PM"] = data.fields["REQUESTED_PM"]
                        if self.root.focus_get() is not self.y_amplitude_entry:
                            self.y_amplitude.set(format_y_amplitude(data.fields["REQUESTED_PM"]))
                        self.show_y_amplitude()
                elif kind == "closed":
                    self.connected = False
                    self.observed.set("연결 해제 · 위 값은 마지막 STATUS 응답입니다.")
                    confirmed, reason = data
                    self.connection.set("연결 해제 · STOP 응답 확인됨" if confirmed else "연결 해제 · MCU 정지 미확인")
                    if reason:
                        self.log("ERROR", reason)
                        messagebox.showwarning("STOP 확인 실패", "MCU의 정지 응답을 확인하지 못했습니다. 장비의 정지 상태를 확인하세요.\n" + reason, parent=self.root)
                elif kind == "error":
                    self.connected = False
                    self.observed.set("통신 오류 · 위 값은 마지막 STATUS 응답입니다.")
                    reason, unconfirmed = data
                    self.connection.set("통신 오류 · MCU 정지 미확인" if unconfirmed else "연결 실패")
                    self.log("ERROR", reason)
                    messagebox.showerror("UART 통신 오류", reason + ("\nSTOP 응답이 없어 MCU 정지 상태를 확인하지 못했습니다." if unconfirmed else ""), parent=self.root)
                elif kind == "done":
                    self.pending.pop(data, None)
                self.update_buttons()
        except queue.Empty:
            pass
        if self.closing and not self.pending:
            self.worker.jobs.put(Job(-1, next(self.numbers), "shutdown"))
            self.root.after_cancel(self.poll_timer)
            self.root.destroy()
            return
        self.pump_timer = self.root.after(30, self.pump)

    def poll_status(self) -> None:
        if self.connected and not self.pending and not self.closing and self.auto_status.get():
            self.request("command", "STATUS", priority=2)
        if not self.closing:
            self.poll_timer = self.root.after(500, self.poll_status)

    def on_close(self) -> None:
        if self.closing:
            return
        self.closing = True
        if self.connected and not any(a == "close" for a, _ in self.pending.values()):
            self.request("close", priority=0)
        elif any(a == "connect" for a, _ in self.pending.values()):
            # A connect in flight is followed by STOP/close before destruction.
            self.request("close", priority=1)
        self.update_buttons()

    def save_log(self) -> None:
        from tkinter import filedialog
        path = filedialog.asksaveasfilename(parent=self.root, defaultextension=".log", filetypes=[("Log", "*.log"), ("Text", "*.txt")])
        if path:
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(self.log_box.get("1.0", "end-1c"))

    def clear_log(self) -> None:
        self.log_box.configure(state="normal")
        self.log_box.delete("1.0", "end")
        self.log_box.configure(state="disabled")


def run_cli(port: str) -> int:
    stream = DemoSerial() if port == DEMO_PORT else open_serial(port)
    client = UartClient(stream, lambda line: print("RX>", line))
    validated = False
    try:
        print("DEMO · virtual MCU" if port == DEMO_PORT else f"Connected: {port}, UART (115200 8-N-1)")
        if not client.transact("STATUS").ok:
            raise ProtocolError("STATUS was rejected; check firmware.")
        for setup in ("STOP", "MODE GECKO"):
            response = client.transact(setup)
            if not response.ok:
                raise ProtocolError(response.line)
        validated = True
        print("Commands: STATUS START MEMS_START STOP CLEAR REF_ON REF_OFF DELAY 500 / +10 / -1, YAMP 0.500 (0..1.000)")
        print("quit or Ctrl+C: send STOP, then close.")
        while True:
            text = input("H750> ").strip()
            if text.lower() in {"quit", "exit", "q"}:
                break
            if not text:
                continue
            try:
                command = normalize_command(text)
            except ValueError as exc:
                print("Input error:", exc)
                continue
            print("TX>", command)
            client.transact(command)
    except (KeyboardInterrupt, EOFError):
        print()
    finally:
        if validated:
            try:
                reply = client.transact("STOP")
                if not reply.ok:
                    print("STOP not confirmed:", reply.line)
            except Exception as exc:
                client.best_effort_stop()
                print("STOP not confirmed:", exc)
        client.close()
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="", help="USB-UART adapter port: COM7, /dev/ttyUSB0, etc.; GUI only prefills this port")
    parser.add_argument("--demo", action="store_true", help="Use a virtual MCU; never opens a physical serial port")
    parser.add_argument("--cli", action="store_true", help="Interactive terminal instead of buttons")
    parser.add_argument("--list-ports", action="store_true", help="List available serial ports and exit")
    args = parser.parse_args()
    if args.list_ports:
        ports = list_ports()
        for device, description in ports:
            print(f"{device}: {description}")
        if not ports:
            print("No serial ports found (install pyserial for physical-port enumeration).")
        return 0
    if args.cli:
        if not args.demo and not args.port:
            parser.error("--cli requires --port COMn or --demo")
        try:
            return run_cli(DEMO_PORT if args.demo else args.port)
        except Exception as exc:
            print("UART serial error:", exc)
            return 1
    import tkinter as tk
    root = tk.Tk()
    Tester(root, args.port, args.demo)
    root.mainloop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
