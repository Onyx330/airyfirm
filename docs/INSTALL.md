# Installing AIRYFIRM V4 Stable, and getting back out

**HDZero BoxPro only.** Do not flash this file on an HDZero Goggle, Goggle 2 or anything else. The update
writes the video receiver, the FPGA and the application, so "let's see what happens" is a poor test plan.

| | |
|---|---|
| Release | [AIRYFIRM V4 Stable](https://github.com/Onyx330/airyfirm/releases/tag/airyfirm-v4-stable) |
| File | `HDZERO_BOXPRO-77-211-1.2.2-ripples-42760cadf.bin` |
| Size | 10,158,080 bytes |
| SHA-256 | `fd12a74baf0b9247f04553f1d3ba97caea7edaf1bacacb03ac3e7c8337ccbb61` |

The goggle reports its version as `1.2.2-ripples-42760cadf`: the Ripples version AIRYFIRM is built on, plus the
AIRYFIRM source commit. The word "AIRYFIRM" is not in it. That is expected.

## Before you start

1. **Download your way back first.** You want the
   [Ripples 1.2.2 BoxPro file](https://github.com/LVTY-AI/hdzero-goggle/releases/tag/ripples-v1.2.2)
   (`HDZERO_BOXPRO-77-211-1.2.2-ripples.bin`) or an
   [official HDZero BoxPro release](https://github.com/hd-zero/hdzero-goggle/releases) on your computer
   *before* you need it.
2. **Know the vendor's recovery method.** A goggle that no longer boots cannot use its own menu. HDZero's
   documents are at [hd-zero.com/document](https://www.hd-zero.com/document), and Ripples links recovery files
   from [its README](UPSTREAM_README.md). Recovery from a goggle that does not boot was not tested with AIRYFIRM.
3. **Check the file.** The result must match the SHA-256 above, all 64 characters, not just the first four and
   a good feeling.

   ```powershell
   Get-FileHash .\HDZERO_BOXPRO-77-211-1.2.2-ripples-42760cadf.bin -Algorithm SHA256
   ```

   ```bash
   sha256sum HDZERO_BOXPRO-77-211-1.2.2-ripples-42760cadf.bin
   ```

4. **Use reliable power.** A full battery or a stable supply. Take the props off the drone if it is on the bench.

## Install

1. Copy the `.bin` to the **root** of the SD card. Keep the file name, and keep only one BoxPro firmware file
   there.
2. Put the card in the BoxPro and open **Firmware** in the main menu.
3. Select the file from the SD card and start the update.
4. **Do not cut the power** until the goggle says it is finished. The progress bar is allowed to be slow. You are
   not allowed to help it.
5. Restart, open **Firmware** again and check that it shows `1.2.2-ripples-42760cadf`.

## First minutes

- `OSD > OSD View > Full Canopy` turns the HUD on. `Normal` is the default.
- `OSD > Canopy Ratio` is `4:3` by default; choose `16:9` if that is your camera's picture.
- `OSD > Live Diagnostics > On` shows the panel. `Diag Position` picks the corner.
- Canopy reads flight data from the Betaflight OSD. Enable battery voltage, current, mAh, flight time and link
  quality there, or the wings have nothing to read.
- Do a bench check with your own setup, including a DVR recording you actually play back, before you fly.

## Going back

**Only a feature is bothering you?** No flashing needed:

| Setting | Value |
|---|---|
| `OSD > OSD View` | `Normal` |
| `OSD > Canopy Boot` | `OFF` |
| `OSD > Live Diagnostics` | `Off` |

**Want the old firmware back?** Remove the AIRYFIRM file from the SD card, copy the Ripples or official BoxPro file
to its root, and repeat the install steps. AIRYFIRM keeps its own settings in the `[airy]` section of
`setting.ini`, which Ripples does not read.

**The goggle does not start?** Stop flashing things at it and follow HDZero's recovery documentation or ask its
support.
