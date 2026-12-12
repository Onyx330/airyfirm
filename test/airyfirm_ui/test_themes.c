/* AIRYFIRM V0.6: AIRY Theme palettes (host test). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/airy_theme.h"

static double lin(double c) {
    c /= 255.0;
    return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}
static double lum(uint32_t rgb) {
    return 0.2126 * lin((rgb >> 16) & 0xff) + 0.7152 * lin((rgb >> 8) & 0xff) + 0.0722 * lin(rgb & 0xff);
}
/* WCAG 2.x contrast ratio. */
static double contrast(uint32_t a, uint32_t b) {
    double la = lum(a), lb = lum(b);
    if (la < lb) {
        double t = la;
        la = lb;
        lb = t;
    }
    return (la + 0.05) / (lb + 0.05);
}
static int dist2(uint32_t a, uint32_t b) {
    int dr = (int)((a >> 16) & 0xff) - (int)((b >> 16) & 0xff);
    int dg = (int)((a >> 8) & 0xff) - (int)((b >> 8) & 0xff);
    int db = (int)(a & 0xff) - (int)(b & 0xff);
    return dr * dr + dg * dg + db * db;
}

static const uint32_t warning_colours[] = {0xff0000, 0xff2020, 0xffff00, 0xff8000};

static void test_contrast(void) {
    printf("%-7s %8s %8s %8s %8s %8s\n", "theme", "txt/page", "txt/root", "txt/sel", "dis/page", "sel/page");
    for (int t = 0; t < AIRY_THEME_COUNT; t++) {
        const airy_palette_t *p = airy_theme_palette(t);
        double tp = contrast(p->c[AIRY_ROLE_TEXT], p->c[AIRY_ROLE_PAGE_BG]);
        double tr = contrast(p->c[AIRY_ROLE_TEXT], p->c[AIRY_ROLE_ROOT_BG]);
        double ts = contrast(p->c[AIRY_ROLE_TEXT], p->c[AIRY_ROLE_SELECT]);
        double dp = contrast(p->c[AIRY_ROLE_TEXT_DIS], p->c[AIRY_ROLE_PAGE_BG]);
        double sp = contrast(p->c[AIRY_ROLE_SELECT], p->c[AIRY_ROLE_PAGE_BG]);
        double ap = contrast(p->c[AIRY_ROLE_ACTIVE], p->c[AIRY_ROLE_PAGE_BG]);
        printf("%-7s %8.2f %8.2f %8.2f %8.2f %8.2f\n", p->name, tp, tr, ts, dp, sp);
        assert(tp >= 7.0);  /* body text: WCAG AAA on page */
        assert(tr >= 7.0);  /* body text on main-menu column */
        assert(ts >= 4.5);  /* selected row stays readable (AA) */
        assert(dp >= 1.8 && dp < tp); /* disabled visible but clearly dimmer */
        assert(sp >= 1.25); /* focus highlight distinguishable from page */
        assert(ap >= 3.0);  /* editing colour visible (UI component AA) */
    }
}

static void test_distinct_roles(void) {
    const airy_palette_t *o = airy_theme_original_palette();
    for (int t = 0; t < AIRY_THEME_COUNT; t++) {
        const airy_palette_t *p = airy_theme_palette(t);
        for (int a = 0; a < AIRY_ROLE_COUNT; a++) {
            for (int b = a + 1; b < AIRY_ROLE_COUNT; b++)
                assert(p->c[a] != p->c[b]); /* remap must be unambiguous */
            for (int b = 0; b < AIRY_ROLE_COUNT; b++)
                assert(p->c[a] != o->c[b]); /* never collide with original colours */
            for (unsigned w = 0; w < sizeof(warning_colours) / sizeof(warning_colours[0]); w++)
                assert(p->c[a] != warning_colours[w]);
        }
    }
}

static void test_red_theme_vs_warning(void) {
    const airy_palette_t *r = airy_theme_palette(AIRY_THEME_RED);
    /* Accent / selection must not look like the pure red warning colour. */
    assert(dist2(r->c[AIRY_ROLE_ACCENT], 0xff0000) > 60 * 60);
    assert(dist2(r->c[AIRY_ROLE_SELECT], 0xff0000) > 120 * 120);
    assert(dist2(r->c[AIRY_ROLE_ACTIVE], 0xff0000) > 120 * 120);
}

