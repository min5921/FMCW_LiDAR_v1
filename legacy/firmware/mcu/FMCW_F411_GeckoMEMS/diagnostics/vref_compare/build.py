"""Build only previously prepared, isolated QUIET/REPEAT firmware trees."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
from datetime import datetime, timezone
from pathlib import Path

from prepare import VARIANTS, dump_json, hashes, source_files


def find_toolchain(explicit: Path | None) -> Path:
    if explicit is not None:
        path = explicit.resolve()
    else:
        executable = shutil.which("arm-none-eabi-gcc.exe") or shutil.which("arm-none-eabi-gcc")
        if not executable:
            raise ValueError("ARM GCC was not found on PATH; pass --toolchain-bin explicitly")
        path = Path(executable).resolve().parent
    for name in ("arm-none-eabi-gcc.exe", "arm-none-eabi-objcopy.exe", "arm-none-eabi-size.exe"):
        if not (path / name).is_file():
            raise ValueError(f"Missing build.ps1 tool: {path / name}")
    return path


def build(prepared: Path, artifacts: Path | None = None, toolchain_bin: Path | None = None,
          powershell: str | None = None) -> dict:
    prepared = prepared.resolve()
    artifacts = (artifacts or prepared / "firmware").resolve()
    metadata = json.loads((prepared / "manifest.json").read_text(encoding="utf-8"))
    if not metadata.get("production_unchanged") or metadata.get("slow_test") != 0:
        raise ValueError("Invalid diagnostic preparation manifest")
    if artifacts.exists():
        raise FileExistsError(f"Artifact output must be new; refusing to overwrite: {artifacts}")
    if artifacts == prepared or prepared.is_relative_to(artifacts):
        raise ValueError("Artifact directory must not contain the prepared source trees")
    toolchain = find_toolchain(toolchain_bin)
    shell = powershell or shutil.which("powershell.exe") or shutil.which("pwsh.exe") or shutil.which("pwsh")
    if not shell:
        raise ValueError("PowerShell was not found; pass --powershell explicitly")
    variants: dict[str, Path] = {}
    for variant in VARIANTS:
        expected = prepared / variant
        recorded = Path(metadata["variants"][variant]["path"]).resolve()
        if recorded != expected or expected.is_symlink():
            raise ValueError(f"Variant path mismatch: {variant}")
        declared = json.loads((expected / "source-sha256.json").read_text(encoding="utf-8"))
        if hashes(source_files(expected)) != declared:
            raise ValueError(f"Prepared sources changed since generation: {variant}")
        if (expected / "build" / "arm-fast").exists():
            raise FileExistsError(f"Refusing an existing build output/cache in {expected}")
        if artifacts == expected or expected.is_relative_to(artifacts) or artifacts.is_relative_to(expected):
            raise ValueError("Artifact directory must be separate from each variant source/build tree")
        variants[variant] = expected
    artifacts.mkdir(parents=True, exist_ok=False)
    result = {
        "created_utc": datetime.now(timezone.utc).isoformat(), "prepared_root": str(prepared),
        "artifacts_root": str(artifacts), "toolchain_bin": str(toolchain),
        "hardware_accessed": False, "hardware_flashed": False, "variants": {},
    }
    # Windows environment names are case-insensitive. Avoid duplicate PATH/Path
    # entries in child PowerShell/CMake or SDK tools while preserving their values.
    environment = {key.upper(): value for key, value in os.environ.items()}
    for variant, target in variants.items():
        command = [str(shell), "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                   str(target / "build.ps1"), "-ToolchainBin", str(toolchain), "-SlowTest", "0"]
        process = subprocess.run(command, cwd=target, env=environment, stdout=subprocess.PIPE,
                                 stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
        log_path = artifacts / f"{variant}-build.log"
        log_path.write_text(process.stdout, encoding="utf-8")
        if process.returncode:
            result["failed_variant"] = variant
            dump_json(artifacts / "build-results.json", result)
            raise RuntimeError(f"{variant} build failed ({process.returncode}); see {log_path}")
        saved = {}
        for suffix in ("elf", "bin", "hex"):
            source = target / "build" / "arm-fast" / f"FMCW_F411_GeckoMEMS.{suffix}"
            destination = artifacts / f"FMCW_F411_VREF_{variant}_MODE0.{suffix}"
            if not source.is_file():
                raise RuntimeError(f"Missing expected build artifact: {source}")
            if suffix == "bin":
                binary = source.read_bytes()
                for identifier in ("boot_tag", "status_token"):
                    if metadata["variants"][variant][identifier].encode("ascii") not in binary:
                        raise RuntimeError(f"Wrong {identifier} identifier in {variant} firmware")
            shutil.copy2(source, destination)
            saved[suffix] = {"path": str(destination),
                             "sha256": hashlib.sha256(destination.read_bytes()).hexdigest()}
        result["variants"][variant] = {"command": command, "log": str(log_path), "artifacts": saved}
        dump_json(artifacts / "build-results.json", result)
    result["passed"] = True
    dump_json(artifacts / "build-results.json", result)
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared", required=True, type=Path)
    parser.add_argument("--artifacts", type=Path, help="Fresh archive directory; default: <prepared>/firmware")
    parser.add_argument("--toolchain-bin", type=Path)
    parser.add_argument("--powershell")
    args = parser.parse_args()
    print(json.dumps(build(args.prepared, args.artifacts, args.toolchain_bin, args.powershell),
                     ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
