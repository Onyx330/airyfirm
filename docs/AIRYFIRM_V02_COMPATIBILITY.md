# AIRYFIRM V0.2 compatibility and risk

This is unofficial, experimental source based on Ripples 1.2.2. The existing working Ripples 2.0.0 installation was not accessed. No goggles, VTX, drone, SD card or receiver were operated.

## Native No OSD path

The implementation reuses the one existing recorder VI/VENC/muxer. On BoxPro, `Display_Osd()` writes `0x11` for the old Record OSD Yes path and `0x01` for No. Bit 0 remains set and bit 4 changes. Source therefore suggests a separate DVR overlay control, but the FPGA register semantics and live display effect remain unverified in hardware. No independent encoder is created for this mode.

When explicitly compiled with `-DAIRYFIRM_ENABLE_NO_OSD=ON` for BoxPro, the selected mode flows through `record.conf` to the recorder. It appends `_no_osd` to TS and JPG stems for number, date and ELRS schemes. It reserves a clean TS name with `O_EXCL`, rejects an existing name, uses the existing segment counter and stops on a failed clean segment instead of running with a null muxer. Playback and thumbnail lookup use the shared clean stem. Rolling recording recognizes clean clips and removes their matching JPG and star marker. The option is **OFF by default** because C execution and BoxPro emulator tests have not passed here; it is not a validated build option for device use.

`With OSD` follows the original path and preserves the legacy `Record OSD` preference. The new mode supports TS only. Frame rate, bitrate, codec, resolution, audio and capture channel selection are unchanged. Existing upstream issues outside this mode were not altered.

Remaining risks include the exact FPGA output routing, crash-interrupted TS files appearing in playback, the lack of an atomic preview publish on power loss, SD write latency, and unavailable emulator and hardware tests. A successful future build alone will not resolve these risks.

## Dual DVR

The bundled ARM hard-float `libmedia_mpp.so` exports `AW_MPI_RGN_AttachToChn`, `AW_MPI_RGN_SetBitMap`, and `AW_MPI_VENC_CreateChn`; see `build-logs/v0.2/sdk-symbols.txt` and its SHA-256. The SDK header sets `VENC_MAX_CHN_NUM=16`, `VIU_MAX_DEV_NUM=1`, `VIU_MAX_CHN_NUM_PER_DEV=1`, and `VIU_MAX_EXT_CHN_NUM=16`. These are software limits, not measured concurrent encoding capacity. The source has `vvLive` for network streaming, but no second paired TS muxer or verified pre-OSD VI tap. Two independent 1280×720/90 FPS outputs remain **BLOCKED**. A channel-specific RGN path or software compositor would need evidence of clean input, buffer ownership, performance, synchronized timestamps and no impact on live video. Offline post-processing could create a separate viewing copy later but would not satisfy native simultaneous Dual DVR.