static void test_remap(void) {
    const airy_palette_t *o = airy_theme_original_palette();
    /* Original menu colours map to every theme. */
    for (int t = 0; t < AIRY_THEME_COUNT; t++)
        for (int r = 0; r < AIRY_ROLE_COUNT; r++) {
            if (r == AIRY_ROLE_ACCENT)
                continue;
            assert(airy_theme_remap(o->c[r], AIRY_THEME_PURPLE, t) == airy_theme_palette(t)->c[r]);
        }
    /* Warning and non-theme colours are never touched. */
    for (int f = 0; f < AIRY_THEME_COUNT; f++)
        for (int t = 0; t < AIRY_THEME_COUNT; t++) {
            for (unsigned w = 0; w < sizeof(warning_colours) / sizeof(warning_colours[0]); w++)
                assert(airy_theme_remap(warning_colours[w], f, t) == warning_colours[w]);
            assert(airy_theme_remap(0x7f7f7f, f, t) == 0x7f7f7f); /* OSD layer bg */
        }
    /* Repeated switching through all themes: an object that started with
     * each role colour always ends with the right colour for the theme. */
    uint32_t obj[AIRY_ROLE_COUNT];
    for (int r = 0; r < AIRY_ROLE_COUNT; r++)
        obj[r] = airy_theme_palette(AIRY_THEME_PURPLE)->c[r];
    int cur = AIRY_THEME_PURPLE;
    for (int step = 0; step < 600; step++) {
        int next = (step * 5 + 3) % AIRY_THEME_COUNT;
        for (int r = 0; r < AIRY_ROLE_COUNT; r++)
            obj[r] = airy_theme_remap(obj[r], cur, next);
        cur = next;
        for (int r = 0; r < AIRY_ROLE_COUNT; r++)
            assert(obj[r] == airy_theme_palette(cur)->c[r]);
    }
}

static void test_current_and_names(void) {
    const char *expect[] = {"Purple", "Blue", "Black", "White", "Red", "Gray"};
    for (int t = 0; t < AIRY_THEME_COUNT; t++) {
        assert(strcmp(airy_theme_name(t), expect[t]) == 0);
        airy_theme_set_current(t);
        assert((int)airy_theme_current() == t);
        assert(airy_theme_hex(AIRY_ROLE_TEXT) == airy_theme_palette(t)->c[AIRY_ROLE_TEXT]);
    }
    airy_theme_set_current((airy_theme_t)77);
    assert(airy_theme_current() == AIRY_THEME_PURPLE);
    assert(AIRY_DEFAULT_THEME == AIRY_THEME_PURPLE);
    /* White is light with dark text; Black is the darkest base. */
    const airy_palette_t *w = airy_theme_palette(AIRY_THEME_WHITE);
    assert(lum(w->c[AIRY_ROLE_PAGE_BG]) > 0.8 && lum(w->c[AIRY_ROLE_TEXT]) < 0.02);
    const airy_palette_t *b = airy_theme_palette(AIRY_THEME_BLACK);
    for (int t = 0; t < AIRY_THEME_COUNT; t++)
        assert(lum(b->c[AIRY_ROLE_ROOT_BG]) <= lum(airy_theme_palette(t)->c[AIRY_ROLE_ROOT_BG]));
}

static void test_status_bar(void) {
    /* Status-bar icons are opaque images drawn on near-black: the bar stays
     * dark in every theme and its text stays readable. */
    for (int t = 0; t < AIRY_THEME_COUNT; t++) {
        uint32_t bg = airy_theme_bar_hex(t, false), fg = airy_theme_bar_hex(t, true);
        assert(lum(bg) < 0.03);
        assert(contrast(fg, bg) >= 7.0);
        for (unsigned w = 0; w < sizeof(warning_colours) / sizeof(warning_colours[0]); w++)
            assert(fg != warning_colours[w]);
    }
}

int main(void) {
    test_contrast();
    test_status_bar();
    test_distinct_roles();
    test_red_theme_vs_warning();
    test_remap();
    test_current_and_names();
    puts("test_themes: all checks passed");
    return 0;
}
