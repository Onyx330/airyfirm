# Dual DVR source-level follow-up

The bundled Softwinner SDK declares `VENC_MAX_CHN_NUM=16`, `VIU_MAX_DEV_NUM=1`, `VIU_MAX_CHN_NUM_PER_DEV=1`, virtual VI channels and RGN APIs. `src/record/vi2venc.c` creates a VI Vipp and virtual channel, creates a VENC channel, and binds the two. The bundled `.so` files and headers are the SDK used by the CI build; their hashes are captured in that job. These declarations do not establish concurrent 720p90 throughput or a clean and OSD VI tap.

For 1280x720 at 90 FPS, one 8-bit 4:2:0 uncompressed feed is at least 124,416,000 bytes/s (1280 × 720 × 1.5 × 90); two independent feeds are at least 248,832,000 bytes/s before extra memory copies, OSD, encoding and file-system traffic. This is a lower-bound calculation, not measured BoxPro bandwidth. Frame timestamps, encoder buffering, heat and SD write rate remain unmeasured.

`Display_Osd()` changes the global BoxPro FPGA register `0x84` between `0x11` and `0x01`; the repository has no register map proving where that overlay enters the display and capture branches. RGN support would matter only if the capture is clean before FPGA OSD and the SDK can overlay one encoder independently. Neither fact is established. Dual DVR remains disabled; no second VENC or live-display routing change was introduced.
