"""Cortex-M7 register model for actual H750 player/SPI code; no hardware IO.

Requires unicorn==2.1.4 and an Arm GCC toolchain. Models register sequencing,
not analog timing, clock accuracy or optical synchronization.
"""
from pathlib import Path
import argparse
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn import UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_PRIMASK


def run(toolchain_bin, optimization='O2'):
    root = Path(__file__).resolve().parents[1]
    out = root / ('build/player-arm-test-' + optimization)
    out.mkdir(parents=True, exist_ok=True)
    tc = Path(toolchain_bin)
    flags = ['-mcpu=cortex-m7', '-mthumb', '-mfpu=fpv5-d16', '-mfloat-abi=hard',
             '-' + optimization, '-g', '-ffunction-sections', '-fdata-sections',
             '-DSTM32H750xx', '-DUSE_HAL_DRIVER']
    for folder in ('Core/Inc', 'Drivers/STM32H7xx_HAL_Driver/Inc',
                   'Drivers/CMSIS/Include', 'Drivers/CMSIS/Device/ST/STM32H7xx/Include'):
        flags.append('-I' + str(root / folder))
    objects = []
    for i, source in enumerate(('tests/frame_player_arm_test.c', 'Core/Src/frame_player.c',
                                'Core/Src/spi24_tx.c', 'Core/Src/mirrorcle_drv.c', 'Core/Src/ad5664.c')):
        obj = out / (str(i) + '.o')
        subprocess.run([str(tc / 'arm-none-eabi-gcc.exe'), *flags, '-std=c11',
                        '-Wall', '-Wextra', '-Werror', '-c', str(root / source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out / 'test.ld'
    linker.write_text('''ENTRY(frame_player_arm_test)
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 128K
         RAM (rwx) : ORIGIN = 0x24000000, LENGTH = 512K }
SECTIONS { .text : { *(.text*) *(.rodata*) } > FLASH
           .data : { *(.data*) } > RAM AT > FLASH
           .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM }
''', encoding='utf-8')
    elf, binary = out / 'test.elf', out / 'test.bin'
    subprocess.run([str(tc / 'arm-none-eabi-gcc.exe'), *flags, *objects,
                    '-T', str(linker), '-nostartfiles', '--specs=nano.specs', '--specs=nosys.specs',
                    '-Wl,--gc-sections', '-Wl,--fatal-warnings', '-o', str(elf)], check=True)
    subprocess.run([str(tc / 'arm-none-eabi-objcopy.exe'), '-O', 'binary', str(elf), str(binary)], check=True)
    nm = subprocess.check_output([str(tc / 'arm-none-eabi-nm.exe'), str(elf)], text=True)
    symbols = {parts[2]: int(parts[0], 16) for line in nm.splitlines()
               if len(parts := line.split()) == 3}
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    for address, size in ((0x08000000, 128 * 1024), (0x24000000, 512 * 1024),
                          (0x40000000, 0x20000), (0x58020000, 0x10000), (0xE000E000, 0x1000)):
        cpu.mem_map(address, size)
    cpu.mem_write(0x08000000, binary.read_bytes())
    cpu.reg_write(UC_ARM_REG_SP, 0x24080000)
    errors, stops, words = [], [], []
    stop_queued = stop_sent = False
    active, eot_reads = False, 0
    transmitted = False
    time_reads = 0

    def value(address):
        return struct.unpack('<I', cpu.mem_read(address, 4))[0]

    def put(address, data):
        cpu.mem_write(address, struct.pack('<I', data & 0xffffffff))

    def deliver_stop():
        nonlocal stop_sent, stop_queued
        cpu.mem_write(symbols['g_stop_req'], b'\x01')
        put(0x40001000, value(0x40001000) & ~1)  # TIM6 CEN off, as fast STOP ISR.
        put(0x58020014, value(0x58020014) & ~((1 << 9) | (1 << 11)))
        stop_sent, stop_queued = True, False

    def read(emu, access, address, size, data, _):
        nonlocal eot_reads, stop_queued, time_reads
        if address == symbols['g_frame_buf'] + 16 and value(symbols['player_test_phase']) == 2 and not stop_sent and not stop_queued:
            if emu.reg_read(UC_ARM_REG_PRIMASK):
                stop_queued = True
            else:
                deliver_stop()
        if address == 0x40000c24:
            time_reads += 1
            if time_reads % 8 == 0:
                put(address, value(address) + 1)
        elif address == 0x40013014:  # SPI1 SR: TXP/EOT.
            fault = value(symbols['spi_model_fault'])
            status = 0 if fault == 1 else 2
            if active and transmitted and fault != 2:
                eot_reads += 1
                if eot_reads >= 2:
                    status |= 8
                    if fault == 3:
                        put(0x40001010, value(0x40001010) | 1)  # Next TIM6 update during ISR.
            put(address, status)

    def write(emu, access, address, size, data, _):
        nonlocal active, eot_reads, transmitted
        if address == 0x58020018:  # GPIOA BSRR.
            old = value(address - 4)
            new = (old | (data & 0xffff)) & ~(data >> 16)
            put(address - 4, new)
            if stop_sent and value(symbols['player_test_phase']) == 2 and new & (1 << 9):
                errors.append('Marker went High again after UART STOP')
            if data & (1 << (4 + 16)):
                active, eot_reads, transmitted = True, 0, False
            if data & (1 << 4):
                if active and value(symbols['spi_model_fault']) == 0 and transmitted and eot_reads < 2:
                    errors.append('CS rose before EOT')
                active = False
        elif address == 0x40013020:  # SPI1 TXDR 32-bit access for one 24-bit word.
            if not active or value(0x58020014) & (1 << 4):
                errors.append('DAC word sent outside CS Low')
            if size != 4 or data > 0xffffff or value(0x40013004) & 0xffff != 1:
                errors.append('SPI transaction was not a single 24-bit word')
            if value(0x40013008) & 0x1f != 23 or (value(0x4001300c) >> 17) & 3 != 1:
                errors.append('SPI peripheral was not configured for 24-bit transmit-only')
            transmitted, eot_reads = True, 0
            words.append((value(symbols['player_test_phase']), data))

    def instruction(emu, address, size, _):
        if stop_queued and not emu.reg_read(UC_ARM_REG_PRIMASK):
            deliver_stop()

    def interrupt(emu, number, _):
        stops.append(number)
        emu.emu_stop()

    cpu.hook_add(UC_HOOK_MEM_READ, read)
    cpu.hook_add(UC_HOOK_MEM_WRITE, write)
    cpu.hook_add(UC_HOOK_CODE, instruction)
    cpu.hook_add(UC_HOOK_INTR, interrupt)
    cpu.emu_start(symbols['frame_player_arm_test'] | 1, 0, count=2000000)
    result = value(symbols['player_test_result'])
    if not stops or result or errors or not stop_sent:
        raise SystemExit(f'FAIL: result={result}, stops={stops}, stop_injected={stop_sent}, errors={errors[:4]}')
    ordinary = [word for phase, word in words if phase == 1]
    expected = [100, 0x10000 | 200, 0x20000 | 300, 0x130000 | 400,
                500, 0x10000 | 600, 0x20000 | 700, 0x130000 | 800]
    if ordinary != expected:
        raise SystemExit(f'Wrong actual DAC words: {ordinary}')
    print('PASS: actual H750 player/SPI/DAC ARM code; upload/count guards, MODE/STOP guards, '
          'four 24-bit words per point, marker/cyclic playback, UART STOP at marker read, '
          'TXP/EOT timeout disables output and clears CS, next-update overrun stops playback and reports once, '
          'buffer preserved on STOP/cleared on CLR. Build=' + optimization + '. '
          'Register model only; no physical board accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain-bin', required=True)
    parser.add_argument('--optimization', choices=('O0', 'O2'), default='O2')
    args = parser.parse_args()
    run(args.toolchain_bin, args.optimization)
