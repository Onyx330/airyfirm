# Commit map

Before publication the author e-mail of two commits was replaced with GitHub's no-reply address.
That changed the hashes of those commits and all later ones; their content is identical. Reports and
firmware file names in this repository use the original hashes.

| Original | Published | Subject |
|---|---|---|
| `f7bea3f` | `d0f0300` | WIP: validate FC OSD font BMP loading |
| `d07635b` | `f505ebc` | fix: harden BMP font bounds and add regression tests |
| `8c6bf23` | `f98cc3a` | Recovery: Codex V3/V4 working tree as found on 2026-12-16 |
| `8c7fee2` | `ea1f1ef` | AIRYFIRM V4: Canopy wings drawn by a port of kestrel-gnd's software HUD |
| `d753514` | `3c10105` | AIRYFIRM V4: OSD page grid template holds the Canopy rows and the note |
| `076b9f8` | `46b114f` | AIRYFIRM V4: boot title in the Canopy face over a dark band |
| `b8a5839` | `fb5e0a7` | AIRYFIRM V4 phase 3: FC telemetry read from Betaflight's own OSD glyphs |
| `954da9b` | `1de576e` | AIRYFIRM V4 phase 4: Canopy is the only HUD, kestrel-gnd's default layout |
| `166d3af` | `cfa30b3` | AIRYFIRM V4 phase 4: declare the FC OSD hide switch for every build, not only the emulator |
| `693e5b2` | `bf102e3` | AIRYFIRM V4: Canopy stability - repaint cost, idle repaints, fuzzing |
| `7bb5e80` | `c7b7abc` | AIRYFIRM V4: stability round 2 - Betaflight screens, voltage pairing, atomic hide |
| `8cb9f9a` | `ecdac47` | AIRYFIRM V4: Canopy compositor 3.2x cheaper on the BoxPro CPU, same pixels |
| `e4973b5` | `ba52419` | AIRYFIRM V4 phase 5: no invented Mbps, Canopy on 4:3, Betaflight messages never hidden |
| `f7610a2` | `8863b6a` | AIRYFIRM V4: restore three osd.h declarations dropped in e4973b5 |
