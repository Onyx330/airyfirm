#include "ui/airy_theme.h"

/* Original Ripples colours (conf/ui.h before AIRYFIRM). */
#if defined(HDZBOXPRO)
#define ORIG_TEXT     0x808080
#define ORIG_TEXT_DIS 0x303030
#define ORIG_SELECT   0x404040
#else
#define ORIG_TEXT     0xffffff
#define ORIG_TEXT_DIS 0x808080
#define ORIG_SELECT   0x646464
#endif

static const airy_palette_t original = {
    "Original",
    {0x131313, 0x202020, ORIG_TEXT, ORIG_TEXT_DIS, ORIG_SELECT, 0x606060, 0x00ff00, 0xff0000}};

/*                       ROOT_BG   PAGE_BG   TEXT      TEXT_DIS  SELECT    BTN       ACTIVE    ACCENT */
static const airy_palette_t palettes[AIRY_THEME_COUNT] = {
    {"Purple", {0x150f22, 0x1f1733, 0xe4dcf2, 0x6e6284, 0x4d2a78, 0x3a2c55, 0xc792ff, 0xa45cff}},
    {"Blue",   {0x0b1322, 0x13203a, 0xdbe6f7, 0x5d6d8c, 0x1f4b8a, 0x27395c, 0x7fc4ff, 0x3d8bff}},
    {"Black",  {0x000000, 0x090909, 0xf0f0f0, 0x6a6a6a, 0x3c3c3c, 0x1c1c1c, 0x8cff8c, 0xbdbdbd}},
    {"White",  {0xd6d9de, 0xf4f5f7, 0x15171a, 0x7a7f88, 0xb3c7e6, 0xc2c6cd, 0x0b6b2e, 0x2058b0}},
    {"Red",    {0x1b0b0d, 0x2a1215, 0xf1e2e3, 0x7b5d60, 0x6a1f2a, 0x452428, 0xffb36b, 0xb8324a}},
    {"Gray",   {0x252525, 0x323232, 0xdadada, 0x6f6f6f, 0x575757, 0x464646, 0xb8e0b8, 0x9c9c9c}},
};

static airy_theme_t current = AIRY_DEFAULT_THEME;

const airy_palette_t *airy_theme_palette(airy_theme_t theme) {
    if (theme < 0 || theme >= AIRY_THEME_COUNT)
        theme = AIRY_DEFAULT_THEME;
    return &palettes[theme];
}

const airy_palette_t *airy_theme_original_palette(void) {
    return &original;
}

void airy_theme_set_current(airy_theme_t theme) {
    current = (theme >= 0 && theme < AIRY_THEME_COUNT) ? theme : AIRY_DEFAULT_THEME;
}

airy_theme_t airy_theme_current(void) {
    return current;
}

uint32_t airy_theme_hex(airy_theme_role_t role) {
    if (role < 0 || role >= AIRY_ROLE_COUNT)
        return 0xffffff;
    return palettes[current].c[role];
}

uint32_t airy_theme_bar_hex(airy_theme_t theme, bool fg) {
    if (theme == AIRY_THEME_WHITE)
        return fg ? 0xeceff3 : 0x1b1f27;
    const airy_palette_t *p = airy_theme_palette(theme);
    return fg ? p->c[AIRY_ROLE_TEXT] : p->c[AIRY_ROLE_ROOT_BG];
}

const char *airy_theme_name(airy_theme_t theme) {
    return airy_theme_palette(theme)->name;
}

uint32_t airy_theme_remap(uint32_t rgb, airy_theme_t from, airy_theme_t to) {
    rgb &= 0xffffff;
    const airy_palette_t *src = airy_theme_palette(from);
    const airy_palette_t *dst = airy_theme_palette(to);
    for (int r = 0; r < AIRY_ROLE_COUNT; r++) {
        if (rgb == src->c[r])
            return dst->c[r];
        /* The original accent is pure red, which is also the warning
         * colour: never treat original red as a theme colour. */
        if (r != AIRY_ROLE_ACCENT && rgb == original.c[r])
            return dst->c[r];
    }
    return rgb;
}
