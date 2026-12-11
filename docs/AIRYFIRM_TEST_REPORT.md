# AIRYFIRM test report

Revision: `airyfirm/dual-dvr` based on `3f0461f4f204e392667feff9561f7b26d7b665da`. No device tests, firmware flashes or real SD card operations occurred.

| Check | Status | Evidence |
| --- | --- | --- |
| Tag and branch | PASS | `git cat-file -p ripples-v1.2.2`; `git rev-parse ripples-v1.2.2^{}`; branch `airyfirm/dual-dvr` |
| Patch whitespace | PASS | `git diff --check`, exit 0; `build-logs/host-checks.txt` |
| Setup script syntax | PASS | Git Bash `bash -n setup.sh`, exit 0; `build-logs/host-checks.txt` |
| C naming unit source | BLOCKED | `cc` absent, exit 127; `build-logs/host-checks.txt` |
| Upstream baseline BoxPro build | BLOCKED | CMake, make and pinned ARM toolchain absent; prerequisite inventory in `build-logs/boxpro-attempt.txt` |
| AIRYFIRM BoxPro configure/build | BLOCKED | `cmake -S . -B build_boxpro -DHDZ_BOXPRO=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=toolchain/share/buildroot/toolchainfile.cmake` cannot execute: CMake absent |
| BoxPro emulator UI/persistence | NOT TESTED | Host compiler, CMake and SDL2 setup unavailable |
| Naming, collision, RTC, rollover, preview, rolling | NOT TESTED | C test covers only stem transformation and cannot execute; session reservation and pair-aware management have not been implemented |
| Independent OSD/clean TS, PTS, fault injection | BLOCKED | Hardware path unverified; no dual muxer implementation |
| 540p90 hardware operation and live OSD | NOT TESTED | Separate bench authorization required |

No `.bin` or SHA-256 for a firmware artifact exists. `build-logs/boxpro-attempt.txt` is the exact attempt log. The firmware output is **EXPERIMENTAL / NOT DEVICE-VALIDATED** if built in a future environment; no output is present here.

## Reproduction on a prepared Linux host

Use the exact pinned tag and branch. Provide the Bootlin `armv7-eabihf--musl--stable-2018.02-2` toolchain requested by upstream `setup.sh`, plus CMake, make and build prerequisites. Review `setup.sh` first: it removes `build_*` directories. In a disposable checkout run `./setup.sh <toolchain-archive>`, then `cmake -S . -B build_boxpro -DHDZ_BOXPRO=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=toolchain/share/buildroot/toolchainfile.cmake`, then `cmake --build build_boxpro --clean-first --parallel`. Preserve complete stdout/stderr, `git rev-parse HEAD`, compiler `--version`, produced filenames and `sha256sum build_boxpro/out/*`. A build alone is never permission to flash.
