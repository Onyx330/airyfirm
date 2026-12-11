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
