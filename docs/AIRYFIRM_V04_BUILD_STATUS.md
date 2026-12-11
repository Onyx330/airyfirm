# AIRYFIRM V0.4 build status

Source checkout: `airyfirm/dual-dvr`, starting at `662221199498c4e3cbbbfbab53cb038a706b127e`. The original `F:\AIRYFIRM\ripples` repository and Git history remain intact. No firmware was flashed or booted.

## CI preflight

Read-only remote queries found `origin=https://github.com/LVTY-AI/hdzero-goggle.git`, default branch `main` (`7e29f7ad8f574686b9107bf5e941640751d0b326` at the time of inspection), and no remote `airyfirm/dual-dvr` branch. GitHub's workflow API lists four active upstream workflows, including `build_and_release_boxpro.yml`, but not `airyfirm-boxpro-validation.yml`; the latter returns HTTP 404 on upstream `main`. No GitHub CLI is installed and no write permission was established. Nothing was pushed, dispatched, or released.

The V0.3 `workflow_dispatch` alone cannot launch while the workflow file is absent from the default branch. V0.4 adds a `push` trigger restricted to `airyfirm/dual-dvr` and `contents: read` permissions. This allows a future authorized push to a user-controlled repository to run the complete comparison without changing its default branch. The workflow was validated with actionlint 1.7.12 (`actionlint_exit=0`), but **has not run on GitHub**. Publishing and triggering it require the repository owner's authorization and a user-controlled remote URL. Pushing to the upstream Ripples `origin` is not assumed.

The Linux job checks out full history on Ubuntu 22.04, verifies the exact Bootlin `armv7-eabihf--musl--stable-2018.02-2` archive against SHA-256 `fcf96bf164c103285cb2cbe4fa25f708e8adb2cf39b576717c4d42955a744060`, records host package and bundled SDK hashes, verifies the peeled upstream tag `3f0461f4f204e392667feff9561f7b26d7b665da`, builds pristine baseline first, then AIRYFIRM with the same toolchain. It verifies the AIRYFIRM No OSD CMake gate is OFF before compiling. It separately builds and smoke-runs the BoxPro emulator, runs available C and Python tests, uploads complete logs and output hashes, and fails if any required build/test fails or the expected BoxPro `.bin` is absent. The build uses bundled SDK files; no SDK version was substituted.

## Local environment

Windows 10 Enterprise LTSC 2021 has `wsl.exe` but no registered Linux distro, Docker/Podman, CMake, make or pinned ARM toolchain. Read-only `DISM /Online /Get-FeatureInfo` for WSL and VirtualMachinePlatform returned error 740 (elevation required); `systeminfo` virtualization detail returned access denied. WSL feature state and virtualization readiness therefore remain unknown. Enabling WSL2, installing Ubuntu or rebooting would require an administrator-controlled host change, which was not performed. No Linux-native working copy was created.

## Result

Four isolated native C tests passed again; see `docs/build-logs/v0.4/native-tests.txt`. CI YAML lint and shell syntax passed. The two Python safety scripts were attempted on Windows with portable TinyCC but could not complete: one requires POSIX `unistd.h` and sanitizer support, the other invokes `/bin/sh`; exact logs are in `docs/build-logs/v0.4/`. Full Linux C/Python suites, baseline firmware, AIRYFIRM firmware and BoxPro emulator **have not run** in V0.4. There is no new `.bin`, firmware SHA-256 or compile-warning comparison. No OSD remains gated OFF and Dual DVR unavailable. FPGA `0x84` live-display effect and dual 720p90 encoder throughput remain unverified.
