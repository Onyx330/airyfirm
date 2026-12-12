CC ?= cc
CFLAGS ?= -std=gnu11 -Wall -Wextra -Werror -Wno-unused-parameter
INCLUDES := -I../../src -I../../lib/minIni/src

.PHONY: all run clean

all: test_profiles test_themes test_diag

test_profiles: test_profiles.c ../../src/core/airy_profile.c ../../src/core/airy_settings.c ../../lib/minIni/src/minIni.c
	$(CC) $(CFLAGS) -Wno-sign-compare $(INCLUDES) $^ -o $@

test_themes: test_themes.c ../../src/ui/airy_theme.c
	$(CC) $(CFLAGS) -DHDZBOXPRO $(INCLUDES) $^ -lm -o $@

test_diag: test_diag.c ../../src/core/airy_diag.c
	$(CC) $(CFLAGS) $(INCLUDES) $^ -o $@

run: all
	./test_profiles
	./test_themes
	./test_diag
	python3 test_menu_structure.py

clean:
	rm -f test_profiles test_themes test_diag
