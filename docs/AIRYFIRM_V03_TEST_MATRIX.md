# AIRYFIRM V0.3 validation matrix

| Check | Status | Evidence / exact limit |
| --- | --- | --- |
| Existing branch, upstream tag, preserved history | PASS | `airyfirm/dual-dvr` at `15e2389` before V0.3; upstream peeled commit `3f0461f4...`; `docs/build-logs/v0.3/environment.txt` |
| Mock FPGA write tuple `0x64:0x84=0x11/0x01` | PASS | Native `test_fpga` compiled and ran; `host-unit-tests.txt` |
| Mock clean-session start, duplicate start/stop, status-error restoration | PASS | Native `test_lifecycle` compiled and ran; `host-unit-tests.txt` |
| Clean TS/JPG suffix, reverse pairing, overflow/collision source tests | PASS | Native `test_paths` compiled and ran; `host-unit-tests.txt` and V0.2 test source |
| Rolling clean clip candidate and synthetic cleanup | PASS | Native `test_rolling` compiled and ran with existing Windows compatibility headers; `host-unit-tests.txt`. Initial compile without that header failed. |
| Git patch and shell syntax | PASS | `diff-check.txt`, `bash-syntax.txt` |
| Existing full C suite and Python safety suite | BLOCKED | Linux host compiler and POSIX development environment absent; previous exact attempts in `docs/build-logs/v0.2/` |
| Clean upstream BoxPro firmware build | BLOCKED | No local Linux distro/container, CMake, make or pinned ARM toolchain; `baseline-boxpro.txt` |
| AIRYFIRM BoxPro firmware build | BLOCKED | Same prerequisites; `airyfirm-boxpro.txt` |
| BoxPro emulator build and run | BLOCKED | No local CMake, make, Linux SDL/Xvfb stack; `emulator-boxpro.txt` |
| Manual Linux CI workflow | UNVERIFIED | Workflow source added, not pushed or dispatched; no CI run or artifact |
| Live FPV OSD remains during No OSD recording | UNVERIFIED | FPGA `0x84` register semantics and pre/post-display split undocumented; `AIRYFIRM_FPGA_OSD_V03.md` |
| Segment rotation, disk full, playback, favorites, deletion on device | UNVERIFIED | Source tests only; no emulator/device execution |
| Dual DVR independent paths and two 720p90 encoders | BLOCKED | SDK API counts/RGN symbols do not prove independent pixels or sustained throughput |
| Physical goggles, VTX, airborne test | BLOCKED | Explicitly excluded; none performed |

No firmware `.bin` exists. No checksum is claimed for firmware. `AIRYFIRM_ENABLE_NO_OSD=OFF` and Dual DVR remains unavailable. A successful future CI build would not change the hardware statuses above.
