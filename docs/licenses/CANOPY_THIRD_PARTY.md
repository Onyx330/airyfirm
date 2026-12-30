# AIRYFIRM Canopy - third-party sources

The Canopy HUD is a port of the fpvOS / kestrel-gnd Canopy, not an
independent design. Ported files carry `SPDX-License-Identifier: GPL-3.0-only`, with the
one exception listed below the table.

| AIRYFIRM file | Origin (gehee/kestrel-gnd, branch `next`, commit `8df3167`) | Licence |
|---|---|---|
| `src/core/airy_canopy_projection.[ch]` | `ui/canopy.hpp`: `canopy_frame`, `project_world`, `project`, `project_gain`, `text_quad`, constants | GPL-3.0 |
| `src/core/airy_canopy_raster.[ch]` | `ui/projective.hpp` (`Homography`, `warp_alpha`), `ui_lvgl/hud_view.cpp` (`quad_mask`), `ui_lvgl/canopy_wedge.hpp` (`bake_wedge`) | GPL-3.0 |
| `src/core/airy_canopy_font.[ch]` | `ui_lvgl/font_atlas.cpp` (`advance`, `rasterize`) | GPL-3.0 |
| `src/core/airy_canopy_hud.[ch]` | `ui_lvgl/hud_view.cpp` (`HudView::panel`, `HudView::track`), `ui_lvgl/perspective_text.cpp`, `ui/canopy_slots.hpp` (content model) | GPL-3.0 |
| `src/core/airy_canopy_motion.[ch]` | order and times of the "link acquired" sweep in `ui/canopy.hpp` (`kLinkRuleUs`, `kLinkShadeUs`, `kLinkAllUs`, `link_visual`); the drawing method is AIRYFIRM's | GPL-3.0 |
| `src/core/airy_canopy_font_data.c` | `canopy-font.kuf`, baked by kestrel-gnd `tools/ui_font_bake.py` from Chakra Petch SemiBold | GPL-3.0 (tooling) / OFL-1.1 (glyphs) |
| `tools/airy_canopy_fixture_gen.cpp`, `test/airyfirm_ui/canopy_upstream_fixture.h` | outputs of `ui/canopy.hpp`, for the equivalence test | GPL-3.0 |

The file below has no SPDX line of its own, but part of it is ported too:

| AIRYFIRM file | Ported part | Licence of that part |
|---|---|---|
| `src/core/airy_fc_osd.[ch]` | `ui/hud_battery.cpp`: `cell_level`, `CellSag::update`, `CellSag::level` | GPL-3.0 |

AIRYFIRM-only (not ported): `airy_canopy_bind.[ch]` (what AIRYFIRM can
measure on an HDZero BoxPro), `src/ui/airy_canopy_view.[ch]` (LVGL 8 glue),
the palette (`#E52535` / `#FFFFFF` / `#08090C`), the FC-OSD yield rule.

Font: Chakra Petch, Copyright 2018 The Chakra Petch Project Authors
(https://github.com/m4rc1e/Chakra-Petch), SIL Open Font License 1.1 -
`ChakraPetch-OFL-1.1.txt`.

Licence note: the HDZero Goggle firmware this builds on is MIT-licensed; MIT
is GPL-3.0-compatible, but a firmware image that contains the Canopy is a
combined work that may only be distributed under GPL-3.0 terms, with its
complete corresponding source (`kestrel-gnd-GPL-3.0.txt`).
