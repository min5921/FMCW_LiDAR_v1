# Workspace scope

This checkout is the Basic product. Read WORKSPACE.md and docs/guides/workspaces_ko.md before changing product scope or packaging.

## Basic development and release

- Work on `develop` for Basic application, MCU firmware, tools, configuration and documentation changes. Check the current branch and working tree before editing. If the checkout is on `main`, switch to `develop` while preserving existing work.
- Keep local and remote `main` at the last user-verified revision. A successful build, automated tests, a request to push to GitHub or a new commit on `develop` does not establish user verification.
- When the user explicitly confirms verification is complete (for example, “검증 완료”), promote only the changes they verified to `main`. Check the commit range first. Keep later or unrelated changes on `develop`. If the verified scope is unclear, clarify it before updating `main`.
- Verify the resulting commit on `main` and return the Basic worktree to `develop` for subsequent work. Keep CenterPoint and PCDReplay on their separate product branches.

## Product boundaries

- Keep work inside this product unless the user explicitly asks for cross-project changes.
- Preserve acquisition, FFT, live visualization, storage and RAW replay.
- Do not add CenterPoint inference, weights controls or cuDNN dependencies to this product.
- PCD file playback belongs to the separate PCDReplay product; keep its UI out of Basic.
- Share common fixes as focused commits; do not merge entire product branches together without explicit user instruction.
- Do not overwrite old packages or reuse another workspace's build cache. Use this workspace's named preset and package directory.
- Keep machine-specific SDK paths in ignored user presets or command-line arguments.
