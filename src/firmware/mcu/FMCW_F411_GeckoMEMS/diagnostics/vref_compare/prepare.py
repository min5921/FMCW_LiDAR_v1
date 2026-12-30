"""Create fresh, isolated fixed-bias QUIET/REPEAT firmware source trees.

The production sources are read only. Pattern checks deliberately fail when the
production implementation changes instead of silently producing a different test.
"""
from __future__ import annotations

import argparse
import difflib
import hashlib
import json
import shutil
from datetime import datetime, timezone
from pathlib import Path

SOURCE_ITEMS = ("Core", "Drivers", "tests", "build.ps1", "STM32F411CEUX_FLASH.ld")
VARIANTS = ("QUIET", "REPEAT")
SKIP_DIRECTORIES = {"build", "Debug", "Release", "__pycache__", ".pytest_cache", ".git"}
SKIP_SUFFIXES = {".o", ".obj", ".pyc", ".pyo", ".elf", ".bin", ".hex", ".map"}


def source_files(root: Path) -> dict[str, Path]:
    """List the source whitelist without accepting symlinked files or caches."""
    result: dict[str, Path] = {}
    for item in SOURCE_ITEMS:
        path = root / item
        if not path.exists() or path.is_symlink():
            raise ValueError(f"Missing or symlinked source item: {path}")
        candidates = path.rglob("*") if path.is_dir() else (path,)
        for candidate in candidates:
            relative = candidate.relative_to(root)
            if any(part in SKIP_DIRECTORIES for part in relative.parts):
                continue
            if candidate.is_symlink():
                raise ValueError(f"Symlinked source is unsupported: {candidate}")
            if candidate.is_file() and candidate.suffix.lower() not in SKIP_SUFFIXES:
                result[relative.as_posix()] = candidate
    return dict(sorted(result.items()))


def hashes(files: dict[str, Path]) -> dict[str, str]:
    return {name: hashlib.sha256(path.read_bytes()).hexdigest() for name, path in files.items()}


def replace_once(text: str, old: str, new: str, label: str) -> str:
    count = text.count(old)
    if count != 1:
        raise ValueError(f"Unexpected {label}: expected exactly one match, found {count}")
    return text.replace(old, new, 1)


def overlays(root: Path, variant: str) -> dict[str, str]:
    if variant not in VARIANTS:
        raise ValueError(f"Unknown diagnostic variant: {variant}")
    header_path = "Core/Inc/board_profile.h"
    app_path = "Core/Src/app.c"
    board_path = "Core/Src/board_f411.c"
    header = (root / header_path).read_text(encoding="utf-8")
    header = replace_once(
        header, "#define BOARD_Y_AMPLITUDE_DEFAULT_PERMILLE 500U",
        "#define BOARD_Y_AMPLITUDE_DEFAULT_PERMILLE 0U", "default amplitude")
    for old_tag in ("BOOT:FMCW_F411_GECKO_V3_SLOW100_YAMP_MODE0",
                    "BOOT:FMCW_F411_GECKO_V3_FAST_YAMP_SOS_COMMIT_MODE0"):
        header = replace_once(header, old_tag, f"BOOT:FMCW_F411_VREF_{variant}_MODE0", "boot tag")
    app = (root / app_path).read_text(encoding="utf-8")
    app = replace_once(
        app, '"Y_AMP_PM=%u REQUESTED_Y_AMP_PM=%u Y_AMP_MAX_PM=%u\\r\\n",',
        f'"Y_AMP_PM=%u REQUESTED_Y_AMP_PM=%u Y_AMP_MAX_PM=%u VREF_TEST={variant}\\r\\n",',
        "STATUS range suffix")
    app = replace_once(
        app, "if (amplitude_parsed != YAMP_VALID) error = SCAN_BAD_CONFIG;",
        "if (amplitude_parsed != YAMP_VALID || amplitude != 0U) error = SCAN_BAD_CONFIG;",
        "fixed-bias YAMP restriction")
    result = {header_path: header, app_path: app}
    if variant == "QUIET":
        board = (root / board_path).read_text(encoding="utf-8")
        board = replace_once(
            board,
            "    return !BOARD_MEMS_SLOW_TEST && !BOARD_MEMS_LINE_RAMP_ENABLED &&\n"
            "        controller != NULL && !controller->mems_only;",
            "    /* Diagnostic: no background input-register preloading. */\n"
            "    return false;", "SOS preload gate")
        board = replace_once(
            board,
            "    if (row >= board_y_row_count || !last_tuple_valid || line_moving) return false;\n"
            "    if (flyback) {",
            "    if (row >= board_y_row_count || !last_tuple_valid || line_moving) return false;\n"
            "    /* Keep normal startup and STOP parking; scan slots keep the bias\n"
            "       without any SPI writes while EN/FCLK/Gecko timing stays active. */\n"
            "    if (controller != NULL && controller->mems_phase == MEMS_PHASE_SCANNING) {\n"
            "        staged_ready = false;\n"
            "        return true;\n"
            "    }\n"
            "    if (flyback) {", "quiet scan write gate")
        result[board_path] = board
    return result


