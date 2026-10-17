"""Execute generated USART1 and real ST HAL RX/TX/error IRQ on Cortex-M4.

Optional dependency: unicorn==2.1.4. Models registers, never accesses hardware.
"""
from pathlib import Path
import argparse
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn import UC_HOOK_INTR, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_SP


def run(toolchain_bin):
    root = Path(__file__).resolve().parents[1]
    tc = Path(toolchain_bin)
    out = root/'build/uart-register-test'
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard',
             '-O2', '-flto', '-ffunction-sections', '-fdata-sections',
             '-DUSE_HAL_DRIVER', '-DSTM32G474xx', '-DHSE_VALUE=8000000U']
    for folder in ['Core/Inc', 'Drivers/STM32G4xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include',
                   'Drivers/CMSIS/Device/ST/STM32G4xx/Include']:
        flags.append('-I'+str(root/folder))
    sources = ['tests/uart_register_test.c', 'Core/Src/usart.c', 'Core/Src/uart_console.c',
               'Core/Src/console_queue.c']
    sources += ['Drivers/STM32G4xx_HAL_Driver/Src/stm32g4xx_hal_'+name+'.c'
                for name in ['uart', 'uart_ex', 'gpio', 'cortex', 'dma', 'dma_ex']]
    objects = []
    for i, source in enumerate(sources):
        obj = out/f'{i}.o'
        subprocess.run([str(tc/'arm-none-eabi-gcc.exe'), *flags, '-std=c11', '-Wall', '-Wextra',
                        '-Werror', '-c', str(root/source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out/'test.ld'
    linker.write_text('''ENTRY(uart_register_test)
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
    pending, stops = [], []

    def value(address):
        return struct.unpack('<I', emu.mem_read(address, 4))[0]

    def write(cpu, access, address, size, data, _):
        if address == 0x40013820:  # USART1 ICR: write one clears ISR flags.
            pending.append((0x4001381c, value(0x4001381c) & ~data))
        elif address == 0x40013818 and data & 8:  # RQR RXFRQ
            pending.append((0x4001381c, value(0x4001381c) & ~(1 << 5)))
        elif 0xE000E100 <= address < 0xE000E110:  # NVIC ISER W1S
            pending.append((address, value(address) | data))
        elif 0xE000E180 <= address < 0xE000E190:  # NVIC ICER W1C
            pending.append((address-0x80, value(address-0x80) & ~data))

    def read(cpu, access, address, size, data, _):
        if address == 0x40013824:  # RDR consumption clears RXNE.
            cpu.mem_write(0x4001381c, struct.pack('<I', value(0x4001381c) & ~(1 << 5)))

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
    emu.emu_start(symbols['uart_register_test'] | 1, 0, count=2000000)
    result = value(symbols['test_result'])
    if not stops or result:
        raise SystemExit(f'FAIL: UART real HAL/register model result={result}, stops={stops}')
    print('PASS: USART1 PA9/PA10 AF7, 115200 BRR=1250, 8-N-1, IRQ priority 5, RX FE/ORE recovery and TX through last stop bit. No hardware accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--toolchain-bin', required=True)
    run(parser.parse_args().toolchain_bin)
