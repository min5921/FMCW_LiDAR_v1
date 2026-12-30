"""Run actual isolated QUIET/REPEAT board, ST HAL and controller code on M4.

Requires unicorn==2.1.4 and the Arm GNU toolchain. No hardware is accessed.
The existing DMA/SPI MMIO model is copied and adapted beside the supplied
isolated trees; production and prepared Core/tests are never modified.
"""
from pathlib import Path
import argparse
import importlib.util
import json
import re
import shutil


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise RuntimeError(f"Model anchor changed or is ambiguous: {old[:90]!r}")
    return source.replace(old, new, 1)


def check(project_root, variant, toolchain_bin):
    project = Path(project_root).resolve()
    original = Path(__file__).resolve().parents[2]
    if project == original:
        raise ValueError("Select a prepared isolated tree, never the normal F411 project")
    if variant not in ("QUIET", "REPEAT"):
        raise ValueError("Expected QUIET or REPEAT")
    for file in ("Core/Src/board_f411.c", "tests/mems_sequence_test.c", "tests/check_mems_sequence.py"):
        if not (project / file).is_file():
            raise FileNotFoundError(project / file)
    out = project.parent.parent / "arm-models" / variant
    out.mkdir(parents=True, exist_ok=True)
    fixture = out / "vref_sequence_test.c"
    shutil.copyfile(Path(__file__).with_name("vref_sequence_test.c"), fixture)
    source = (project / "tests/check_mems_sequence.py").read_text(encoding="utf-8")
    source = source.split("\nif __name__ == '__main__':", 1)[0]
    source = replace_once(source, "    root = Path(__file__).resolve().parents[1]", f"    root = Path({str(project)!r})")
    source, count = re.subn(r"^    out = root/f'.*'$", lambda _: f"    out = Path({str(out / 'arm')!r})", source, flags=re.M)
    if count != 1:
        raise RuntimeError("Missing isolated output-directory anchor")
    source, count = re.subn(r"^    entry = .*\n", "    entry = 'vref_sequence_test'\n", source, count=1, flags=re.M)
    if count != 1:
        raise RuntimeError("Missing test-entry anchor")
    source = replace_once(source, "    for folder in ['Core/Inc'", f"    flags.append('-DVREF_TEST_REPEAT={int(variant == 'REPEAT')}')\n    flags.append('-I'+str(root/'tests'))\n    for folder in ['Core/Inc'")
    source = replace_once(source, "    sources = [f'tests/{entry}.c',", f"    sources = [{str(fixture)!r},")
    source = replace_once(source, "    wire_phases = {}", "    wire_phases = {}\n    vref_phase_words, vref_phase_dma = {}, {}\n    vref_reference_enabled = False")
    source = replace_once(source,
        "        nonlocal enabled, dma_starts, drain_reads, busy_reads, force_busy",
        "        nonlocal enabled, dma_starts, drain_reads, busy_reads, force_busy, vref_reference_enabled")
    source = replace_once(source, "            dma_starts += 1", """            dma_starts += 1
            vref_phase = value(symbols['vref_wire_phase'])
            vref_phase_dma[vref_phase] = vref_phase_dma.get(vref_phase, 0) + 1
            if VREF_VARIANT == 'QUIET' and vref_phase in (2, 5):
                errors.append('QUIET transmitted SPI while MEMS_PHASE_SCANNING')""")
    source = replace_once(source, "                    wire_words.append(word)", """                    wire_words.append(word)
                    vref_phase = value(symbols['vref_wire_phase'])
                    vref_phase_words.setdefault(vref_phase, []).append(word)
                    vref_command = (word >> 19) & 7
                    vref_channel = (word >> 16) & 7
                    if vref_command in (0, 2) and vref_channel < 4:
                        if word & 0xffff != 29491:
                            errors.append('Diagnostic data word left the independent 90 V bias code 29491')
                    elif word == 0x0f0000:
                        pass
                    elif vref_phase not in (1, 4, 7) or word not in (0x280001, 0x380001, 0x20000f, 0x300000):
                        errors.append('Reset/reference/configuration command appeared outside startup')
                    if word == 0x280001:
                        vref_reference_enabled = False
                    elif word == 0x380001:
                        vref_reference_enabled = True""")
    source = replace_once(source, "                    if commit:\n                        dac_updates.append(tuple(dac))", """                    if commit:
                        if tuple(dac) != (29491, 29491, 29491, 29491):
                            errors.append('Actual committed four-channel tuple left the independent all-bias oracle')
                        dac_updates.append(tuple(dac))""")
    source = replace_once(source, "                if on and not enabled:\n", """                if on and not enabled:
                    if not vref_reference_enabled:
                        errors.append('EN rose without the internal-reference enable command')
""")
    tail_anchor = "    if 'OFF_AT_BIAS' not in enable_events"
    if source.count(tail_anchor) != 1:
        raise RuntimeError("Missing terminal model-validation anchor")
    source = source.split(tail_anchor, 1)[0] + '''    startup_phases = (1, 4, 7) if VREF_VARIANT == 'REPEAT' else (1, 4)
    controls = (0x280001, 0x380001, 0x20000f, 0x300000)
    for phase in startup_phases:
        actual = tuple(word for word in vref_phase_words.get(phase, [])
                       if (word >> 19) & 7 not in (0, 1, 2))
        if actual != controls:
            raise SystemExit(f'Startup phase {phase} did not use the exact reset/reference/power/LDAC sequence: {actual}')
    if enable_events.count('ON_AT_BIAS') != len(startup_phases) or enable_events.count('OFF_AT_BIAS') != 2:
        raise SystemExit(f'Wrong bias-qualified enable/shutdown events: {enable_events}')
    if not vref_reference_enabled:
        raise SystemExit('Reference-enable command state was unexpectedly cleared')
    for phase in (3, 6):
        words = vref_phase_words.get(phase, [])
        if len(words) != 800 or any((word >> 16) not in (0, 1, 2, 19) for word in words):
            raise SystemExit(f'STOP phase {phase} did not retain its 200 four-channel park updates')
    if VREF_VARIANT == 'QUIET':
        if vref_phase_dma.get(2, 0) or vref_phase_dma.get(5, 0):
            raise SystemExit('QUIET had an SPI transaction between scanning start and STOP')
        if 'OFF_EMERGENCY' in enable_events:
            raise SystemExit('QUIET unexpectedly entered emergency disable')
    else:
        for phase, expected in ((2, 324), (5, 272)):
            words = vref_phase_words.get(phase, [])
            if len(words) != expected:
                raise SystemExit(f'REPEAT phase {phase} word count {len(words)} differs from {expected}')
        if vref_phase_words.get(2, []).count(0x0f0000) != 48:
            raise SystemExit('REPEAT did not perform one update-all for each of 48 measured SOS events')
        if enable_events.count('OFF_EMERGENCY') != 1 or vref_phase_dma.get(8) != 1 or vref_phase_words.get(8):
            raise SystemExit('Injected repeat DMA fault did not gate capture and disable EN before a complete command')
    result_data = {'variant': VREF_VARIANT, 'passed': True, 'hardware_accessed': False,
        'startup_control_phases': list(startup_phases), 'dma_words': dma_starts,
        'committed_tuples': len(dac_updates), 'word_count_by_phase': {str(k): len(v) for k,v in vref_phase_words.items()},
        'dma_count_by_phase': vref_phase_dma, 'enable_events': enable_events,
        'steady_gecko_frames': 2, 'steady_gecko_measured_triggers': 48, 'steady_mems_only_frames': 2,
        'all_channel_code': 29491, 'reference_enable_command_retained': True,
        'limitations': 'Cortex-M4 register/command model only; no analog Vref, voltage/current, physical settling, or wire integrity measurement'}
    (out.parent/'results.json').write_text(json.dumps(result_data, indent=2), encoding='utf-8')
    print(f'PASS {VREF_VARIANT}: actual generated F4 timer/SPI/DMA+ST HAL and controller; all four DAC codes 29491; '
          f'exact startup controls, EN at bias, FCLK retained, 48 SOS triggers/2 frames and 2 MEMS_ONLY frames; '
          f'scanning SPI words Gecko={len(vref_phase_words.get(2, []))}, MEMS_ONLY={len(vref_phase_words.get(5, []))}; '
          '200-step STOP/EN-off preserved; no hardware accessed.')
'''
    source = f"import json\nVREF_VARIANT = {variant!r}\n" + source
    runner = out / "runner.py"
    runner.write_text(source, encoding="utf-8")
    spec = importlib.util.spec_from_file_location(f"vref_model_{variant.lower()}", runner)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.run(toolchain_bin, 0, 1, 1, 0)
    return json.loads((out / "results.json").read_text(encoding="utf-8"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project-root", required=True, type=Path)
    parser.add_argument("--variant", required=True, choices=("QUIET", "REPEAT"))
    parser.add_argument("--toolchain-bin", required=True)
    options = parser.parse_args()
    check(options.project_root, options.variant, options.toolchain_bin)
