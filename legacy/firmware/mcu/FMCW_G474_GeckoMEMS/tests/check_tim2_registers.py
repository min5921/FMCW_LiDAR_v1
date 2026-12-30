"""Execute generated TIM2/TIM3/TIM7 + actual ST HAL ARM code without physical hardware.

Optional test dependency: python -m pip install unicorn==2.1.4
Usage: python tests/check_tim2_registers.py --toolchain-bin <Arm GCC bin>
       [--tim-source <old tim.c>] [--expected-failures 1]
"""
from pathlib import Path
import argparse
import struct
import subprocess

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_INTR
from unicorn.arm_const import UC_ARM_REG_SP


def run(args):
    root = Path(__file__).resolve().parents[1]
    toolchain = Path(args.toolchain_bin)
    out = root / 'build/tim2-register-test' / ('before' if args.expected_failures else 'fixed')
    out.mkdir(parents=True, exist_ok=True)
    gcc = toolchain / 'arm-none-eabi-gcc.exe'
    hal = root / 'Drivers/STM32G4xx_HAL_Driver'
    flags = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard',
             '-O2', '-ffunction-sections', '-fdata-sections', '-DUSE_HAL_DRIVER', '-DSTM32G474xx']
    for folder in ['Core/Inc', 'Drivers/STM32G4xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include',
                   'Drivers/CMSIS/Device/ST/STM32G4xx/Include']:
        flags.append('-I' + str(root / folder))
    sources = [Path(args.tim_source) if args.tim_source else root / 'Core/Src/tim.c',
               root / 'tests/tim2_register_test.c', hal / 'Src/stm32g4xx_hal_tim.c',
               hal / 'Src/stm32g4xx_hal_tim_ex.c', hal / 'Src/stm32g4xx_hal_gpio.c',
               hal / 'Src/stm32g4xx_hal_cortex.c']
    objects = []
    for i, source in enumerate(sources):
        obj = out / f'{i}.o'
        subprocess.run([str(gcc), *flags, '-x', 'c', '-std=c11', '-Wall', '-Wextra', '-Werror',
                        '-c', str(source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out / 'test.ld'
    linker.write_text('''ENTRY(tim2_register_test)
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
         RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 96K }
SECTIONS { .text : { *(.text*) *(.rodata*) } > FLASH
           .data : { *(.data*) } > RAM AT > FLASH
           .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM }
''')
    elf = out / 'test.elf'
    binary = out / 'test.bin'
    subprocess.run([str(gcc), *flags[:4], *objects, '-T', str(linker),
                    '-nostartfiles', '--specs=nano.specs', '--specs=nosys.specs', '-Wl,--gc-sections',
                    '-Wl,--fatal-warnings', '-o', str(elf)], check=True)
    subprocess.run([str(toolchain / 'arm-none-eabi-objcopy.exe'), '-O', 'binary', str(elf), str(binary)], check=True)
    nm = subprocess.check_output([str(toolchain / 'arm-none-eabi-nm.exe'), str(elf)], text=True)
    symbols = {parts[2]: int(parts[0], 16) for line in nm.splitlines() if len(parts := line.split()) == 3}
    emu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    for address, size in [(0x08000000, 512 * 1024), (0x20000000, 96 * 1024),
                          (0x40000000, 0x30000), (0x48000000, 0x10000), (0xE000E000, 0x1000)]:
        emu.mem_map(address, size)
    emu.mem_write(0x08000000, binary.read_bytes())
    emu.reg_write(UC_ARM_REG_SP, 0x20018000)
    stopped = []
    def interrupt(cpu, number, _):
        stopped.append(number)
        cpu.emu_stop()
    emu.hook_add(UC_HOOK_INTR, interrupt)
    emu.emu_start(symbols['tim2_register_test'] | 1, 0, count=500000)
    values = {name: struct.unpack('<I', emu.mem_read(symbols[name], 4))[0]
              for name in ['tim2_test_result', 'tim2_test_ccmr1', 'tim2_test_ccer',
                           'tim3_test_arr', 'tim3_test_ccr1', 'tim3_test_ccr2']}
    print(f'ARM TIM2/TIM3/TIM7 init: {values}, interrupts={stopped}')
    if not stopped or values['tim2_test_result'] != args.expected_failures:
        raise SystemExit('Unexpected timer/input/output register configuration')
    print('Expected register configuration verified. No MCU/COM port was accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain-bin', required=True)
    parser.add_argument('--tim-source')
    parser.add_argument('--expected-failures', type=int, default=0)
    run(parser.parse_args())
