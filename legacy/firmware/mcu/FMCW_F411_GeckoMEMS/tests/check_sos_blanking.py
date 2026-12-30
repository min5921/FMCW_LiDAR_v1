"""Run the actual board SOS IRQ/gating and scan controller as Cortex-M4 code.

Optional dependency: unicorn==2.1.4. No MCU, COM port, or motor is accessed.
The event model checks register/control behavior, not analog glitch rejection.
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
    out = root / 'build/sos-blanking-test'
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-mcpu=cortex-m4', '-mthumb', '-mfpu=fpv4-sp-d16', '-mfloat-abi=hard',
             '-O2', '-flto', '-ffunction-sections', '-fdata-sections',
             '-DUSE_HAL_DRIVER', '-DSTM32F411xE', '-DBOARD_MEMS_SLOW_TEST=0']
    for folder in ['Core/Inc', 'Drivers/STM32F4xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include',
                   'Drivers/CMSIS/Device/ST/STM32F4xx/Include']:
        flags.append('-I' + str(root / folder))
    sources = ['tests/sos_blanking_test.c', 'Core/Src/scan_controller.c',
               'Core/Src/board_profile.c', 'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c']
    objects = []
    for i, source in enumerate(sources):
        obj = out / f'{i}.o'
        subprocess.run([str(tc / 'arm-none-eabi-gcc.exe'), *flags, '-std=c11', '-Wall',
                        '-Wextra', '-Werror', '-c', str(root / source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out / 'test.ld'
    linker.write_text('''ENTRY(sos_blanking_test)
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 512K
         RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 96K }
SECTIONS { .text : { *(.text*) *(.rodata*) } > FLASH
           .data : { *(.data*) } > RAM AT > FLASH
           .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM }
''')
    elf, binary = out / 'test.elf', out / 'test.bin'
    subprocess.run([str(tc / 'arm-none-eabi-gcc.exe'), *flags, *objects, '-T', str(linker),
                    '-nostartfiles', '--specs=nano.specs', '--specs=nosys.specs',
                    '-Wl,--gc-sections', '-Wl,--fatal-warnings', '-o', str(elf)], check=True)
    subprocess.run([str(tc / 'arm-none-eabi-objcopy.exe'), '-O', 'binary', str(elf), str(binary)], check=True)
    nm = subprocess.check_output([str(tc / 'arm-none-eabi-nm.exe'), str(elf)], text=True)
    symbols = {parts[2]: int(parts[0], 16) for line in nm.splitlines()
               if len(parts := line.split()) == 3}
    emu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    for address, size in [(0x08000000, 512 * 1024), (0x20000000, 96 * 1024),
                          (0x40000000, 0x30000), (0xE000E000, 0x1000)]:
        emu.mem_map(address, size)
    emu.mem_write(0x08000000, binary.read_bytes())
    emu.reg_write(UC_ARM_REG_SP, 0x20018000)
    stopped, pending_sr = [], []
    dma_completed, spi_hold_reads = False, 0

    def write(cpu, access, address, size, value, _):
        nonlocal dma_completed, spi_hold_reads
        if address == 0x40026408:  # DMA2 LIFCR, stream 3 W1C.
            old = struct.unpack('<I', cpu.mem_read(0x40026400, 4))[0]
            pending_sr.append((0x40026400, old & ~value))
        elif address == 0x40013004 and value & 2:
            # Preloading runs before the mock Y callback: model only the DMA
            # completion and SPI drain needed by that production board path.
            cpu.mem_write(0x4002645c, struct.pack('<I', 0))
            cpu.mem_write(0x40026400, struct.pack('<I', 1 << 27))
            cpu.mem_write(0x40013008, struct.pack('<I', 2))
            now = struct.unpack('<I', cpu.mem_read(0x40000c24, 4))[0]
            cpu.mem_write(0x40000c24, struct.pack('<I', (now + 4) & 0xffffffff))
            dma_completed = True
        elif address == 0x40020418 and value & 1 and dma_completed:
            spi_hold_reads = 2
            dma_completed = False
        if address in (0x40000010, 0x40000810):  # TIM2/6 SR: write zero to clear.
            old = struct.unpack('<I', cpu.mem_read(address, 4))[0]
            pending_sr.append((address, old & value))
        elif address in (0x40020018, 0x40020418, 0x40020818):
            odr_address = address - 4
            odr = struct.unpack('<I', cpu.mem_read(odr_address, 4))[0]
            cpu.mem_write(odr_address, struct.pack('<I', (odr | (value & 0xffff)) & ~(value >> 16)))
        elif address in (0x40020028, 0x40020428, 0x40020828):
            odr_address = address - 0x14
            odr = struct.unpack('<I', cpu.mem_read(odr_address, 4))[0]
            cpu.mem_write(odr_address, struct.pack('<I', odr & ~(value & 0xffff)))

    def read(cpu, access, address, size, value, _):
        nonlocal spi_hold_reads
        if address == 0x40000c24 and spi_hold_reads:
            # SPI's one-microsecond inter-word hold uses the actual uptime
            # counter. Do not advance synthetic SOS timestamps elsewhere.
            old = struct.unpack('<I', cpu.mem_read(address, 4))[0]
            cpu.mem_write(address, struct.pack('<I', (old + 1) & 0xffffffff))
            spi_hold_reads -= 1

    def instruction(cpu, address, size, _):
        while pending_sr:
            target, value = pending_sr.pop(0)
            cpu.mem_write(target, struct.pack('<I', value))

    def interrupt(cpu, number, _):
        stopped.append(number)
        cpu.emu_stop()

    # Test functions model hardware raising SR bits. Those writes must bypass
    # W0C semantics; production board IRQ writes retain real W0C behavior.
    # The event helper remains a separate function even with LTO.
    def event_write(cpu, access, address, size, value, _):
        from unicorn.arm_const import UC_ARM_REG_PC
        pc = cpu.reg_read(UC_ARM_REG_PC)
        if any(begin <= pc < end for begin, end in event_ranges):
            if address in (0x40000010, 0x40000810):
                return
        write(cpu, access, address, size, value, _)

    event_ranges = []
    sized_nm = subprocess.check_output([str(tc / 'arm-none-eabi-nm.exe'), '-S', str(elf)], text=True)
    for line in sized_nm.splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[3] == 'raise_status':
            begin, length = int(parts[0], 16), int(parts[1], 16)
            event_ranges.append((begin, begin + length))
    if len(event_ranges) != 1:
        raise SystemExit('Missing isolated hardware-event helper')
    emu.hook_add(UC_HOOK_MEM_WRITE, event_write)
    emu.hook_add(UC_HOOK_MEM_READ, read)
    emu.hook_add(UC_HOOK_CODE, instruction)
    emu.hook_add(UC_HOOK_INTR, interrupt)
    emu.emu_start(symbols['sos_blanking_test'] | 1, 0, count=2000000)
    result = struct.unpack('<I', emu.mem_read(symbols['sos_blanking_result'], 4))[0]
    if not stopped or result:
        raise SystemExit(f'SOS regression failed: flags=0x{result:x}, interrupts={stopped}')
    print('PASS: dual-path gating, frozen live delay, 1 us prearm, UIF before IRQ/during DAC, '
          'blank suppression, 24+1 slots, wrap, STOP/speed-loss shutdown and fault handling.')
    print('ARM/register event model only; physical glitch rejection still needs measurement.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain-bin', required=True)
    run(parser.parse_args().toolchain_bin)
