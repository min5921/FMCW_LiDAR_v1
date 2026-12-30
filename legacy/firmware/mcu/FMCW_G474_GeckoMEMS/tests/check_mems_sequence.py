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


def run(toolchain_bin, line_ramp, flyback_ramp, axis_ab, slow_test, mems_only=False):
    root = Path(__file__).resolve().parents[1]
    tc = Path(toolchain_bin)
    out = root/f'build/mems-sequence-test/slow{slow_test}-line{line_ramp}-flyback{flyback_ramp}-ab{axis_ab}-only{int(mems_only)}'
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard',
             '-O2', '-flto', '-ffunction-sections', '-fdata-sections', '-DUSE_HAL_DRIVER', '-DSTM32G474xx']
    flags += [f'-DBOARD_MEMS_LINE_RAMP_ENABLED={line_ramp}',
              f'-DBOARD_MEMS_FLYBACK_RAMP_ENABLED={flyback_ramp}', f'-DBOARD_MEMS_Y_USE_AB={axis_ab}',
              f'-DBOARD_MEMS_SLOW_TEST={slow_test}']
    for folder in ['Core/Inc', 'Drivers/STM32G4xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include',
                   'Drivers/CMSIS/Device/ST/STM32G4xx/Include']:
        flags.append('-I'+str(root/folder))
    entry = 'mems_only_sequence_test' if mems_only else ('slow_mems_sequence_test' if slow_test else 'mems_sequence_test')
    sources = [f'tests/{entry}.c', 'Core/Src/scan_controller.c', 'Core/Src/board_profile.c',
               'Core/Src/spi.c', 'Core/Src/dma.c',
               'Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_dma.c',
               'Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_spi.c',
               'Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_gpio.c']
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
                          (0x40000000, 0x30000), (0x48000000, 0x10000), (0xE000E000, 0x1000)]:
        emu.mem_map(address, size)
    emu.mem_write(0x08000000, binary.read_bytes())
    emu.reg_write(UC_ARM_REG_SP, 0x20018000)
    pending, stops, errors = [], [], []
    staged, dac, packet = [None]*4, [None]*4, []
    enabled, enable_events, dac_updates = False, [], []
    wire_words = []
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

    def write(cpu, access, address, size, data, _):
        nonlocal enabled, dma_starts, drain_reads, busy_reads, force_busy
        if address in (0x48000028, 0x48000428, 0x48000828):  # GPIO BRR reset
            address -= 0x10
            data = (data & 0xffff) << 16
        if address == 0x40020004:  # DMA1 IFCR W1C, GIF1 clears all channel-1 flags.
            mask = 15 if data & 1 else data & 15
            pending.append((0x40020000, value(0x40020000) & ~mask))
        elif address == 0x40013004 and data & 2 and not value(address) & 2:
            # DMA feeds one three-byte buffer into SPI. TC precedes FIFO drain
            # and wire-idle, so the production code must wait for both.
            dma_starts += 1
            count = value(0x4002000c)
            peripheral, memory = value(0x40020010), value(0x40020014)
            control = value(0x40020008)
            if count != 3 or peripheral != 0x4001300c or not control & 1:
                errors.append('DMA did not start one three-byte SPI buffer')
            if value(0x48000014) & 0x10 or data & 8:
                errors.append('DMA started outside SYNC Low or with NSS pulse insertion')
            if control & (0x4f00 | 0x60 | 0x0e) or control & 0x3090 != 0x3090:
                errors.append('DMA configuration was not byte/byte, MINC, very-high, polled')
            fault = value(symbols['mems_dma_fault'])
            force_busy = bool(value(0x40013008) & 0x80)
            if fault == 1:
                cpu.mem_write(0x40020000, struct.pack('<I', 8))  # TE
                drain_reads = busy_reads = 0
            elif fault == 2:
                cpu.mem_write(0x40020000, struct.pack('<I', 0))  # No progress
                drain_reads = busy_reads = 0
            else:
                packet.extend(cpu.mem_read(memory, count))
                cpu.mem_write(0x4002000c, struct.pack('<I', 0))
                cpu.mem_write(0x40020000, struct.pack('<I', 2))
                drain_reads, busy_reads = 3, 2
                # TXE=1 and BSY=0 while FIFO still has data: a TXE/BSY-only
                # implementation would release SYNC before the packet drains.
                cpu.mem_write(0x40013008, struct.pack('<I', 2 | (1 << 11)))
        elif address in (0x40000010, 0x40001010, 0x40001410):  # Timer SR W0C
            if any(begin <= cpu.reg_read(UC_ARM_REG_PC) < end for begin, end in event_ranges):
                return
            pending.append((address, value(address) & data))
        elif address == 0x4001300c:  # Actual SPI byte writes, assembled under SYNC.
            packet.append(data & 0xff)
        elif address in (0x48000018, 0x48000418, 0x48000818):
            old = value(address-4)
            new = (old | (data & 0xffff)) & ~(data >> 16)
            cpu.mem_write(address-4, struct.pack('<I', new))
            if address == 0x48000018 and data & 0x10 and packet:
                if (drain_reads or busy_reads or value(0x40013008) & (0x1800 | 0x80)) and not value(symbols['mems_emergency_expected']) and not value(symbols['mems_dma_fault']):
                    errors.append('SYNC rose before DMA-fed SPI finished on the wire')
                if len(packet) != 3:
                    errors.append('SPI word was not 24 bits under one SYNC')
                else:
                    word = (packet[0] << 16) | (packet[1] << 8) | packet[2]
                    wire_words.append(word)
                    channel, command = (word >> 16) & 15, (word >> 19) & 7
                    if channel < 4:
                        staged[channel] = word & 0xffff
                        if command == 2:
                            dac[:] = staged
                            dac_updates.append(tuple(dac))
                            held = dac[2:] if axis_ab else dac[:2]
                            if held != [29491,29491]:
                                errors.append('Inactive physical axis left bias')
                            if value(symbols['mems_sequence_stage']) == 1:
                                frame_commits[value(symbols['mems_frame_slot'])] += 1
                packet.clear()
            if address == 0x48000418:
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
            if mems_only and address == 0x48000018 and (not new & 8 or new & (2 | 256)):
                errors.append('MEMS-only enabled relay, B-trigger, or reference GPIO')
            if mems_only and address == 0x48000418 and not new & (1 << 12):
                errors.append('MEMS-only asserted polygon ENABLE')
        if mems_only and address == 0x40012c00 and data & 1:  # TIM1 CR1
            errors.append('MEMS-only started polygon reference timer')
        if mems_only and address == 0x40000020 and data & 1:  # TIM2 CCER
            errors.append('MEMS-only armed physical SOS capture')
        if mems_only and address == 0x48000000 and data & (3 << 2) == 2 << 2:
            errors.append('MEMS-only selected timer AF on B-trigger')

    def read(cpu, access, address, size, data, _):
        nonlocal drain_reads, busy_reads
        if address == 0x40000c24:  # TIM5 CNT clock advances in polling loops.
            cpu.mem_write(address, struct.pack('<I', (value(address)+1) & 0xffffffff))
        elif address == 0x40013008:
            if drain_reads:
                if value(symbols['mems_dma_fault']) != 3:
                    drain_reads -= 1
                status = 2 | ((1 << 11) if drain_reads else 0x80)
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
    emu.emu_start(symbols[entry] | 1, 0, count=6000000)
    result = value(symbols['mems_sequence_result'])
    if not stops or result or errors:
        raise SystemExit(f'FAIL: MEMS sequence result={result}, stops={stops}, errors={errors[:5]}')
    if 'OFF_AT_BIAS' not in enable_events or 'OFF_EMERGENCY' not in enable_events or len(dac_updates) < 400:
        raise SystemExit('Missing actual SPI/EN/motion coverage')
    expected = [10 if line_ramp else 1]*24 + [10 if flyback_ramp else 1]
    if frame_commits != expected:
        raise SystemExit(f'Wrong actual DAC writes per frame slot: {frame_commits}; expected {expected}')
    if mems_only:
        controls = [word for word in wire_words if (word >> 19) & 7 not in (0, 2)]
        if controls != [0x280001, 0x380001, 0x20000f, 0x300000] * 2:
            raise SystemExit(f'Unexpected diagnostic DAC initialization/control words: {controls}')
    print(f'PASS: generated SPI/DMA/ST HAL registers Mode 0, 8 bit, prescaler 16; '
          f'{dma_starts} single-buffer DMA words with NSSP disabled, FIFO drain before SYNC High; actual SPI '
          f'{len(dac_updates)} all-channel commits, continuous FCLK from board_init through '
          'IDLE/START/STOP/FAULT/fatal disable without rephasing, bias before EN, 200-step start/park, '
          f'line={"ramp" if line_ramp else "step"}, flyback={"ramp" if flyback_ramp else "step"}, '
          f'axis={"AB" if axis_ab else "CD"}, slow100={slow_test}, frame commits={sum(frame_commits)}, '
          + ('MEMS-only: no polygon/SOS/B-trigger activation, real DAC init, 24+1 internal slots; ' if mems_only else '24 measured triggers + 1 blank; ') +
          'STOP from latest command and immediate DAC-failure disable. No hardware accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--toolchain-bin', required=True)
    parser.add_argument('--line-ramp', type=int, choices=(0,1), default=0)
    parser.add_argument('--flyback-ramp', type=int, choices=(0,1), default=1)
    parser.add_argument('--axis-ab', type=int, choices=(0,1), default=1)
    parser.add_argument('--slow-test', type=int, choices=(0,1), default=0)
    parser.add_argument('--mems-only', action='store_true')
    args = parser.parse_args()
    run(args.toolchain_bin, args.line_ramp, args.flyback_ramp, args.axis_ab, args.slow_test, args.mems_only)
