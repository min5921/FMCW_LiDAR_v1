"""Execute actual MEMS SPI/EN/clock/ramp code on Cortex-M4, without hardware.

Optional dependency: unicorn==2.1.4. Register and DAC-command model only.
"""
from pathlib import Path
import argparse
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn import UC_HOOK_INTR, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_PC


def run(toolchain_bin, line_ramp, flyback_ramp, axis_ab, slow_test, mems_only=False, preload=False, range_test=False):
    root = Path(__file__).resolve().parents[1]
    tc = Path(toolchain_bin)
    out = root/f'build/mems-sequence-test/slow{slow_test}-line{line_ramp}-flyback{flyback_ramp}-ab{axis_ab}-only{int(mems_only)}-preload{int(preload)}-range{int(range_test)}'
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard',
             '-O2', '-flto', '-ffunction-sections', '-fdata-sections', '-DUSE_HAL_DRIVER', '-DSTM32F411xE']
    flags += [f'-DBOARD_MEMS_LINE_RAMP_ENABLED={line_ramp}',
              f'-DBOARD_MEMS_FLYBACK_RAMP_ENABLED={flyback_ramp}', f'-DBOARD_MEMS_Y_USE_AB={axis_ab}',
              f'-DBOARD_MEMS_SLOW_TEST={slow_test}']
    for folder in ['Core/Inc', 'Drivers/STM32F4xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include',
                   'Drivers/CMSIS/Device/ST/STM32F4xx/Include']:
        flags.append('-I'+str(root/folder))
    entry = 'range_sequence_test' if range_test else ('preload_sequence_test' if preload else ('mems_only_sequence_test' if mems_only else ('slow_mems_sequence_test' if slow_test else 'mems_sequence_test')))
    sources = [f'tests/{entry}.c', 'Core/Src/scan_controller.c', 'Core/Src/board_profile.c',
               'Core/Src/spi.c', 'Core/Src/dma.c', 'Core/Src/tim.c',
               'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim.c',
               'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_tim_ex.c',
               'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c',
               'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_dma.c',
               'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_spi.c',
               'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c']
    objects = []
    for i, source in enumerate(sources):
        obj = out/f'{i}.o'
        subprocess.run([str(tc/'arm-none-eabi-gcc.exe'), *flags, '-std=c11', '-Wall', '-Wextra',
                        '-Werror', '-c', str(root/source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out/'test.ld'
    linker.write_text('ENTRY(' + entry + ''')
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
         RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 96K }
SECTIONS { .text : { *(.text*) *(.rodata*) } > FLASH
           .data : { *(.data*) } > RAM AT > FLASH
           .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM }
''', encoding='utf-8')
    elf, binary = out/'test.elf', out/'test.bin'
    subprocess.run([str(tc/'arm-none-eabi-gcc.exe'), *flags, *objects, '-T', str(linker),
                    '-nostartfiles', '--specs=nano.specs', '--specs=nosys.specs',
                    '-Wl,--gc-sections', '-Wl,--fatal-warnings', '-o', str(elf)], check=True)
    subprocess.run([str(tc/'arm-none-eabi-objcopy.exe'), '-O', 'binary', str(elf), str(binary)], check=True)
    nm = subprocess.check_output([str(tc/'arm-none-eabi-nm.exe'), str(elf)], text=True)
    symbols = {parts[2]: int(parts[0], 16) for line in nm.splitlines() if len(parts := line.split()) == 3}
    emu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    for address, size in [(0x08000000, 512*1024), (0x20000000, 96*1024),
                          (0x40000000, 0x30000), (0xE000E000, 0x1000)]:
        emu.mem_map(address, size)
    emu.mem_write(0x08000000, binary.read_bytes())
    emu.reg_write(UC_ARM_REG_SP, 0x20018000)
    pending, stops, errors = [], [], []
    staged, dac, packet = [None]*4, [None]*4, []
    enabled, enable_events, dac_updates = False, [], []
    wire_words = []
    wire_phases = {}
    range_commits, range_returns, range_preloads = [], [], []
    dma_starts, drain_reads, busy_reads, force_busy = 0, 0, 0, False
    frame_commits = [0]*25
    sized_nm = subprocess.check_output([str(tc/'arm-none-eabi-nm.exe'), '-S', str(elf)], text=True)
    event_ranges = []
    for line in sized_nm.splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[3] in ('raise_line_flag', 'raise_sos_flags', 'raise_supervisor_flag'):
            begin, length = int(parts[0], 16), int(parts[1], 16)
            event_ranges.append((begin, begin+length))

    def value(address):
        return struct.unpack('<I', emu.mem_read(address, 4))[0]

    def expected_range_row(amplitude, row):
        # Independent legacy voltage oracle: +/-amplitude command, 90 V bias,
        # +/-60 V per channel, 200 V full scale, 24 endpoints included.
        command = amplitude * (23 - 2 * row)
        denominator = 200000 * 23
        positive = ((90000 * 23 + 60 * command) * 65535 + denominator // 2) // denominator
        negative = ((90000 * 23 - 60 * command) * 65535 + denominator // 2) // denominator
        return (positive, negative, 29491, 29491) if axis_ab else (29491, 29491, positive, negative)

    def expected_range_return(start, end, step):
        t = step * 65536 // 10
        weight = (t * t * (3 * 65536 - 2 * t)) >> 32
        # C division truncates toward zero for descending channels.
        return tuple(a + ((b-a) * weight // 65536 if b >= a else -((a-b) * weight // 65536))
                     for a, b in zip(start, end))

    def write(cpu, access, address, size, data, _):
        nonlocal enabled, dma_starts, drain_reads, busy_reads, force_busy
        if address in (0x40020028, 0x40020428, 0x40020828):  # GPIO BRR reset
            address -= 0x10
            data = (data & 0xffff) << 16
        if address == 0x40026408:  # F4 DMA2 LIFCR W1C, stream 3 flags.
            pending.append((0x40026400, value(0x40026400) & ~data))
        elif address == 0x40013004 and data & 2 and not value(address) & 2:
            dma_starts += 1
            count = value(0x4002645c)
            peripheral, memory = value(0x40026460), value(0x40026464)
            control = value(0x40026458)
            if count != 3 or peripheral != 0x4001300c or not control & 1:
                errors.append('DMA did not start one three-byte SPI buffer')
            if value(0x40020414) & 1:
                errors.append('DMA started outside PB0 SYNC Low')
            if control & ~1 != 0x06030440:
                errors.append('DMA stream/channel3 config not byte/byte MINC very-high polled')
            fault = value(symbols['mems_dma_fault'])
            force_busy = bool(value(0x40013008) & 0x80)
            partial_preload_fault = preload and fault == 4 and value(symbols['preload_wire_phase']) == 9 and len(wire_phases.get(9, [])) == 2
            if fault == 1 or partial_preload_fault:
                cpu.mem_write(0x40026400, struct.pack('<I', 1 << 25))
                drain_reads = busy_reads = 0
            elif fault == 2:
                cpu.mem_write(0x40026400, struct.pack('<I', 0))
                drain_reads = busy_reads = 0
            else:
                packet.extend(cpu.mem_read(memory, count))
                # A 24-clock word occupies 4 us on the configured 6 MHz wire.
                # Include that time in preload/deadline checks rather than
                # treating DMA completion as an instantaneous transaction.
                cpu.mem_write(0x40000c24, struct.pack('<I', (value(0x40000c24) + 4) & 0xffffffff))
                cpu.mem_write(0x4002645c, struct.pack('<I', 0))
                cpu.mem_write(0x40026400, struct.pack('<I', 1 << 27))
                drain_reads, busy_reads = 3, 2
                cpu.mem_write(0x40013008, struct.pack('<I', 0x80))
        elif address in (0x40000010, 0x40000810, 0x40014010):  # Timer SR W0C
            if any(begin <= cpu.reg_read(UC_ARM_REG_PC) < end for begin, end in event_ranges):
                return
            pending.append((address, value(address) & data))
        elif address == 0x4001300c:  # Actual SPI byte writes, assembled under SYNC.
            packet.append(data & 0xff)
        elif address in (0x40020018, 0x40020418, 0x40020818):
            old = value(address-4)
            new = (old | (data & 0xffff)) & ~(data >> 16)
            cpu.mem_write(address-4, struct.pack('<I', new))
            if address == 0x40020418 and data & 1 and packet:
                if (drain_reads or busy_reads or value(0x40013008) & 0x80) and not value(symbols['mems_emergency_expected']) and not value(symbols['mems_dma_fault']):
                    errors.append('SYNC rose before DMA-fed SPI TXE/BSY completed on the wire')
                if len(packet) != 3:
                    errors.append('SPI word was not 24 bits under one SYNC')
                else:
                    word = (packet[0] << 16) | (packet[1] << 8) | packet[2]
                    wire_words.append(word)
                    phase = value(symbols['preload_wire_phase']) if preload else 0
                    if phase:
                        wire_phases.setdefault(phase, []).append(word)
                    channel, command = (word >> 16) & 7, (word >> 19) & 7
                    previous = tuple(dac)
                    commit = False
                    if command in (0, 2) and channel < 4:
                        staged[channel] = word & 0xffff
                        if command == 2:
                            dac[:] = staged
                            commit = True
                    elif command == 1 and channel == 7:
                        dac[:] = staged
                        commit = True
                    elif command == 1 and channel < 4:
                        dac[channel] = staged[channel]
                        commit = True
                    if phase in (1, 3, 5, 7, 9) and tuple(dac) != previous:
                        errors.append('Input-register preload changed an actual DAC output')
                    if phase in (2, 4, 6, 8) and word != 0x0f0000:
                        errors.append('Measured SOS transmitted data instead of one UPDATE ALL word')
                    range_kind = value(symbols['range_wire_kind']) if range_test else 0
                    if range_kind:
                        amplitude = value(symbols['range_wire_amplitude'])
                        row = value(symbols['range_wire_row'])
                        range_expected = expected_range_row(amplitude, row)
                        if range_kind == 1 and word != 0x0f0000:
                            errors.append('Range-test measured SOS sent something other than UPDATE ALL')
                        if range_kind == 3:
                            if command != 0 or channel > 3 or word & 0xffff != range_expected[channel]:
                                errors.append('Next-row preload did not use the active frame range')
                            if tuple(dac) != previous:
                                errors.append('Runtime range preload changed DAC outputs before SOS')
                            range_preloads.append((amplitude, row, channel))
                    if commit:
                        dac_updates.append(tuple(dac))
                        if range_test:
                            moving = dac[:2] if axis_ab else dac[2:]
                            if any(not 9830 <= code <= 49151 for code in moving):
                                errors.append('Runtime range left full-scale 30..150 V safe envelope')
                        if range_kind == 1:
                            if tuple(dac) != range_expected:
                                errors.append(f'Committed range {amplitude}, row {row} differs from legacy voltage oracle')
                            range_commits.append((amplitude, row))
                        elif range_kind == 2:
                            start_amplitude = value(symbols['range_wire_start_amplitude'])
                            start_row = value(symbols['range_wire_start_row'])
                            step = value(symbols['range_wire_step'])
                            range_start = expected_range_row(start_amplitude, start_row)
                            expected = expected_range_return(range_start, range_expected, step)
                            if tuple(dac) != expected:
                                errors.append(f'Range-change flyback step {step} did not move from the old last row to the new first row')
                            range_returns.append((start_amplitude, amplitude, step))
                        held = dac[2:] if axis_ab else dac[:2]
                        if held != [29491,29491]:
                            errors.append('Inactive physical axis left bias')
                        if value(symbols['mems_sequence_stage']) == 1:
                            slot = value(symbols['mems_frame_slot'])
                            frame_commits[slot] += 1
                            final = (10 if (flyback_ramp if slot == 24 else line_ramp) else 1)
                            if frame_commits[slot] == final:
                                expected_row = struct.unpack('<4H', cpu.mem_read(symbols['board_y_rows'] + (slot if slot < 24 else 0) * 8, 8))
                                if tuple(dac) != expected_row:
                                    errors.append(f'Actual DAC frame slot {slot} did not reach its expected four-channel tuple')
                        if phase in (2, 4, 6, 8):
                            row = 0 if phase in (2, 6) else 1
                            expected_row = struct.unpack('<4H', cpu.mem_read(symbols['board_y_rows'] + row * 8, 8))
                            if tuple(dac) != expected_row:
                                errors.append('UPDATE ALL did not apply the exact previously staged row')
                packet.clear()
            if address == 0x40020418:
                on = bool(new & (1 << 13))
                if on and not enabled:
                    if dac != [29491]*4 or not value(0x40000400) & 1:
                        errors.append('EN rose without all-channel bias and running FCLK')
                    if value(0x40000020) & 1:
                        errors.append('SOS capture was armed while enabling at bias')
                    enable_events.append('ON_AT_BIAS')
                elif enabled and not on:
                    emergency = value(symbols['mems_emergency_expected'])
                    if not emergency and dac != [29491]*4:
                        errors.append('Normal EN fell before all channels returned to bias')
                    enable_events.append('OFF_EMERGENCY' if emergency else 'OFF_AT_BIAS')
                enabled = on
            if mems_only and address == 0x40020018 and (not new & 8 or new & (2 | 256)):
                errors.append('MEMS-only enabled relay, B-trigger, or reference GPIO')
            if mems_only and address == 0x40020418 and not new & (1 << 12):
                errors.append('MEMS-only asserted polygon ENABLE')
        if mems_only and address == 0x40010000 and data & 1:  # TIM1 CR1
            errors.append('MEMS-only started polygon reference timer')
        if mems_only and address == 0x40000020 and data & 1:  # TIM2 CCER
            errors.append('MEMS-only armed physical SOS capture')
        if mems_only and value(symbols['mems_only_outputs_guard']) and address == 0x40020000 and data & (3 << 2) == 2 << 2:
            errors.append('MEMS-only selected timer AF on B-trigger')

    def read(cpu, access, address, size, data, _):
        nonlocal drain_reads, busy_reads
        if address == 0x40000c24:  # TIM5 CNT clock advances in polling loops.
            cpu.mem_write(address, struct.pack('<I', (value(address)+1) & 0xffffffff))
        elif address == 0x40013008:
            if drain_reads:
                if value(symbols['mems_dma_fault']) != 3:
                    drain_reads -= 1
                status = 0x80 | (0 if drain_reads else 2)
            elif busy_reads:
                busy_reads -= 1
                status = 2 | (0x80 if busy_reads or force_busy else 0)
            else:
                status = value(address)
            cpu.mem_write(address, struct.pack('<I', status))

    def instruction(cpu, address, size, _):
        while pending:
            target, data = pending.pop(0)
            cpu.mem_write(target, struct.pack('<I', data))

    def interrupt(cpu, number, _):
        stops.append(number)
        cpu.emu_stop()

    emu.hook_add(UC_HOOK_MEM_WRITE, write)
    emu.hook_add(UC_HOOK_MEM_READ, read)
    emu.hook_add(UC_HOOK_CODE, instruction)
    emu.hook_add(UC_HOOK_INTR, interrupt)
    emu.emu_start(symbols[entry] | 1, 0, count=12000000 if range_test else 6000000)
    result = value(symbols['mems_sequence_result'])
    if not stops or result or errors:
        raise SystemExit(f'FAIL: MEMS sequence result={result}, stops={stops}, errors={errors[:5]}')
    if 'OFF_AT_BIAS' not in enable_events or 'OFF_EMERGENCY' not in enable_events or len(dac_updates) < 400:
        raise SystemExit('Missing actual F4 SPI/EN/motion coverage')
    expected = [10 if line_ramp else 1]*24 + [10 if flyback_ramp else 1]
    if not range_test and frame_commits != expected:
        raise SystemExit(f'Wrong actual DAC writes per frame slot: {frame_commits}; expected {expected}')
    if mems_only:
        controls = [word for word in wire_words if (word >> 19) & 7 not in (0, 2)]
        if controls != [0x280001, 0x380001, 0x20000f, 0x300000] * 2:
            raise SystemExit(f'Unexpected diagnostic DAC initialization/control words: {controls}')
    if preload:
        for phase in (1, 3, 5, 7):
            words = wire_phases.get(phase, [])
            if [word >> 16 for word in words] != [0, 1, 2, 3]:
                raise SystemExit(f'Preload phase {phase} did not write exactly A/B/C/D input registers: {words}')
        for phase in (2, 4, 6, 8):
            if wire_phases.get(phase) != [0x0f0000]:
                raise SystemExit(f'SOS phase {phase} was not exactly one UPDATE ALL: {wire_phases.get(phase)}')
        if [word >> 16 for word in wire_phases.get(9, [])] != [0, 1]:
            raise SystemExit('Partial preload fault did not occur after exactly two input-register writes')
        if wire_phases.get(11) or wire_phases.get(12):
            raise SystemExit('Missing/mismatched staged row transmitted an unexpected SPI command')
    if range_test:
        expected_commits = [(amplitude, row) for amplitude in (500, 300, 0, 1000) for row in range(24)]
        expected_commits += [(1000, 0), (1000, 1), (300, 0)]
        if range_commits != expected_commits:
            raise SystemExit(f'Runtime-range measured-row coverage differs: {range_commits}')
        expected_returns = [(start, end, step) for start, end in ((500, 300), (300, 0), (0, 1000), (1000, 1000)) for step in range(1, 11)]
        if range_returns != expected_returns:
            raise SystemExit(f'Runtime range-change flyback coverage differs: {range_returns}')
        if not range_preloads or len(range_preloads) % 4 or any(
                [item[2] for item in range_preloads[i:i+4]] != [0, 1, 2, 3]
                for i in range(0, len(range_preloads), 4)):
            raise SystemExit('Runtime-range preloads were not complete A/B/C/D input-register words')
    print(f'PASS: generated SPI/DMA/ST HAL registers Mode 0, 8 bit, prescaler 16; '
          f'{dma_starts} single-buffer F4 DMA words, TXE/BSY drain before PB0 SYNC High; actual SPI '
          f'{len(dac_updates)} all-channel commits, continuous FCLK from board_init through '
          'IDLE/START/STOP/FAULT/fatal disable without rephasing, bias before EN, 200-step start/park, '
          f'line={"ramp" if line_ramp else "step"}, flyback={"ramp" if flyback_ramp else "step"}, '
          f'axis={"AB" if axis_ab else "CD"}, slow100={slow_test}, frame commits={sum(frame_commits)}, '
          + ('MEMS-only: no polygon/SOS/B-trigger activation, real DAC init, 24+1 internal slots; ' if mems_only else '24 measured triggers + 1 blank; ') +
          ('A/B/C/D preloads preserve outputs; one UPDATE ALL per measured SOS, first row/frame-wrap/STOP/failure checks; ' if preload else '') +
          ('runtime YAMP 500->300->0->1000; staged/current-frame preservation, four 0.5 ms old-to-new flybacks, mid-return deferral, pending-range STOP/restart, independent voltage oracle; ' if range_test else '') +
          'STOP from latest command and immediate DAC-failure disable. No hardware accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--toolchain-bin', required=True)
    parser.add_argument('--line-ramp', type=int, choices=(0,1), default=0)
    parser.add_argument('--flyback-ramp', type=int, choices=(0,1), default=1)
    parser.add_argument('--axis-ab', type=int, choices=(0,1), default=1)
    parser.add_argument('--slow-test', type=int, choices=(0,1), default=0)
    parser.add_argument('--mems-only', action='store_true')
    parser.add_argument('--preload', action='store_true')
    parser.add_argument('--range', dest='range_test', action='store_true')
    args = parser.parse_args()
    run(args.toolchain_bin, args.line_ramp, args.flyback_ramp, args.axis_ab, args.slow_test, args.mems_only, args.preload, args.range_test)
