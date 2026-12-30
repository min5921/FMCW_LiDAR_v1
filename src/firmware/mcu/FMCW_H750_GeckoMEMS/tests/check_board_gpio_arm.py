"""Run generated H750 timer/GPIO initializers with actual HAL and board gates.

Requires Unicorn 2.1.4 and Arm GCC. Models GPIO BSRR, TIM4 DMA request delivery,
DMA completion/disable/flags and watchdog-start LSI.
Clock frequency queries/ticks are fixture inputs. No motor, wire-level pulse
timing, interrupt latency or physical hardware is modeled.
"""
from pathlib import Path
import argparse
import struct
import subprocess
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn import UC_HOOK_CODE, UC_HOOK_INTR, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP


def run(toolchain_bin):
    root = Path(__file__).resolve().parents[1]
    out = root / 'build/board-arm-test'
    out.mkdir(parents=True, exist_ok=True)
    tc = Path(toolchain_bin)
    flags = ['-mcpu=cortex-m7', '-mthumb', '-mfpu=fpv5-d16', '-mfloat-abi=hard',
             '-O2', '-g', '-ffunction-sections', '-fdata-sections',
             '-DSTM32H750xx', '-DUSE_HAL_DRIVER', '-DUSE_PWR_LDO_SUPPLY']
    for folder in ('Core/Inc', 'Drivers/STM32H7xx_HAL_Driver/Inc',
                   'Drivers/CMSIS/Include', 'Drivers/CMSIS/Device/ST/STM32H7xx/Include'):
        flags.append('-I' + str(root / folder))
    sources = ['tests/board_gpio_arm_test.c', 'Core/Src/stm32h7xx_hal_msp.c',
               'Core/Src/board_profile.c', 'Core/Src/trigger_pa9.c']
    sources += ['Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_' + name + '.c'
                for name in ('gpio', 'tim', 'tim_ex', 'iwdg', 'cortex', 'dma')]
    objects = []
    for index, source in enumerate(sources):
        obj = out / (str(index) + '.o')
        subprocess.run([str(tc / 'arm-none-eabi-gcc.exe'), *flags, '-std=c11',
                        '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter',
                        '-c', str(root / source), '-o', str(obj)], check=True)
        objects.append(str(obj))
    linker = out / 'test.ld'
    linker.write_text('''ENTRY(board_gpio_arm_test)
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
                          (0x40000000, 0x30000), (0x58000000, 0x30000),
                          (0x5c000000, 0x10000), (0xe000e000, 0x1000)):
        cpu.mem_map(address, size)
    cpu.mem_write(0x08000000, binary.read_bytes())
    cpu.reg_write(UC_ARM_REG_SP, 0x24080000)
    stops, errors = [], []
    dma_transfers, cache_cleans = [], []
    pending_high = timer_active = False
    timer_ticks = 0
    timed_pulses = []

    def value(address):
        return struct.unpack('<I', cpu.mem_read(address, 4))[0]

    def put(address, data):
        cpu.mem_write(address, struct.pack('<I', data & 0xffffffff))

    def dma(index, accepted=False):
        stream = 0x40020010 + 0x18 * index
        request = (1 << 10) if index == 0 else (1 << 8)
        if not accepted and not value(0x4000080c) & request:
            return
        if not value(stream) & 1 or value(stream + 4) != 1:
            return
        if value(0x40020800 + index * 4) & 127 != (30 if index == 0 else 32):
            errors.append('Wrong TIM4 DMAMUX request')
        if value(stream + 8) != 0x58020018:
            errors.append('DMA did not target PA9 GPIO BSRR')
            return
        source = value(stream + 12)
        if not 0x24000000 <= source < 0x24080000:
            errors.append('DMA source outside AXI SRAM')
        word = value(source)
        if word != (1 << 9 if index == 0 else 1 << 25):
            errors.append('DMA modified a signal other than PA9')
        put(0x58020014, (value(0x58020014) | (word & 65535)) & ~(word >> 16))
        put(stream + 4, 0)
        put(stream, value(stream) & ~1)
        put(0x40020000, value(0x40020000) | (1 << (5 if index == 0 else 11)))
        dma_transfers.append(index)
        if timer_active:
            timed_pulses[-1]['edges'].append((timer_ticks, index))

    def write(emu, access, address, size, data, _):
        nonlocal pending_high, timer_active, timer_ticks
        if address in (0x58020018, 0x58020418):
            put(address - 4, (value(address - 4) | (data & 0xffff)) & ~(data >> 16))
        elif address == 0x58004800 and data == 0xcccc:
            # Starting IWDG starts LSI; PR/RLR/SR remain ordinary model registers.
            put(0x58024474, value(0x58024474) | 3)
        elif address == 0x40020008:  # DMA LIFCR write-one-to-clear.
            put(0x40020000, value(0x40020000) & ~data)
        elif address == 0x40020010 and not data & 1 and pending_high:
            dma(0, accepted=True)  # Drain an already accepted transfer first.
            pending_high = False
        elif address == symbols['board_model_request']:
            if data == 1:
                dma(0)
            elif data == 2:
                dma(1)
            elif data == 3:
                pending_high = True
            elif data == 5:
                put(0x40020000, value(0x40020000) | (1 << 3))
            elif data == 7:
                if value(0x40000808) & 0x10007 != 6 or not value(0x40000820) & 1:
                    errors.append('SOS trigger/capture was not armed')
                if value(0x40000828) != 239 or not value(0x40000800) & 8:
                    errors.append('Wrong counter tick/one-pulse mode')
                timer_active, timer_ticks = True, 0
                timed_pulses.append({'delay': value(0x40000838), 'end': value(0x4000082c) + 1, 'edges': []})
                put(0x40000800, value(0x40000800) | 1)
        elif address == 0xe000ef68:
            cache_cleans.append(data)

    def read(emu, access, address, size, data, _):
        nonlocal timer_active, timer_ticks
        if address == 0x40000c24:
            put(address, value(address) + 1)
            if timer_active:
                timer_ticks += 1
                put(0x40000824, timer_ticks)
                if timer_ticks == value(0x40000838):
                    dma(0)
                if timer_ticks == value(0x4000082c) + 1:
                    dma(1)
                    put(0x40000800, value(0x40000800) & ~1)
                    timer_active = False

    def instruction(emu, address, size, _):
        if address == symbols.get('Error_Handler'):
            errors.append('Generated initializer called Error_Handler')
            emu.emu_stop()

    def interrupt(emu, number, _):
        stops.append(number)
        emu.emu_stop()

    cpu.hook_add(UC_HOOK_MEM_WRITE, write)
    from unicorn import UC_HOOK_MEM_READ
    cpu.hook_add(UC_HOOK_MEM_READ, read)
    cpu.hook_add(UC_HOOK_CODE, instruction)
    cpu.hook_add(UC_HOOK_INTR, interrupt)
    cpu.emu_start(symbols['board_gpio_arm_test'] | 1, 0, count=2000000)
    result = value(symbols['board_test_result'])
    for pulse in timed_pulses:
        if pulse['edges'] != [(pulse['delay'], 0), (pulse['end'], 1)] or pulse['end'] - pulse['delay'] != 10:
            errors.append('Modeled SOS pulse delay/width was incorrect: ' + repr(pulse))
    if not stops or result or errors or pending_high or len(timed_pulses) != 3 or len(dma_transfers) < 13 or len(cache_cleans) != 2:
        raise SystemExit(f'FAIL: board fixture line={result}, stops={stops}, errors={errors}')
    print('PASS: actual CubeMX GPIO/TIM1/2/4/5/6/7/8/IWDG initializers, HAL GPIO/timer code, '
          'AF1 PA8/AF2 PB6, shared PA9 GPIO + CC2/update DMA, blank slots, STOP before/during/queued High, '
          'DMA error/timeout, stale requests after waveform handover, cache clean, '
          'missing-AF/DMA boot guards, unchanged PB7 and FCLK. Register model only; no physical board accessed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain-bin', required=True)
    run(parser.parse_args().toolchain_bin)
