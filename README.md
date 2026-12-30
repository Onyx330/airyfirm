# AIRYFIRM

[![Host tests](https://github.com/Onyx330/airyfirm/actions/workflows/host_tests.yml/badge.svg?branch=main)](https://github.com/Onyx330/airyfirm/actions/workflows/host_tests.yml)
[![Emulator](https://github.com/Onyx330/airyfirm/actions/workflows/build_emulator.yml/badge.svg?branch=main)](https://github.com/Onyx330/airyfirm/actions/workflows/build_emulator.yml)

Custom firmware for the HDZero BoxPro, with a perspective HUD, seven pages of diagnostics and a firm policy
against making numbers up.

**AIRYFIRM V4 Stable is built and hardware-tested for the HDZero BoxPro.** Yes, actual goggles. The emulator has
had enough attention.

It stands on [Ripples' HDZero firmware](https://github.com/LVTY-AI/hdzero-goggle) 1.2.2, which stands on the official
[HDZero Goggle firmware](https://github.com/hd-zero/hdzero-goggle). The HUD is ported from
[fpvOS](https://github.com/gehee/fpvOS). It's giants all the way down.

![The two Canopy wings on a 4:3 picture](docs/images/canopy-4x3.png)

*Canopy in the desktop emulator, with synthetic flight data. The grey is where your bad decisions go.*

## Download

| | |
|---|---|
| **Release** | [AIRYFIRM V4 Stable](https://github.com/Onyx330/airyfirm/releases/tag/airyfirm-v4-stable) |
| **Device** | HDZero BoxPro, and only the HDZero BoxPro |
| **Firmware** | [`HDZERO_BOXPRO-77-211-1.2.2-ripples-42760cadf.bin`](https://github.com/Onyx330/airyfirm/releases/download/airyfirm-v4-stable/HDZERO_BOXPRO-77-211-1.2.2-ripples-42760cadf.bin) |
| **SHA-256** | `fd12a74baf0b9247f04553f1d3ba97caea7edaf1bacacb03ac3e7c8337ccbb61` |
| **Instructions** | [Install, verify and roll back](docs/INSTALL.md) |

Check the hash before flashing. It takes ten seconds, which is less time than explaining to your friends why your
goggles are now a hat.

## What you get

- **Canopy**, a HUD that sits in the lower corners and leaves the middle of the picture to the gap you are about
  to miss.
- **Diagnostics V3**, seven pages. Six felt like we were hiding something.
- **OSD profiles:** Freestyle, Race, Clean and Custom.
- **Six menu themes:** Purple, Blue, Black, White, Red and Gray. None of them makes you faster, not
  even Red.
- **Fixes to the base firmware**, with regression tests: out-of-bounds OSD writes, a recording deadlock, an LVGL
  dropdown that kept reading memory it had already given back, and friends.

## Canopy

Two wings, drawn in perspective, in software, on a goggle that never asked for this.

| Left wing: the aircraft | Right wing: the link |
|---|---|
| Cell voltage and current | Flight time and consumed mAh |
| Cell and sag bars | RC link quality |
| Flight mode, and pack voltage on multi-cell packs | A DLQ or VLQ bar ([DLQ needs a fix](#real-limitations)) |
| Goggle temperature and input voltage | Channel, VTX power label and temperature level |
| Recording state and warnings | Video mode |

There is no speed and no distance to home. Canopy is laid out for whoops without GPS, and your 65 mm does not need
satellites to know it is behind the sofa.

**Where the numbers come from.** The goggle does not receive telemetry. It receives Betaflight's OSD as a grid of
characters, so AIRYFIRM reads the screen, much like you do, except it doesn't blink. Ambiguous readings are rejected
and anything older than 1.5 seconds is dropped. If an element is off in the Betaflight OSD, Canopy cannot show it.

**What it hides.** Betaflight's numbers and symbols, the flight mode and the VTX element. That includes a few readings
Canopy has no place for, such as G-force. Warnings, arming-disabled reasons, the stick menu, post-flight statistics and
any text it does not recognise stay on screen in Betaflight's own font. This is tested against
every warning and arming-disabled reason in Betaflight 4.5.3, plus 200,000 random words, several of which would make
decent pilot names.

`OSD > OSD View` has two settings, `Normal` and `Full Canopy`. `Canopy Ratio` places the wings for a 4:3 or 16:9
picture; it does not alter the video.

![The two Canopy wings on a 16:9 picture](docs/images/canopy-16x9.png)

The boot screen (`OSD > Canopy Boot`) may tell you "I BELIEVE IN YOU" while you wait for video. It has not seen you
fly.

## Diagnostics V3

An opt-in panel for people who see a perfectly good picture and ask "but *why* is it good?"

| Page | What it answers |
|---|---|
| Overview | Is everything fine? |
| RF | Raw RSSI codes for four antennas, each receiver's "video OK" bit, and a DLQ field per receiver ([needs a fix](#real-limitations)) |
| Video | Reported camera mode, OSD output FPS, latency lock |
| Link | VLQ and its lowest value in the last 10 seconds, OSD packet rate, rejects and lock losses |
| System | CPU load and available RAM |
| Power | Temperatures, input voltage and the fan command |
| Debug | For when the other six have raised more questions |

Put it in any of the four corners with `Diag Position`, choose `Compact`, `Standard` or `Advanced`, and turn the pages
with the dial under `OSD > Diagnostics Pages`. The panel moves or shortens itself to stay off the wings and
Betaflight's text. It has better spatial awareness than most of us on lap one.

A missing value says `N/A` and an old one says `STALE`. Raw RSSI codes are labelled raw because they are not dBm, and
dressing them up as dBm would be fraud with extra steps.

![The diagnostics panel in each of the four corners](docs/images/diagnostics-corners.png)

*Emulator again. It has no sensors, hence all the `N/A`. We could have faked them, but see above.*

## On real hardware

Observed on a physical HDZero BoxPro, in the V4 RC1 test (the exact file now published as V4 Stable) and in the
recording behind the demo clips:

| Check | Observation |
|---|---|
| OSD output rate in 540p90 | About 89–91 FPS |
| CPU load | Briefly about 55.5% while the video view started; about 36–40% in the flight frames we inspected |
| Canopy boot screen | Worked |
| Interface | Worked on the device |
| FPS readout with a weak RF signal | Stayed steady |

These are observations from two sessions, not a promise about every goggle, room and concrete wall. Also, the
FPS readout counts frames leaving the goggle's display output, not frames arriving from the camera. Steady means
the goggle kept up. It does not mean you can fly behind the car park.

## Hardware Compatibility

| Hardware | Status |
|---|---|
| **HDZero BoxPro** | **Supported, hardware-tested** |
| HDZero Goggle 1 | Not tested, compatibility unknown |
| HDZero Goggle 2 | Not tested, compatibility unknown |

There is no AIRYFIRM release for Goggle 1 or Goggle 2, and the BoxPro file is not a creative substitute. The source
still has the build targets inherited from upstream, so if you own one and enjoy long evenings:
[fork it](https://github.com/Onyx330/airyfirm/fork), port it, test it on the real thing and open a pull request.
Logs and photos are welcome. "Works, I think" is a start, but only a start.

Canopy's flight data needs Betaflight; 4.5.3 is the reference. Other flight controllers, such as INAV, keep their own
OSD untouched.

## Install and roll back

The short version: verify the hash, put the `.bin` in the root of the SD card, open **Firmware** in the main menu,
update, and leave the power alone until it is done.

The proper version, including how to return to Ripples or official firmware, is in
**[docs/INSTALL.md](docs/INSTALL.md)**. Read the way out before you go in. This also applies to abandoned buildings.

## Demo

Real output from an HDZero BoxPro. The emulator was not involved, and it is taking the news well.

![Canopy HUD during a night flight](docs/demo/03-canopy-flight.gif)

*Canopy in flight. The numbers stay in the corners. The pilot's decisions remain in full view.*

![Turning through the seven diagnostics pages](docs/demo/06-diagnostics-pages.gif)

*Diagnostics V3: all seven pages, one dial.*

![Canopy boot screen: YOU ARE THE BIRD](docs/demo/01-boot-screen.gif)

*The boot screen, handling morale.*

![Canopy wings appearing on a black screen](docs/demo/02-canopy-wings-in.gif)

*The wings arriving before the video does. Punctual, if nothing else.*

<!-- Showcase video: add the link here once it is published. -->

## Under the hood

- **It had to be cheap.** Counting ARM instructions under `qemu-arm` showed that 35% of a HUD refresh was software
  division. Replacing it, with byte-identical output, took an in-flight refresh from 31.7M to 9.9M instructions.
  The other 21.8M have not been missed.
- **It had to survive nonsense.** The OSD reader is fuzzed with torn frames and flight controllers that reboot
  mid-sentence, under ASan and UBSan. Radio links have no manners.
- **It had to be testable without a crash.** The real interface code runs on a desktop through SDL2, so many bugs
  met their end without a propeller being involved.

Start with the [architecture notes](docs/AIRYFIRM_ARCHITECTURE.md), the [emulator guide](docs/emulator.md) and the
[changelog](docs/AIRYFIRM_CHANGELOG.md). The rest of [`docs/`](docs) holds the engineering notes, mostly in
Turkish and written at the time, so older ones describe older versions.

| Milestone | Content |
|---|---|
| V0.2 – V0.4 | Recording-mode groundwork (disabled), documentation, CI preparation |
| V0.5 | First complete BoxPro cross-build |
| V0.6, V0.6.1 | OSD profiles, themes, Live Diagnostics; bounds and undefined-behaviour fixes |
| V3 | Tabbed diagnostics |
| **V4 Stable** | Canopy, the Betaflight OSD reader, four-corner diagnostics, fixes from testing on a BoxPro |

[`VERSION`](VERSION) and the goggle's Firmware page show upstream's `1.2.2-ripples`, because that is the base.

### Build it yourself

Verified on Ubuntu 22.04 for the BoxPro target. Building the firmware on Windows is not supported, and Windows
will not apologise.

```bash
sudo apt install build-essential cmake python3 wget bzip2
git clone https://github.com/Onyx330/airyfirm.git
cd airyfirm
./setup.sh                 # downloads the Bootlin ARM toolchain; recreates build_* directories
cd build_boxpro
make -j"$(nproc)"          # output in build_boxpro/out/
```

### Tests

```bash
make -C test/airyfirm_ui run                                    # HUD, OSD reader, profiles, diagnostics
for t in test/safety/test_*.py; do python3 "$t" || break; done  # memory-safety and layout regressions
```

| Workflow | Trigger | What it does |
|---|---|---|
| Host tests | Every push and pull request | Unit and safety tests; HUD tests and fuzzing with ASan and UBSan |
| Build Emulator | Every push and pull request | Builds the emulator for Linux, Windows and macOS, and checks that the Goggle and BoxPro menus are drawn |
| Firmware build (BoxPro, Goggle, Goggle 2) | Manual | Checks that the ARM firmware compiles and records its SHA-256 |
| AIRYFIRM BoxPro validation | Manual | Compares the build with upstream 1.2.2 and stores logs and hashes |

CI does not publish firmware. A compiling Goggle 1 or Goggle 2 build proves only that a compiler was happy.

## Real limitations

- **No live received bitrate and no latency in milliseconds.** The hardware exposes no counter or camera timestamp we
  can read, so both say `N/A` ([research notes](docs/AIRYFIRM_V4_PHASE5_RX_MBPS_TR.md)). A made-up 14 ms would have
  looked great.
- **DLQ is not useful yet.** In our BoxPro recording both receivers' DLQ values stay at zero, while VLQ does change with
  the link. The cause is not known, so DLQ counts as unverified. An investigation, and a fix if one is possible, is
  planned for V5. Until then, read VLQ and treat DLQ as decoration.
- **The craft name stays visible in Full Canopy.** Betaflight's craft name (`CHFI-3S` in the demo) is still drawn
  between the wings. That is how V4 Stable currently behaves. If it bothers you, turn the element off in the Betaflight
  OSD.
- **`No OSD` and `Dual DVR` recording do not work.** The menu shows them, but they cannot start
  ([why](docs/AIRYFIRM_LIMITATIONS.md)).
- **A silent flight controller is hard to spot.** The VTX keeps repeating its last OSD, so Canopy treats a screen
  unchanged for 5 seconds as possibly dead and brings Betaflight's OSD back. A drone sitting very still on a bench
  can trigger this too.
- **Some Betaflight readings disappear in Full Canopy** without a replacement: speed, distance and G-force among them.
  Use `Normal` if you want them.
- **`Repair SD Card` and `Scan Now` hold the menu** until they finish. This comes from the base firmware. Pressing
  harder has been tried.

## Credits & Acknowledgements

AIRYFIRM is a few wings and a lot of other people's hard work. Thank you to everyone below for publishing code that a
stranger could learn from, build on and occasionally stare at until 3 a.m.

### Code used here

| Project | What it does here | Licence |
|---|---|---|
| [Ripples' HDZero firmware](https://github.com/LVTY-AI/hdzero-goggle) | The direct base, version 1.2.2 | MIT |
| [HDZero Goggle firmware](https://github.com/hd-zero/hdzero-goggle) | The original firmware beneath it | MIT |
| [kestrel-gnd](https://github.com/gehee/kestrel-gnd), the fpvOS ground app | Source of the ported Canopy projection, rasteriser, text, layout, wing motion and battery sag | GPL-3.0 |
| [LVGL](https://github.com/lvgl/lvgl) 8.3.5 | Menus and widgets, with a local dropdown fix | MIT |
| [Chakra Petch](https://github.com/m4rc1e/Chakra-Petch) | Canopy's typeface | OFL-1.1 |
| [minIni](https://github.com/compuphase/minIni) | Settings file | Apache-2.0 |
| [esp-serial-flasher](https://github.com/espressif/esp-serial-flasher) | Flashing the ESP32 module | Apache-2.0 |
| [FFmpeg](https://github.com/FFmpeg/FFmpeg) | Media libraries, prebuilt, inherited from upstream | LGPL-3.0-or-later (this build) |
| [LIVE555](http://www.live555.com/liveMedia/) | Streaming libraries, prebuilt, inherited from upstream | LGPL-3.0-or-later |
| [pl_mpeg](https://github.com/phoboslab/pl_mpeg) | Video in the emulator only | MIT |

### Inspiration and reference

| Project | What we owe it | Licence |
|---|---|---|
| [fpvOS](https://github.com/gehee/fpvOS) | The look and feel of Canopy and its boot screen, which credits it on the goggle | GPL-3.0 |
| [HDZero BoxPro firmware](https://github.com/hd-zero/hdzero-boxpro) | The vendor's separate BoxPro source, read to understand the hardware | MIT |
| [Betaflight](https://github.com/betaflight/betaflight) | OSD formats and warning texts, used as the reference for the reader and its tests | GPL-3.0 |

Special thanks to **Ripples**, for a base that already fixed the hard things; to **gehee** and the fpvOS
contributors, for a HUD worth porting line by line; and to **HDZero**, for shipping goggles with their source code.
More of this, please.

### Licences

The base firmware is MIT: see [`LICENSE`](LICENSE). Files ported from kestrel-gnd are **GPL-3.0-only** and marked as
such. A firmware image that contains Canopy is a combined work, distributed under GPL-3.0 terms with its source, which
is the commit the release tag points to. File-by-file details are in
[CANOPY_THIRD_PARTY.md](docs/licenses/CANOPY_THIRD_PARTY.md), next to the
[GPL-3.0](docs/licenses/kestrel-gnd-GPL-3.0.txt) and [OFL-1.1](docs/licenses/ChakraPetch-OFL-1.1.txt) texts. Bundled vendor
SDK files, firmware blobs and other fonts remain under their owners' terms. The original Ripples README is kept as
[UPSTREAM_README.md](docs/UPSTREAM_README.md).

AIRYFIRM is not affiliated with or endorsed by HDZero, Divimath, Betaflight or fpvOS.

---

Made by [Onyx330](https://github.com/Onyx330), with AI coding assistants writing much of the code and the commit history
admitting it. Bug reports are welcome in [Issues](https://github.com/Onyx330/airyfirm/issues). Please include the version,
your settings and what happened. "It crashed" is ambiguous in this hobby.
