# AIRYFIRM changelog vs Ripples 1.2.2

- Added a three-choice AIRYFIRM Recording Mode row. `No OSD` and `Dual DVR` are explicitly unavailable in this source revision; selection returns to `With OSD`.
- Added an inert, default `With OSD` settings field and start guard so manually inserted unsupported settings cannot start recording. Legacy `record.osd` retains its existing behavior.
- Added bounded `_no_osd.ts` stem conversion and reverse pairing helpers plus a C test source. These helpers produce names only; no second stream is claimed.
- Added architecture, limitations, test and recovery review documents. No device flashing or hardware modifications.
