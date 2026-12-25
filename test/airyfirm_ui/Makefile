CC ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter
INCLUDES := -I../../src -I../../lib/minIni/src

.PHONY: all run clean

all: test_profiles test_themes test_diag test_v3 test_canopy_projection test_canopy_bind test_fc_osd test_fc_mask test_link_estimate test_canopy_motion

test_profiles: test_profiles.c ../../src/core/airy_profile.c ../../src/core/airy_settings.c ../../lib/minIni/src/minIni.c
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -o $@

test_themes: test_themes.c ../../src/ui/airy_theme.c
	$(CC) $(CFLAGS) -DHDZBOXPRO $(INCLUDES) $^ -lm -o $@

test_diag: test_diag.c ../../src/core/airy_diag.c
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

test_v3: test_v3.c ../../src/core/airy_metrics.c ../../src/core/airy_layout.c ../../src/core/airy_canopy_layout.c ../../src/core/airy_v3_format.c ../../src/core/airy_diag.c ../../lib/minIni/src/minIni.c
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -pthread -o $@

CANOPY_SRC := ../../src/core/airy_canopy_projection.c ../../src/core/airy_canopy_raster.c \
	../../src/core/airy_canopy_font.c ../../src/core/airy_canopy_font_data.c ../../src/core/airy_canopy_hud.c

test_canopy_projection: test_canopy_projection.c canopy_upstream_fixture.h $(CANOPY_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) test_canopy_projection.c $(CANOPY_SRC) -lm -o $@

test_canopy_bind: test_canopy_bind.c ../../src/core/airy_canopy_bind.c ../../src/core/airy_link_estimate.c ../../src/core/airy_fc_osd.c ../../src/core/airy_metrics.c ../../src/core/airy_diag.c $(CANOPY_SRC)
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -lm -pthread -o $@

test_fc_osd: test_fc_osd.c ../../src/core/airy_fc_osd.c
	$(CC) $(CFLAGS) $(INCLUDES) $^ -lm -o $@

test_fc_mask: test_fc_mask.c ../../src/core/airy_fc_mask.c ../../src/core/airy_fc_label.c ../../src/core/airy_fc_osd.c ../../src/core/airy_canopy_layout.c ../../lib/minIni/src/minIni.c
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -lm -o $@

test_canopy_motion: test_canopy_motion.c ../../src/core/airy_canopy_motion.c $(CANOPY_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -lm -o $@

test_link_estimate: test_link_estimate.c ../../src/core/airy_link_estimate.c
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

# Not part of run: the Canopy path under random input (build with sanitizers).
fuzz_canopy: fuzz_canopy.c ../../src/core/airy_canopy_bind.c ../../src/core/airy_link_estimate.c ../../src/core/airy_fc_osd.c ../../src/core/airy_metrics.c ../../src/core/airy_diag.c $(CANOPY_SRC)
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -lm -pthread -o $@

fuzz_stateful: fuzz_stateful.c ../../src/core/airy_canopy_bind.c ../../src/core/airy_link_estimate.c ../../src/core/airy_fc_osd.c ../../src/core/airy_metrics.c ../../src/core/airy_diag.c $(CANOPY_SRC)
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -lm -pthread -o $@

bench_canopy: bench_canopy.c ../../src/core/airy_canopy_bind.c ../../src/core/airy_link_estimate.c ../../src/core/airy_fc_osd.c ../../src/core/airy_metrics.c ../../src/core/airy_diag.c $(CANOPY_SRC)
	$(CC) $(CFLAGS) -O2 -Wno-sign-compare $(INCLUDES) $^ -lm -pthread -o $@

# Not part of run: renders the SYNTHETIC fixture for visual comparison.
canopy_render: canopy_render.c ../../src/core/airy_canopy_motion.c $(CANOPY_SRC)
	$(CC) $(CFLAGS) $(INCLUDES) $^ -lm -o $@

run: all
	./test_profiles
	./test_themes
	./test_diag
	./test_v3
	./test_canopy_projection
	./test_canopy_bind
	./test_fc_osd
	./test_fc_mask
	./test_link_estimate
	./test_canopy_motion
	python3 test_menu_structure.py

clean:
	rm -f test_profiles test_themes test_diag test_v3 test_canopy_projection test_canopy_bind test_fc_osd test_fc_mask test_link_estimate test_canopy_motion fuzz_canopy fuzz_stateful bench_canopy canopy_render
