# AIRYFIRM

[![Host tests](https://github.com/Onyx330/airyfirm/actions/workflows/host_tests.yml/badge.svg?branch=main)](https://github.com/Onyx330/airyfirm/actions/workflows/host_tests.yml)
[![Emulator](https://github.com/Onyx330/airyfirm/actions/workflows/build_emulator.yml/badge.svg?branch=main)](https://github.com/Onyx330/airyfirm/actions/workflows/build_emulator.yml)

Experimental custom firmware and HUD for the **HDZero BoxPro** FPV goggle, built on top of
[ripples' custom HDZero goggle firmware](https://github.com/LVTY-AI/hdzero-goggle) 1.2.2, which is
itself based on the official [HDZero Goggle firmware](https://github.com/hd-zero/hdzero-goggle).

> [!WARNING]
> **Experimental. Not flight-validated.**
> AIRYFIRM has been tested with host unit tests, a desktop emulator and ARM cross-builds. It has never
> been verified on a physical BoxPro or in flight. A passing build or test is not evidence that it is
> safe to flash or fly. This project does not release firmware images.

![Canopy HUD on the 4:3 picture area](docs/images/canopy-4x3.png)

*Desktop emulator with synthetic flight-controller data. Not a recording from a goggle.*

## Engineering highlights

- **Reading flight data from what is already there.** The goggle receives Betaflight's OSD as character
  cells, not telemetry. AIRYFIRM parses those cells back into values, rejects ambiguous readings, and
  drops anything older than 1.5 seconds.
- **Safety over appearance.** The HUD hides only the telemetry it replaces. Any text it does not
  recognise stays on screen. This is tested against all warnings and arming-disabled reasons of
  Betaflight 4.5.3, plus 200,000 random words.
- **Performance measured on ARM code.** Counting ARM instructions under `qemu-arm` showed 35% of a HUD
  refresh going to software division. Replacing it, with byte-identical output, cut an in-flight refresh
  from 31.7M to 9.9M instructions. On-device timing is still unmeasured.
- **No invented numbers.** Received bitrate has no accessible counter, so the HUD shows `Mbps N/A`
  instead of a plausible constant.
- **Testing without hardware.** Unit tests, sanitizer builds, stateful fuzzing that simulates torn frames
  and flight-controller reboots, and scripted emulator scenarios.

## Features

### Canopy HUD (V4)

A perspective HUD with two "wings" in the lower corners, ported from the Canopy of
[fpvOS / kestrel-gnd](https://github.com/gehee/kestrel-gnd) and drawn in software.

- **Aircraft wing:** cell or pack voltage, current, cell and sag bars, flight mode, goggle temperature and
  input voltage, recording state, warnings.
- **Link wing:** flight time, consumed mAh, RC link quality, DLQ (receiver) or VLQ bar, tuned channel, VTX
  power label and temperature level, video mode. Made for whoops without GPS: no speed, no distance.
- **Flight data without an extra link:** values are read from the Betaflight OSD glyphs the goggle
  already receives (formats of Betaflight 4.5.3). Ambiguous readings are rejected, not guessed.
- **Full mode** blanks the Betaflight telemetry the HUD replaces. Text messages (warnings, arming
  disabled reasons, unknown words) stay visible in Betaflight's own glyphs, as do the stick menu and
  post-flight statistics.
- **Two choices, nothing in between:** `OSD > OSD View` is `Normal` (the goggle's own OSD and all of
  Betaflight's) or `Full Canopy`. The wings slide in and out; the video is not touched by it.
- **4:3 layout by default**, with 16:9 as an option. This moves the HUD only; it does not change the
  picture or the OSD mode.

Every number on the HUD is received or read from the flight controller. What has no reading is not
drawn; the live bitrate and the latency cannot be measured on this hardware. There are no estimates.

### Diagnostics (V3)

An opt-in panel in one of the picture's four corners, with seven pages: Overview, RF, Video, Link, System,
Power, Debug. `OSD > Diagnostics Pages` turns the pages with the dial. The recorder is not part of it.

- VLQ, and DLQ for each of the two receivers
- Raw RSSI codes for all four antennas (R0 and R1, two each); these are not dBm
- Lowest DLQ and VLQ of the last 10 s, each receiver's "video OK" bit
- Latency lock, OSD packet rate, goggle temperature, input voltage, CPU load and available RAM
- Values that are missing or stale are shown as `N/A` or `STALE`

### Interface

- OSD profiles: Freestyle, Race, Clean, Custom
- Six menu themes: Purple, Blue, Black, White, Red, Gray
- Several memory-safety and layout fixes to the base firmware, with regression tests

## Screenshots

All images are from the emulator, with synthetic data.

| Canopy, 16:9 | ESC warning: Betaflight's text stays | Betaflight stick menu stays |
|---|---|---|
| ![16:9](docs/images/canopy-16x9.png) | ![ESC warning](docs/images/esc-warning.png) | ![Menu](docs/images/betaflight-menu.png) |

## Hardware support

| Hardware | Status |
|---|---|
| HDZero BoxPro | Development target. Cross-builds; **untested on the device** |
| HDZero Goggle, Goggle 2 | Inherited from upstream. Cross-builds, but AIRYFIRM features are not tested for them |
| Other goggles | Not supported |

Canopy flight data needs Betaflight. With other flight controllers (for example INAV) their own OSD is
left untouched.

## Versions

AIRYFIRM versions are development milestones, not releases.

| Milestone | Content |
|---|---|
| V0.2 – V0.4 | Recording-mode groundwork (disabled), documentation, CI preparation |
| V0.5 | First complete BoxPro cross-build |
| V0.6, V0.6.1 | OSD profiles, themes, Live Diagnostics; bounds and undefined-behaviour fixes |
| V3 | Tabbed diagnostics and widget editor |
| V4 (current) | Canopy HUD, Betaflight OSD reader, stability and performance work, 4:3 default |

The base version in [`VERSION`](VERSION) is upstream's `1.2.2-ripples`.
See the [changelog](docs/AIRYFIRM_CHANGELOG.md) (covers the versions up to V0.6) and `docs/` for
engineering notes, most of which are in Turkish.

## Building

The firmware is built from source; no images are published. Verified on Ubuntu 22.04 for the BoxPro
target. Building the firmware on Windows is not supported.

```bash
sudo apt install build-essential cmake python3 wget bzip2
git clone https://github.com/Onyx330/airyfirm.git
cd airyfirm
./setup.sh                 # downloads the Bootlin ARM toolchain; recreates build_* directories
cd build_boxpro
make -j"$(nproc)"          # output in build_boxpro/out/
```

**Flashing is not recommended.** There is no tested release. Anyone who experiments does so at their own
risk and should have the official firmware and a recovery method ready first.

### Tests and emulator

```bash
make -C test/airyfirm_ui run                                    # HUD, OSD reader, profiles, diagnostics
for t in test/safety/test_*.py; do python3 "$t" || break; done  # memory-safety and layout regressions
```

The real interface code also runs on a desktop with SDL2: see [docs/emulator.md](docs/emulator.md).

### Continuous integration

| Workflow | Trigger | What it does |
|---|---|---|
| Host tests | Every push and pull request | Unit and safety tests; HUD tests and fuzzing with ASan and UBSan |
| Build Emulator | Every push and pull request | Builds the desktop emulator for Linux, Windows and macOS, and checks that the Goggle and BoxPro menus are drawn |
| Firmware build (BoxPro, Goggle, Goggle 2) | Manual only | Proves that the ARM firmware builds and records its SHA-256; does not upload the image |
| AIRYFIRM BoxPro validation | Manual only | Compares the build with upstream 1.2.2 and stores logs and hashes |

No workflow creates a release or uploads a firmware image.

## Known limitations

- **No physical BoxPro or flight test** of any AIRYFIRM version. Performance on the device is unmeasured.
- **No live received bitrate.** No accessible counter was found, so the HUD shows `Mbps N/A`
  ([research notes](docs/AIRYFIRM_V4_PHASE5_RX_MBPS_TR.md)).
- **`No OSD` and `Dual DVR` recording are not available.** They appear in the menu but cannot start.
- The VTX repeats the last OSD after a flight controller goes silent. The HUD treats a screen unchanged
  for 5 seconds as possibly dead and brings the Betaflight OSD back, which can also happen on the bench.
- The effect of the Canopy on DVR recordings has only been reviewed in code.
- Only Betaflight 4.5.3 OSD formats were used as the reference.

## Status

Active experimental project by [Onyx330](https://github.com/Onyx330), and **not flight-validated**. The
next step is supervised bench validation on a real BoxPro. Much of the code was written with AI coding
assistants; the commit history records this.

## Credits and licensing

- [HDZero Goggle firmware](https://github.com/hd-zero/hdzero-goggle) and
  [ripples' fork](https://github.com/LVTY-AI/hdzero-goggle): the base of this project. The upstream
  MIT notice is in [`LICENSE`](LICENSE), and the original README is kept as
  [docs/UPSTREAM_README.md](docs/UPSTREAM_README.md).
- [kestrel-gnd / fpvOS](https://github.com/gehee/kestrel-gnd): the Canopy HUD. The ported files are
  **GPL-3.0-only**.
- [Chakra Petch](https://github.com/m4rc1e/Chakra-Petch): HUD font, SIL OFL 1.1.

A firmware image that contains the Canopy is a combined work and may only be distributed under GPL-3.0
terms, with its source. File-level details are in
[docs/licenses/CANOPY_THIRD_PARTY.md](docs/licenses/CANOPY_THIRD_PARTY.md). Bundled vendor SDK files,
firmware blobs and fonts remain under their owners' terms.

AIRYFIRM is not affiliated with or endorsed by HDZero, Divimath, Betaflight or fpvOS.
