# AIRYFIRM V0.3: BoxPro FPGA OSD evidence

Status: **UNVERIFIED on hardware**. This is source and SDK inspection, not proof that the live FPV OSD survives a clean recording. Default `AIRYFIRM_ENABLE_NO_OSD=OFF`; Dual DVR is unavailable.

## Register and call sites

`src/driver/i2c.h` maps `ADDR_FPGA` to `0x64` and `I2C_Write` to `i2c_write(2,...)`. `src/driver/i2c.c` opens `/dev/i2c-2` and sends two bytes `[register,value]` via `I2C_RDWR`. In `hardware-boxpro.c`, `Display_Osd(true)` writes `(0x64,0x84,0x11)` and `Display_Osd(false)` writes `(0x64,0x84,0x01)`; V0.3 routes that same tuple through a mockable helper. Bit 0 remains set; bit 4 changes. No FPGA register map in the repository establishes what either bit controls. The low-level `iic_write()` maps an ioctl failure to return 0, and `Display_Osd()` returns void; successful hardware application cannot currently be inferred from its return value or readback alone.

BoxPro register `0x84` writers: `hardware-boxpro.c` source initialization at lines 594 and 640 writes `0x11`; `Display_Osd()` writes either value. `Display_Osd()` callers: `hardware-boxpro.c` HDMI source entry, `app_state.c` state transitions, and `dvr.c` record start, normal stop and status-error stop. Other goggles have their own register writes and are outside this BoxPro change. `Display_Osd_Readback()` reads `0x84`, but the read path returns zero on I2C failure, so it is diagnostic only.

`Display_VO_SWITCH()` writes FPGA register `0x20` and controls the display source. The video clock helpers `vdpo_sync_ctrl_set()` and `csic_pclk_*()` configure SoC display and capture timing. None of these calls proves where register `0x84` is applied relative to the live-display split and VI capture. Consequently **disabling recorded OSD may also affect live FPV OSD**. The source does not prove otherwise.

## Recording path

`page_record.c` chooses AIRYFIRM mode; `settings.c` loads it only when the compile gate, BoxPro target and TS format permit. `dvr_cmd()` refuses unavailable modes, updates `record.conf` with `airyfirm_mode`, retains the existing bitrate, frame-rate, codec and resolution setup, then calls the existing `REC_START` script. The record daemon parses the mode in `confparser.c`, uses its existing single `vi2venc.c` VI-to-VENC pipeline, and `main.c` derives the `_no_osd.ts` and matching JPG paths. Normal stop calls `REC_STOP`; the new lifecycle helper restores the legacy Record OSD value once. `dvr_update_status()` uses the same cleanup when recording status fails. No second encoder is created by No OSD.

The original `Record OSD` setting is a global setting read during source and application state changes and at record start. Thus the proven source path establishes the *write sequence*, not display/capture isolation. Initialization and rotation failures inside the separate record process can be detected by its status file later; the app cannot atomically roll back a hardware write on every daemon failure. This is another reason to keep No OSD disabled.

## Dual DVR SDK limits

`lib/softwinner/include/middleware/include/utils/plat_defines.h` declares `VENC_MAX_CHN_NUM=16`, `VIU_MAX_DEV_NUM=1`, `VIU_MAX_CHN_NUM_PER_DEV=1`, and virtual channels. `vi2venc.c` creates a VI Vipp/virtual channel, creates a VENC channel, then binds VI to VENC. The bundled headers expose RGN and region-to-VENC APIs. These are API capacities, not proof of two independent pre/post FPGA OSD feeds or two concurrent 1280x720 90 FPS encoders. No measured memory, SD throughput, thermal or frame-loss budget is available. Native simultaneous Dual DVR remains **BLOCKED**. A software OSD replay/compositing workflow could be researched separately, but it would not be native independent capture.

Hardware evidence still required: FPGA register documentation or a controlled bench trace of both live-display and captured VI pixels for `0x11` and `0x01`; then independent VI/overlay routing, SDK linkage, sustained 90 FPS and memory/SD measurements. No physical device was touched in V0.3.
