# AIRYFIRM limitations

`With OSD` is the upstream recorder path and retains the independent legacy `Record OSD` setting. `No OSD` and `Dual DVR` appear as requested choices but are unavailable and cannot start. `AIRYFIRM_ENABLE_DUAL_DVR` defaults to `0`; it is not wired to an unsafe implementation. No clean or dual TS is produced.

The key blocker is the lack of evidence for two *different* VI inputs, one retaining OSD and one clean, while the live display retains OSD. `Display_Osd()` is a global FPGA write. The bundled RGN declaration does not establish that this BoxPro SDK binary supports a channel specific overlay at 540p90. `vvLive` is an on-demand network stream, not a paired disk recorder. No FPGA register, receiver, fan, RF, audio, bitrate or frame-rate code was changed.

Future implementation requires a confirmed pre-OSD VI tap or supported channel-specific overlay, exact SDK linkage and buffer rules, encoder/memory/SD throughput measurements, independent TS decode and synchronization, paired atomic reservation and cleanup, rolling/playback/thumbnail transaction support, and supervised bench validation. Only then should either mode be enabled. Existing owner firmware and VTX remain untouched.
