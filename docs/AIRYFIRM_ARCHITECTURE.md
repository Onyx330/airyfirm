# AIRYFIRM architecture (unofficial, experimental)

Pinned upstream: annotated `ripples-v1.2.2` tag object `ed73f71b334ed3165702252770de0b7e0bb494e9`, peeled commit `3f0461f4f204e392667feff9561f7b26d7b665da`. Upstream MIT license remains in `LICENSE`.

## Evidence

| Source | Symbol / observation | Implication | Uncertainty |
| --- | --- | --- | --- |
| `src/driver/hardware-boxpro.c` | `Display_Osd` writes FPGA register `0x84` as `0x11` or `0x01`; source entry calls it | Bit 0 remains set while bit 4 changes, consistent with separate record OSD routing; the register still has no channel argument | Bit meanings and exact FPGA compositor placement are undocumented |
| `src/core/dvr.c` | `dvr_cmd` reasserts `Display_Osd(g_setting.record.osd)` at recording start | The legacy Record OSD choice affects the shared FPGA path; changing it for a clean recording risks live OSD | Frame capture tap location needs hardware trace |
| `src/core/msp_displayport.c`, `src/core/osd.c` | MSP displayport data reaches OSD rendering; `osd.c` also drives an FPGA recording indicator at `0x8d` | The desired overlay includes more than an encoder flag | Exact pixel/alpha/timing path to VI is unverified |
| `src/record/main.c` | `record_start` prepares one `vv` VI/VENC and one `FFPack_t`; `record_pack` rotates it; `vvLive` serves streaming | Existing `vvLive` is not a second DVR output | Simultaneous 90 FPS channel capacity unknown |
| `src/record/vi2venc.c` | `AW_MPI_VI_CreateVirChn`, `AW_MPI_VENC_CreateChn`, `AW_MPI_SYS_Bind` | API shape allows multiple channels | Silicon throughput, fanout and buffer ownership unknown |
| `lib/softwinner/include/middleware/include/media/mpi_region.h` | `AW_MPI_RGN_AttachToChn` is declared | Region API exists in bundled headers | Binary linkage, BoxPro target support, per VENC effect and palette semantics unverified |
| `lib/softwinner/lib/libmedia_mpp.so` | V0.2 `readelf` finds global `AW_MPI_RGN_AttachToChn`, `AW_MPI_RGN_SetBitMap`, `AW_MPI_VENC_CreateChn` symbols in an ARM hard-float ELF | The bundled SDK binary includes these entry points | Capability, 90 FPS throughput and channel-specific OSD remain unverified |
| `src/record/record_definitions.h`, `src/record/main.c` | Number, date and ELRS names; one index shared with thumbnail | Future companion must derive from one base stem | Collision/atomic reservation not yet implemented |
| `src/record/rolling.c`, `src/ui/page_playback.c` | Reclaim and playback each operate on individual clips | Pair-aware retention and display are prerequisite for Dual | No safe pair transaction exists yet |

## Signal and resource bounds

Observed software route: receiver/FPGA output -> VI virtual channel -> VENC -> FFmpeg TS/MP4 muxer -> SD. OSD is controlled by a shared FPGA register before or alongside that route; whether VI can acquire a pre-OSD plane is unknown. This is a source-backed inference, not a measured electrical trace.

| Mode | Existing single target from `dvr_update_record_conf` | Estimated dual encoded write rate | Evidence level |
| --- | --- | --- | --- |
| HDZero 540p90 | 1280x720 encode, 90 FPS, H.264, 34 Mbit/s | 68 Mbit/s / 8.5 MB/s before audio and mux overhead | Source config + arithmetic; dual untested |
| HDZero 720p60 | 1280x720, 60 FPS, H.265, 24 Mbit/s | 48 Mbit/s / 6 MB/s before overhead | Source config + arithmetic; dual untested |
| HDZero 1080p30 input | 1920x1080, configured VENC 60 FPS, H.264, 34 Mbit/s | 68 Mbit/s / 8.5 MB/s before overhead | Source config; actual encoded timing unknown |

Rates vary with bitrate setting and VBR. These numbers do not establish SD or encoder headroom. `VENC_MAX_CHN_NUM=16` is a software constant, not proof of 16 real hardware engines. No BoxPro device was accessed.