def dump_json(path: Path, data: object) -> None:
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def prepare(source: Path, output: Path) -> dict:
    source, output = source.resolve(), output.resolve()
    if output.exists():
        raise FileExistsError(f"Output must be a new directory; refusing to overwrite: {output}")
    if output == source or source.is_relative_to(output):
        raise ValueError("Output must not contain the production source tree")
    for item in SOURCE_ITEMS:
        if (source / item).is_dir() and output.is_relative_to(source / item):
            raise ValueError("Output must not be inside a copied production source directory")
    files = source_files(source)
    before = hashes(files)
    # Validate every transformation before creating any output directories.
    changes = {variant: overlays(source, variant) for variant in VARIANTS}
    output.mkdir(parents=True, exist_ok=False)
    dump_json(output / "source-before-sha256.json", before)
    metadata = {
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "production_source": str(source), "prepared_root": str(output),
        "source_whitelist": list(SOURCE_ITEMS), "fixed_bias_code": 29491,
        "fixed_bias_nominal_v": 90, "default_amplitude_pm": 0,
        "allowed_uart_amplitude_pm": 0, "reported_maximum_pm_for_compatibility": 1000,
        "slow_test": 0, "hardware_accessed": False, "variants": {},
    }
    for variant in VARIANTS:
        target = output / variant
        target.mkdir()
        for relative, original in files.items():
            destination = target / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(original, destination)
        patch = []
        for relative, changed in changes[variant].items():
            original = (source / relative).read_text(encoding="utf-8")
            (target / relative).write_text(changed, encoding="utf-8", newline="\n")
            patch.extend(difflib.unified_diff(original.splitlines(keepends=True),
                                             changed.splitlines(keepends=True),
                                             fromfile=f"production/{relative}",
                                             tofile=f"{variant}/{relative}"))
        (target / "SOURCE_PATCH.diff").write_text("".join(patch), encoding="utf-8")
        generated = hashes(source_files(target))
        modified = [name for name in before if before[name] != generated[name]]
        if set(modified) != set(changes[variant]):
            raise RuntimeError(f"Unexpected changed source files in {variant}: {modified}")
        dump_json(target / "source-sha256.json", generated)
        metadata["variants"][variant] = {
            "path": str(target), "boot_tag": f"BOOT:FMCW_F411_VREF_{variant}_MODE0",
            "status_token": f"VREF_TEST={variant}", "modified_files": modified,
            "source_sha256_file": str(target / "source-sha256.json"),
            "patch_file": str(target / "SOURCE_PATCH.diff"),
        }
    after = hashes(source_files(source))
    dump_json(output / "source-after-sha256.json", after)
    if after != before:
        raise RuntimeError("Production sources changed during preparation; do not use this comparison")
    metadata["production_unchanged"] = True
    dump_json(output / "manifest.json", metadata)
    return metadata


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--output", required=True, type=Path, help="Fresh comparison directory")
    args = parser.parse_args()
    print(json.dumps(prepare(args.source, args.output), ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
