# AIRYFIRM changelog vs Ripples 1.2.2

## V4 Stable (HDZero BoxPro)

Tag `airyfirm-v4-stable`, commit `42760ca`. The first published firmware, tested on a physical BoxPro.

- Canopy HUD: two perspective wings ported from kestrel-gnd / fpvOS, fed by readings from the Betaflight OSD.
- `OSD View`: `Normal` or `Full Canopy`; wings slide in and out. `Canopy Ratio`: 4:3 or 16:9. Canopy boot screen.
- Diagnostics V3: seven pages in any of four corners. Recorder readings and the layout editor were removed.
- Speed and home distance were removed from Canopy; flight time and used mAh took their place.
- Fixed in the base firmware: OSD packets writing past the OSD grid, a deadlock when recording starts during a camera
  mode change, a 2 s overlay freeze on the record button, and an LVGL dropdown that kept using freed options (Clock page).
- Known: recorded DLQ values stay at zero, and the Betaflight craft name stays visible in Full Canopy. See the
  [README](../README.md#real-limitations) for all limitations.

## First source revision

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

## V0.6 — native UI extensions (emulator-verified, hardware-unverified)

- Original Ripples main menu kept identical (structural test against `3f0461f`); no new top-level menu.
- OSD submenu: AIRY Profiles (Freestyle/Race/Clean/Custom), Edit Custom Profile (original element editor), Live Diagnostics (Off/On), Diagnostics Detail (Compact/Standard/Advanced), Diagnostics Position (four corners).
- Image Setting (page + overlay): AIRY Theme (Purple, Blue, Black, White, Red, Gray) and Restore Default Theme; live switch without reflashing, persisted in `[airy]`.
- Profiles change goggle-native OSD visibility only; critical warnings never hidden; Custom = original element settings.
- Live Diagnostics: default Off, no sampling while Off, honest values (levels, raw RSSI, N/A), 4:3/16:9-aware placement on the goggle OSD layer.
- Dual DVR still disabled; SDK research recorded in `docs/AIRYFIRM_V06_DUAL_DVR_RESEARCH.md`.
- New host tests in `test/airyfirm_ui`. Report: `docs/AIRYFIRM_V06_RAPOR.md`.
