# Workspace scope

This checkout is the Basic product. Read WORKSPACE.md and docs/guides/workspaces_ko.md before changing product scope or packaging.

## Basic development and release

- Work on `develop` for Basic application, MCU firmware, tools, configuration and documentation changes. Check the current branch and working tree before editing. If the checkout is on `main`, switch to `develop` while preserving existing work.
- Keep local and remote `main` at the last user-verified revision. A successful build, automated tests, a request to push to GitHub or a new commit on `develop` does not establish user verification.
- When the user explicitly confirms verification is complete (for example, “검증 완료”), promote only the changes they verified to `main`. Check the commit range first. Keep later or unrelated changes on `develop`. If the verified scope is unclear, clarify it before updating `main`.
- Verify the resulting commit on `main` and return the Basic worktree to `develop` for subsequent work. Keep CenterPoint and PCDReplay on their separate product branches.

## Basic scanner support

- Use H750 V5 (`src/firmware/mcu/FMCW_H750_GeckoMEMS/`) as the sole target for new scanner features and integration testing. The same firmware supports `MEMS Mirror` (`WAVEFORM`) and `Polygon` (`GECKO`).
- Keep F411 V3 and G474 V13 (Polygon only), the original H750 `FMCW_LiDAR_MCU` (MEMS Mirror only) and their wiring references in `legacy/firmware/mcu/`. Preserve UART compatibility in `src/drivers/mcu/`, tests and release archives. Extend Legacy firmware only on request. Look up source paths at the tagged revision when comparing older builds.

## Verified MCU firmware

- When preparing firmware for testing, record the source commit and build options and keep the matching build outputs available until the user reports the result.
- When the user confirms MCU verification is complete (“검증 완료”), release each verified board separately. Application-only verification does not release firmware. Identify the board, firmware version, tested build configuration and source commit from the verification context.
- Preserve the tested build's `.hex`, `.elf` and `.bin` together in `build/package_archive/mcu/<board>/v<version>/`. If HEX or BIN is missing, generate it from the verified ELF with `arm-none-eabi-objcopy`. Never substitute a later build or mix profiles such as FAST and SLOW100.
- Include a manifest with the board, version, build options, verified source commit, corresponding `main` commit and SHA-256 of each file. Verify the archived files against the tested build. If the build or its source cannot be identified, report what is missing before tagging.
- After promoting the verified changes, confirm the firmware sources match the tested revision and create an annotated tag on that exact `main` commit. Use `mcu/<board>/v<version>` (for example, `mcu/h750/v5`, `mcu/f411/v3` or `mcu/g474/v13`). Never move an existing tag or overwrite an archived release.
- Push only the verified board tags to `origin`. Keep binaries out of Git history. For GitHub Releases, attach the three files and manifest to the matching tag. Report the tag, commit and archive location for each board and distinguish local copies from published assets.

## Product boundaries

- Keep work inside this product unless the user explicitly asks for cross-project changes.
- Preserve acquisition, FFT, live visualization, storage and RAW replay.
- Do not add CenterPoint inference, weights controls or cuDNN dependencies to this product.
- PCD file playback belongs to the separate PCDReplay product; keep its UI out of Basic.
- Share common fixes as focused commits; do not merge entire product branches together without explicit user instruction.
- Do not overwrite old packages or reuse another workspace's build cache. Use this workspace's named preset and package directory.
- Keep machine-specific SDK paths in ignored user presets or command-line arguments.
