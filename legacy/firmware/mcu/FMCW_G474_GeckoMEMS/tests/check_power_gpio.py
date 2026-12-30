"""ARM regression: actual early-safe + CubeMX GPIO code. No physical MCU access.

Uses the optional unicorn==2.1.4 test dependency, like check_tim2_registers.py.
"""
from pathlib import Path
import argparse
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_INTR, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP


def run(toolchain_bin):
    root = Path(__file__).resolve().parents[1]
    tc = Path(toolchain_bin)
    out = root/'build/power-gpio-test'
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard',
             '-O2', '-flto', '-ffunction-sections', '-fdata-sections', '-DUSE_HAL_DRIVER', '-DSTM32G474xx']
    for folder in ['Core/Inc', 'Drivers/STM32G4xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include',
                   'Drivers/CMSIS/Device/ST/STM32G4xx/Include']:
        flags.append('-I'+str(root/folder))
    sources = ['Core/Src/board_g474.c', 'Core/Src/gpio.c', 'tests/power_gpio_test.c',
               'Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_gpio.c',
               'Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_cortex.c']
    objects = []
    for i, source in enumerate(sources):
        obj = out/f'{i}.o'
        subprocess.run([str(tc/'arm-none-eabi-gcc.exe'), *flags, '-std=c11', '-Wall', '-Wextra',
                        '-Werror', '-c', str(root/source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out/'test.ld'
    linker.write_text('''ENTRY(power_gpio_test)
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
         RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 96K }
SECTIONS { .text : { *(.text*) *(.rodata*) } > FLASH
           .data : { *(.data*) } > RAM AT > FLASH
           .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM }
''')
    elf, binary = out/'test.elf', out/'test.bin'
    subprocess.run([str(tc/'arm-none-eabi-gcc.exe'), *flags, *objects, '-T', str(linker),
                    '-nostartfiles', '--specs=nano.specs', '--specs=nosys.specs', '-Wl,--gc-sections',
                    '-Wl,--fatal-warnings', '-o', str(elf)], check=True)
    subprocess.run([str(tc/'arm-none-eabi-objcopy.exe'), '-O', 'binary', str(elf), str(binary)], check=True)
    nm = subprocess.check_output([str(tc/'arm-none-eabi-nm.exe'), str(elf)], text=True)
    symbols = {parts[2]: int(parts[0], 16) for line in nm.splitlines() if len(parts := line.split()) == 3}
    emu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    for address, size in [(0x08000000, 512*1024), (0x20000000, 96*1024),
                          (0x40000000, 0x30000), (0x48000000, 0x10000), (0xE000E000, 0x1000)]:
        emu.mem_map(address, size)
    emu.mem_write(0x08000000, binary.read_bytes())
    emu.reg_write(UC_ARM_REG_SP, 0x20018000)
    # Simulate an inherited ON command to exercise ordered early shutdown.
    emu.mem_write(0x48000014, struct.pack('<I', 0))
    writes, stopped = [], []

    def write(cpu, access, address, size, value, _):
        if address in (0x48000018, 0x48000418, 0x48000818):  # GPIO BSRR
            odr_address = address - 4
            odr = struct.unpack('<I', cpu.mem_read(odr_address, 4))[0]
            cpu.mem_write(odr_address, struct.pack('<I', (odr | (value & 0xffff)) & ~(value >> 16)))
            writes.append((address, value))
        elif address in (0x48000028, 0x48000428, 0x48000828):  # GPIO BRR (HAL Low)
            odr_address = address - 0x14
            odr = struct.unpack('<I', cpu.mem_read(odr_address, 4))[0]
            cpu.mem_write(odr_address, struct.pack('<I', odr & ~(value & 0xffff)))
            writes.append((address, value))

    def interrupt(cpu, number, _):
        stopped.append(number)
        cpu.emu_stop()

    emu.hook_add(UC_HOOK_MEM_WRITE, write)
    emu.hook_add(UC_HOOK_INTR, interrupt)
    emu.emu_start(symbols['power_gpio_test'] | 1, 0, count=500000)
    result = struct.unpack('<I', emu.mem_read(symbols['power_gpio_result'], 4))[0]
    enable_release = next(i for i, (a,v) in enumerate(writes) if a == 0x48000418 and v & (1 << 12))
    supply_off = next(i for i, (a,v) in enumerate(writes) if a == 0x48000018 and v & (1 << 3))
    if not stopped or result or enable_release >= supply_off:
        raise SystemExit(f'GPIO regression failed: flags={result}, writes={writes}')
    print('PASS: actual ARM early-safe/CubeMX GPIO: ENABLE released before PA3 High; relay PP/pull-up/OFF, ENABLE OD/released.')
    print('PASS: actual relay callback drives PA3 Low for ON and High for OFF.')
    print('Register emulation only; no MCU, relay, or COM port was accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain-bin', required=True)
    run(parser.parse_args().toolchain_bin)
