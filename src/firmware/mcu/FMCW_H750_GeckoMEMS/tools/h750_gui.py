"""Choose the H750 operating mode before opening its serial control window."""
import argparse
from pathlib import Path
from types import SimpleNamespace


WAVEFORM = '업로드 파형 · WAVEFORM'
GECKO = '폴리곤 + MEMS 내장 패턴 · GECKO'
DESCRIPTIONS = {
    WAVEFORM: ('파형 파일 업로드가 필요합니다.\n'
               '연결 → Upload → 적재 수 검증 → START 순서입니다.\n'
               'X/Y/M 파형을 100 kS/s로 재생하며, 이 모드에서는 폴리곤을 구동하지 않습니다.'),
    GECKO: ('파형 파일 업로드를 사용하지 않습니다. 내장 24라인 패턴을 사용합니다.\n'
            'START: 폴리곤 + SOS 동기 MEMS + PA9 B-trigger\n'
            'MEMS_START: 폴리곤을 끄고 MEMS만 시험합니다.'),
}


class ModeLauncher:
    def __init__(self, root, port='', demo=False):
        import tkinter as tk
        from tkinter import ttk
        self.root, self.demo = root, demo
        self.child = self.controller = None
        self.closing = False
        self.mode = tk.StringVar(value=WAVEFORM)
        self.port = tk.StringVar(value='DEMO' if demo else port)
        self.description = tk.StringVar(value=DESCRIPTIONS[WAVEFORM])
        self.activity = tk.StringVar(value='제어창에서 COM 연결을 누르면 선택한 MODE를 MCU에 적용합니다.')
        root.title('H750 · 운전 모드 선택')
        root.geometry('730x360')
        root.minsize(680, 340)
        root.protocol('WM_DELETE_WINDOW', self.on_close)
        panel = ttk.Frame(root, padding=18)
        panel.pack(fill='both', expand=True)
        ttk.Label(panel, text='H750 운전 모드 · 트리거 PA9 공용', font=('맑은 고딕', 15, 'bold')).pack(anchor='w')
        self.selector = ttk.Combobox(panel, textvariable=self.mode, values=(WAVEFORM, GECKO),
                                     state='readonly', width=51)
        self.selector.pack(fill='x', pady=(14, 8))
        self.selector.bind('<<ComboboxSelected>>', self.update_description)
        ttk.Label(panel, textvariable=self.description, wraplength=670).pack(anchor='w', pady=6)
        connection = ttk.Frame(panel)
        connection.pack(fill='x', pady=12)
        ttk.Label(connection, text='COM 포트 (제어창에서도 선택 가능)').pack(side='left')
        self.port_entry = ttk.Entry(connection, textvariable=self.port, width=16)
        self.port_entry.pack(side='left', padx=10)
        self.open_button = ttk.Button(panel, text='선택 모드 제어창 열기', command=self.open_mode)
        self.open_button.pack(anchor='w', pady=5)
        ttk.Label(panel, textvariable=self.activity, wraplength=670).pack(anchor='w', pady=8)
        root.after(80, self.watch_child)

    def update_description(self, _event=None):
        self.description.set(DESCRIPTIONS[self.mode.get()])

    def open_mode(self):
        import tkinter as tk
        if self.closing:
            return
        if self.child is not None and self.child.winfo_exists():
            self.child.lift()
            return  # One serial controller at a time.
        child = tk.Toplevel(self.root)
        mode = self.mode.get()
        if mode == WAVEFORM:
            from h750_control import App
            args = SimpleNamespace(port=self.port.get().strip(), demo=self.demo,
                                   waveform=Path(__file__).with_name('mems_xym_100ksps.txt'))
            controller = App(child, args)
        elif mode == GECKO:
            from h750_gecko_test import Tester
            controller = Tester(child, port=self.port.get().strip(), demo=self.demo)
        else:
            child.destroy()
            raise ValueError('Unknown operating mode')
        self.child, self.controller = child, controller
        self.selector.configure(state='disabled')
        self.port_entry.configure(state='disabled')
        self.open_button.configure(state='disabled')
        self.activity.set('열린 제어창: ' + mode + ' · 모드를 바꾸려면 제어창을 닫아 STOP/연결 해제를 완료하세요.')

    def watch_child(self):
        if self.child is not None and not self.child.winfo_exists():
            self.child = self.controller = None
            # Tk objects must be finalized on their UI thread when switching
            # controllers, before the next serial worker starts allocating.
            import gc
            gc.collect()
            self.selector.configure(state='readonly')
            self.port_entry.configure(state='normal')
            self.open_button.configure(state='normal')
            self.activity.set('제어창이 종료되었습니다. 다음 운전 모드를 선택할 수 있습니다.')
        if self.closing and self.child is None:
            self.root.destroy()
            return
        self.root.after(80, self.watch_child)

    def on_close(self):
        if self.closing:
            return
        self.closing = True
        self.selector.configure(state='disabled')
        self.open_button.configure(state='disabled')
        if self.controller is not None:
            self.controller.on_close()  # Existing controllers STOP before closing.


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', default='')
    parser.add_argument('--demo', action='store_true')
    args = parser.parse_args()
    import tkinter as tk
    root = tk.Tk()
    ModeLauncher(root, port=args.port, demo=args.demo)
    root.mainloop()


if __name__ == '__main__':
    main()
