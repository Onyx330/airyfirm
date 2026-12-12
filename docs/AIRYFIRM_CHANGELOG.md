# AIRYFIRM changelog vs Ripples 1.2.2

- Added a three-choice AIRYFIRM Recording Mode row. `No OSD` and `Dual DVR` are explicitly unavailable in this source revision; selection returns to `With OSD`.
- Added an inert, default `With OSD` settings field and start guard so manually inserted unsupported settings cannot start recording. Legacy `record.osd` retains its existing behavior.
- Added bounded `_no_osd.ts` stem conversion and reverse pairing helpers plus a C test source. These helpers produce names only; no second stream is claimed.
- Added architecture, limitations, test and recovery review documents. No device flashing or hardware modifications.

## V0.2 source changes

- Added a default-off BoxPro-only CMake gate for the native single-encoder No OSD path. The prior commit and default recording behavior are preserved.
- Passed the selected mode to the existing record daemon and reused the legacy FPGA Record OSD branch. Clean TS/JPG files derive from the original stem; clean TS collision is rejected with `O_EXCL`.
- Added clean segment rollover failure handling and clean filename recognition to rolling reclamation. Added synthetic-directory C tests for suffix and deletion decisions.
- Inspected the bundled SDK binary's ARM ELF symbols and recorded build and test environment limits in V0.2 logs.

## V0.5 — first real BoxPro build

- Built pristine Ripples 1.2.2 and AIRYFIRM with the exact Bootlin GCC 6.4 musl toolchain inside a local portable QEMU (TCG) Ubuntu 22.04 VM. No WSL, no reboot, no push.
- Fixed the V0.4 compile failure (`page_record.c` used `LOGI` without `log/log.h`).
- Repaired `test/video` (link `airyfirm_fpga_osd.c`) and `test/record` (upstream `CAM_MODE` macro change); added a mutation-checked test that Dual DVR and gated No OSD never start recording.
- Output: `F:\AIRYFIRM\output\HDZERO_BOXPRO-77-211-1.2.2-ripples-08709a9.bin` (SHA-256 `b0d21ec8…242c`). Experimental, hardware-unverified. See `docs/AIRYFIRM_V05_RAPOR.md`.
