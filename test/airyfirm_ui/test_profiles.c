/* AIRYFIRM V0.6: AIRY Profiles + [airy] settings persistence (host test).
 * Uses the real minIni on a temporary setting.ini. Mock data only. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <minIni.h>

#include "core/airy_profile.h"
#include "core/airy_settings.h"
#include "core/settings.h"

static char ini[64];

static void write_file(const char *text) {
    FILE *f = fopen(ini, "w");
    assert(f);
    fputs(text, f);
    fclose(f);
}

static void test_custom_is_original(void) {
    for (int e = 0; e < OSD_GOGGLE_NUM; e++) {
        if (airy_profile_is_critical(e))
            continue; /* V0.6.1: warning icons are never hidden, see below */
        assert(airy_profile_visibility(AIRY_PROFILE_CUSTOM, e, true) == AIRY_VIS_SHOW);
        assert(airy_profile_visibility(AIRY_PROFILE_CUSTOM, e, false) == AIRY_VIS_HIDE);
    }
}

static void test_critical_never_hidden_by_presets(void) {
    /* Every profile, Custom and out-of-range values included. */
    for (int p = -1; p <= AIRY_PROFILE_COUNT; p++)
        for (int e = 0; e < OSD_GOGGLE_NUM; e++)
            if (airy_profile_is_critical(e)) {
                assert(airy_profile_visibility(p, e, false) == AIRY_VIS_SHOW);
                assert(airy_profile_visibility(p, e, true) == AIRY_VIS_SHOW);
            }
    assert(airy_profile_is_critical(OSD_GOGGLE_BATTERY_LOW));
    assert(airy_profile_is_critical(OSD_GOGGLE_VRX_TEMP));
}

static void test_presets(void) {
    /* Freestyle: VLQ, VTX temp, voltage (+ REC); no clutter. */
    assert(airy_profile_visibility(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_VLQ, false) == AIRY_VIS_SHOW);
    assert(airy_profile_visibility(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_VTX_TEMP, false) == AIRY_VIS_SHOW);
    assert(airy_profile_visibility(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_BATTERY_VOLTAGE, false) == AIRY_VIS_SHOW);
    assert(airy_profile_visibility(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_CHANNEL, true) == AIRY_VIS_HIDE);
    assert(airy_profile_visibility(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_ANT0, true) == AIRY_VIS_HIDE);
    assert(airy_profile_visibility(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_CLOCK_TIME, true) == AIRY_VIS_HIDE);
    /* Race: signal + system. */
    const int race[] = {OSD_GOGGLE_VLQ, OSD_GOGGLE_LATENCY_LOCK, OSD_GOGGLE_VTX_TEMP,
                        OSD_GOGGLE_BATTERY_VOLTAGE, OSD_GOGGLE_CHANNEL, OSD_GOGGLE_ANT0,
                        OSD_GOGGLE_ANT1, OSD_GOGGLE_ANT2, OSD_GOGGLE_ANT3, OSD_GOGGLE_ANALOG_RSSI};
    for (unsigned i = 0; i < sizeof(race) / sizeof(race[0]); i++)
        assert(airy_profile_visibility(AIRY_PROFILE_RACE, race[i], false) == AIRY_VIS_SHOW);
    assert(airy_profile_visibility(AIRY_PROFILE_RACE, OSD_GOGGLE_CLOCK_DATE, true) == AIRY_VIS_HIDE);
    /* Clean: nothing optional; voltage only while a battery warning is active. */
    int shown = 0;
    for (int e = 0; e < OSD_GOGGLE_NUM; e++) {
        airy_vis_t v = airy_profile_visibility(AIRY_PROFILE_CLEAN, e, true);
        if (v == AIRY_VIS_SHOW && !airy_profile_is_critical(e) &&
            e != OSD_GOGGLE_TEMP_TOP && e != OSD_GOGGLE_TEMP_LEFT && e != OSD_GOGGLE_TEMP_RIGHT)
            shown++;
    }
    assert(shown == 0);
    assert(airy_profile_visibility(AIRY_PROFILE_CLEAN, OSD_GOGGLE_BATTERY_VOLTAGE, true) == AIRY_VIS_WARN_ONLY);
    /* Self-test temperature readouts keep the user's choice in every profile. */
    assert(airy_profile_visibility(AIRY_PROFILE_CLEAN, OSD_GOGGLE_TEMP_TOP, true) == AIRY_VIS_SHOW);
    assert(airy_profile_visibility(AIRY_PROFILE_RACE, OSD_GOGGLE_TEMP_TOP, false) == AIRY_VIS_HIDE);
}

/* AIRYFIRM V0.6.1 regression (AF-02): V0.6 hid the battery voltage in Clean
 * unless the gradual critical stage was reached, so with the default "Both"
 * warning type only the icon remained and with "Beep" no visual battery
 * warning remained at all. Every profile x Show setting x OSD toggle must
 * now keep the power and thermal warnings visible while they are active. */
static void test_warning_visibility(void) {
    for (int p = -1; p <= AIRY_PROFILE_COUNT; p++) {
        for (int user_show = 0; user_show <= 1; user_show++) {
            for (int osd_visible = 0; osd_visible <= 1; osd_visible++) {
                /* Icons: exactly while active, regardless of preferences. */
                assert(airy_warning_element_visible(p, OSD_GOGGLE_BATTERY_LOW, user_show, osd_visible, true, true));
                assert(!airy_warning_element_visible(p, OSD_GOGGLE_BATTERY_LOW, user_show, osd_visible, false, false));
                assert(airy_warning_element_visible(p, OSD_GOGGLE_VRX_TEMP, user_show, osd_visible, true, true));
                assert(!airy_warning_element_visible(p, OSD_GOGGLE_VRX_TEMP, user_show, osd_visible, false, false));
                /* Voltage: an active warning is shown while the OSD is on... */
                assert(airy_warning_element_visible(p, OSD_GOGGLE_BATTERY_VOLTAGE, user_show, true, true, false));
                /* ...and its critical stage even when the OSD is toggled off. */
                assert(airy_warning_element_visible(p, OSD_GOGGLE_BATTERY_VOLTAGE, user_show, osd_visible, true, true));
            }
        }
    }
    /* The exact V0.6 failure: Clean + low battery (non-gradual => critical). */
    assert(airy_warning_element_visible(AIRY_PROFILE_CLEAN, OSD_GOGGLE_BATTERY_VOLTAGE, true, true, true, true));
    assert(airy_warning_element_visible(AIRY_PROFILE_CLEAN, OSD_GOGGLE_BATTERY_VOLTAGE, false, false, true, true));
    /* Without a warning the preferences still apply. */
    assert(!airy_warning_element_visible(AIRY_PROFILE_CLEAN, OSD_GOGGLE_BATTERY_VOLTAGE, true, true, false, false));
    assert(airy_warning_element_visible(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_BATTERY_VOLTAGE, false, true, false, false));
    assert(!airy_warning_element_visible(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_BATTERY_VOLTAGE, false, false, false, false));
    assert(!airy_warning_element_visible(AIRY_PROFILE_CUSTOM, OSD_GOGGLE_BATTERY_VOLTAGE, false, true, false, false));
    assert(airy_warning_element_visible(AIRY_PROFILE_CUSTOM, OSD_GOGGLE_BATTERY_VOLTAGE, true, true, false, false));
    /* Non-warning elements are unaffected by warning flags. */
    assert(!airy_warning_element_visible(AIRY_PROFILE_CLEAN, OSD_GOGGLE_VLQ, true, true, true, true));
    assert(airy_warning_element_visible(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_VLQ, false, true, false, false));
    assert(!airy_warning_element_visible(AIRY_PROFILE_FREESTYLE, OSD_GOGGLE_VLQ, false, false, false, false));
    assert(!airy_warning_element_visible(AIRY_PROFILE_RACE, -1, true, true, true, true));
    assert(!airy_warning_element_visible(AIRY_PROFILE_RACE, OSD_GOGGLE_NUM, true, true, true, true));
}

static void test_invalid_inputs(void) {
    assert(airy_profile_visibility((airy_profile_t)99, OSD_GOGGLE_VLQ, true) == AIRY_VIS_SHOW);
    assert(airy_profile_visibility((airy_profile_t)-1, OSD_GOGGLE_VLQ, false) == AIRY_VIS_HIDE);
    assert(airy_profile_visibility(AIRY_PROFILE_RACE, -1, true) == AIRY_VIS_HIDE);
    assert(airy_profile_visibility(AIRY_PROFILE_RACE, OSD_GOGGLE_NUM, true) == AIRY_VIS_HIDE);
    assert(strcmp(airy_profile_name((airy_profile_t)42), "Custom") == 0);
    assert(strcmp(airy_profile_name(AIRY_PROFILE_FREESTYLE), "Freestyle") == 0);
}

static void test_repeated_switching_is_stateless(void) {
    airy_vis_t first[AIRY_PROFILE_COUNT][OSD_GOGGLE_NUM];
    for (int p = 0; p < AIRY_PROFILE_COUNT; p++)
        for (int e = 0; e < OSD_GOGGLE_NUM; e++)
            first[p][e] = airy_profile_visibility(p, e, e % 2);
    for (int round = 0; round < 1000; round++) {
        int p = (round * 7) % AIRY_PROFILE_COUNT;
        for (int e = 0; e < OSD_GOGGLE_NUM; e++)
            assert(airy_profile_visibility(p, e, e % 2) == first[p][e]);
    }
}

static void test_migration_and_persistence(void) {
    /* An original Ripples setting.ini: no [airy] section. */
    write_file("[osd]\nembedded_mode=1\nelement_vlq_show=false\n[record]\nosd=1\n");
    airy_setting_t s;
    airy_settings_load(&s, ini);
    assert(s.profile == AIRY_PROFILE_CUSTOM); /* original behaviour */
    assert(s.theme == AIRY_THEME_PURPLE);
    assert(!s.diag_enabled);
    assert(s.diag_level == AIRY_DIAG_COMPACT);
    assert(s.diag_pos == AIRY_DIAG_POS_TOP_RIGHT);
    assert(!s.canopy);       /* the original OSD, until the pilot chooses the Canopy */
    assert(s.canopy_43);     /* the Canopy is on 4:3 by default, whatever the OSD mode (1 = 16:9 here) */

    /* Round trip. */
    assert(airy_settings_put_profile(&s, AIRY_PROFILE_RACE, ini));
    assert(airy_settings_put_theme(&s, AIRY_THEME_WHITE, ini));
    assert(airy_settings_put_diag_enabled(&s, true, ini));
    assert(airy_settings_put_diag_level(&s, AIRY_DIAG_ADVANCED, ini));
    assert(airy_settings_put_diag_pos(&s, AIRY_DIAG_POS_BOTTOM_LEFT, ini));
    assert(airy_settings_put_canopy(&s, true, ini));
    assert(ini_putl("airy", "canopy_43", 0, ini));
    airy_setting_t r;
    airy_settings_load(&r, ini); /* "restart" */
    assert(r.profile == AIRY_PROFILE_RACE && r.theme == AIRY_THEME_WHITE && r.diag_enabled &&
           r.diag_level == AIRY_DIAG_ADVANCED && r.diag_pos == AIRY_DIAG_POS_BOTTOM_LEFT);
    assert(r.canopy && !r.canopy_43); /* the view and the profile do not touch each other */
    assert(airy_settings_put_canopy(&r, false, ini));
    airy_settings_load(&r, ini);
    assert(!r.canopy && r.profile == AIRY_PROFILE_RACE);

    /* Unrelated settings untouched. */
    assert(ini_getl("osd", "embedded_mode", -1, ini) == 1);
    char buf[16];
    ini_gets("osd", "element_vlq_show", "", buf, sizeof(buf), ini);
    assert(strcmp(buf, "false") == 0);
    assert(ini_getl("record", "osd", -1, ini) == 1);

    /* Independence: a theme change must not reset diagnostics/profile. */
    assert(airy_settings_put_theme(&r, AIRY_THEME_RED, ini));
    airy_settings_load(&s, ini);
    assert(s.diag_pos == AIRY_DIAG_POS_BOTTOM_LEFT && s.diag_enabled && s.profile == AIRY_PROFILE_RACE);
    /* A profile change must not toggle Live Diagnostics. */
    assert(airy_settings_put_profile(&s, AIRY_PROFILE_CLEAN, ini));
    airy_settings_load(&r, ini);
    assert(r.diag_enabled && r.diag_level == AIRY_DIAG_ADVANCED);
}

/* Files of older versions: Hybrid (also where only its default said so) and the
 * HUD switched off are Normal; Full stays the Canopy. */
static void test_old_canopy_files(void) {
    static const struct { const char *airy; bool canopy; airy_profile_t profile; } t[] = {
        {"profile=4\n", false, AIRY_PROFILE_CUSTOM},
        {"profile=4\ncanopy_hud=1\ncanopy_hybrid=1\n", false, AIRY_PROFILE_CUSTOM},
        {"profile=4\ncanopy_hud=1\ncanopy_hybrid=0\n", true, AIRY_PROFILE_CUSTOM},
        {"profile=4\ncanopy_hybrid=0\n", true, AIRY_PROFILE_CUSTOM},
        {"profile=4\ncanopy_hud=0\ncanopy_hybrid=0\n", false, AIRY_PROFILE_CUSTOM},
        {"profile=4\ncanopy_hybrid=abc\n", false, AIRY_PROFILE_CUSTOM},
        {"profile=1\ncanopy_hud=1\ncanopy_hybrid=0\n", false, AIRY_PROFILE_RACE},
        {"profile=2\nosd_view=1\ncanopy_hybrid=1\n", true, AIRY_PROFILE_CLEAN},
        {"profile=4\nosd_view=0\ncanopy_hybrid=0\n", false, AIRY_PROFILE_CUSTOM},
        {"profile=0\nosd_view=7\n", false, AIRY_PROFILE_FREESTYLE},
    };
    for (unsigned i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
        char f[200];
        snprintf(f, sizeof(f), "[osd]\nelement_vlq_show=false\n[airy]\n%stheme=3\ncanopy_boot=0\n", t[i].airy);
        write_file(f);
        airy_setting_t s, r;
        airy_settings_load(&s, ini);
        assert(s.canopy == t[i].canopy && s.profile == t[i].profile);
        assert(s.theme == AIRY_THEME_WHITE && !s.canopy_boot);   /* the pilot's other settings stay */
        /* A new profile over the old file must not change the view. */
        assert(airy_settings_put_profile(&s, AIRY_PROFILE_FREESTYLE, ini));
        airy_settings_load(&r, ini);
        assert(r.canopy == t[i].canopy && r.profile == AIRY_PROFILE_FREESTYLE);
        ini_gets("osd", "element_vlq_show", "", f, sizeof(f), ini);
        assert(!strcmp(f, "false"));
    }
}

/* The free Diagnostics layout of older versions becomes one of four corners. */
static void test_old_diag_layout(void) {
    const char *ini = "test_profiles_diag.ini";
#define W(on, x, y) #on "," #x "," #y ",240,0,128,0,1;"
#define OFF6 W(0, 24, 72) W(0, 24, 72) W(0, 24, 72) W(0, 24, 72) W(0, 24, 72) W(0, 24, 72)
    static const char tl[] = W(1, 24, 72) W(1, 24, 112) W(1, 24, 152) W(0, 900, 552) OFF6;
    static const char tr[] = W(1, 1000, 72) W(1, 900, 112) W(0, 24, 552) W(0, 24, 552) OFF6;
    static const char bl[] = W(1, 24, 500) W(1, 24, 540) W(1, 60, 300) W(0, 24, 72) OFF6;
    static const char br[] = W(1, 1000, 500) W(1, 1000, 540) W(0, 24, 72) W(0, 24, 72) OFF6;
    static const struct { const char *airy, *key, *layout; airy_diag_pos_t want; int level; } k[] = {
        {"diag=1\ndiag_v3=1\n", "layout_0_0", tl, AIRY_DIAG_POS_TOP_LEFT, 0},
        {"diag=1\ndiag_v3=1\n", "layout_0_0", tr, AIRY_DIAG_POS_TOP_RIGHT, 0},
        {"diag=1\ndiag_v3=1\n", "layout_0_0", bl, AIRY_DIAG_POS_BOTTOM_LEFT, 0},
        {"diag=1\ndiag_v3=1\ndiag_level=2\n", "layout_2_0", br, AIRY_DIAG_POS_BOTTOM_RIGHT, 2},
        {"diag=1\ndiag_v3=1\n", "layout_0_1", bl, AIRY_DIAG_POS_TOP_RIGHT, 0},                /* the other ratio's: not in use */
        {"diag=1\ndiag_v3=1\ndiag_pos=2\n", "layout_0_0", tr, AIRY_DIAG_POS_BOTTOM_LEFT, 0},  /* a corner was chosen: it stays */
        {"diag=1\ndiag_v3=1\ndiag_pos=9\n", "layout_0_0", tl, AIRY_DIAG_POS_TOP_LEFT, 0},
        {"diag=1\n", "layout_0_0", bl, AIRY_DIAG_POS_TOP_RIGHT, 0},                           /* the layout was never switched on */
        {"diag_v3=1\n", "layout_0_0", "1,24,72", AIRY_DIAG_POS_TOP_RIGHT, 0},                 /* damaged: the default */
        {"diag_v3=1\n", "layout_0_0", "99999999999999999999,1", AIRY_DIAG_POS_TOP_RIGHT, 0},
        {"diag_v3=1\n", "layout_0_0", OFF6 OFF6, AIRY_DIAG_POS_TOP_RIGHT, 0},
        {"diag_v3=1\n", "layout_0_0", "", AIRY_DIAG_POS_TOP_RIGHT, 0},
    };
    for (unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        FILE *f = fopen(ini, "w");
        assert(f);
        fprintf(f, "[osd]\nembedded_mode=1\n[airy]\n%s", k[i].airy);
        fclose(f);
        assert(ini_puts("airy_v3", k[i].key, k[i].layout, ini));    /* as the older version wrote it: in quotes, for the ';' */
        airy_setting_t s;
        airy_settings_load(&s, ini);
        assert(s.diag_pos == k[i].want && (int)s.diag_level == k[i].level);
        /* Reading changes nothing; a corner chosen now holds, the old keys stay. */
        char kept[512];
        assert(ini_getl("airy", "diag_pos", -1, ini) == (strstr(k[i].airy, "diag_pos=2") ? 2 : strstr(k[i].airy, "diag_pos=9") ? 9 : -1));
        for (int p = 0; p < AIRY_DIAG_POS_COUNT; p++) {
            assert(airy_settings_put_diag_pos(&s, p, ini));
            airy_setting_t again;
            airy_settings_load(&again, ini);
            assert((int)again.diag_pos == p);
        }
        ini_gets("airy_v3", k[i].key, "", kept, sizeof(kept), ini);
        assert(!strcmp(kept, k[i].layout));
    }
    remove(ini);
#undef W
#undef OFF6
}

static void test_invalid_stored_values(void) {
    write_file("[airy]\nprofile=7\ntheme=-3\ndiag=5\ndiag_level=9\ndiag_pos=4\ncanopy_hybrid=2\n[osd]\norbit=2\n");
    airy_setting_t s;
    airy_settings_load(&s, ini);
    assert(s.profile == AIRY_PROFILE_CUSTOM);
    assert(s.theme == AIRY_DEFAULT_THEME);
    assert(!s.diag_enabled); /* only an explicit 1 enables */
    assert(s.diag_level == AIRY_DIAG_COMPACT);
    assert(s.diag_pos == AIRY_DIAG_POS_TOP_RIGHT);
    assert(!s.canopy);
    /* One bad key does not disturb a good one. */
    write_file("[airy]\nprofile=garbage\ntheme=4\n");
    airy_settings_load(&s, ini);
    assert(s.theme == AIRY_THEME_RED);
    assert(s.profile == AIRY_PROFILE_CUSTOM); /* V0.6.1: default, not Freestyle */
    /* AIRYFIRM V0.6.1 regression (AF-07): partial numbers selected another
     * preset in V0.6 ("abc" -> Freestyle, "2abc" -> Clean, "0x3" -> White). */
    const char *bad[] = {"abc", "2abc", "1.5", "0x3", "+", "-", " ", "1 2", "99999999999999999999"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        char text[160];
        snprintf(text, sizeof(text),
                 "[airy]\nprofile=%s\ntheme=%s\ndiag=%s\ndiag_level=%s\ndiag_pos=%s\n",
                 bad[i], bad[i], bad[i], bad[i], bad[i]);
        write_file(text);
        airy_settings_load(&s, ini);
        assert(s.profile == AIRY_PROFILE_CUSTOM);
        assert(s.theme == AIRY_DEFAULT_THEME);
        assert(!s.diag_enabled);
        assert(s.diag_level == AIRY_DIAG_COMPACT);
        assert(s.diag_pos == AIRY_DIAG_POS_TOP_RIGHT);
    }
    /* Whole numbers, with surrounding spaces, still load. */
    write_file("[airy]\nprofile= 1 \ntheme=3\ndiag=1\ndiag_level=2\ndiag_pos=-0\n");
    airy_settings_load(&s, ini);
    assert(s.profile == AIRY_PROFILE_RACE && s.theme == AIRY_THEME_WHITE && s.diag_enabled);
    assert(s.diag_level == AIRY_DIAG_ADVANCED && s.diag_pos == AIRY_DIAG_POS_TOP_LEFT);
    long v;
    assert(airy_parse_long_strict("42", &v) && v == 42);
    assert(airy_parse_long_strict(" -7 ", &v) && v == -7);
    assert(!airy_parse_long_strict("7x", &v) && !airy_parse_long_strict("", &v));
    assert(!airy_parse_long_strict(NULL, &v));
    /* Missing file: defaults, no crash. */
    unlink(ini);
    airy_settings_load(&s, ini);
    assert(s.profile == AIRY_PROFILE_CUSTOM && !s.diag_enabled);
    airy_settings_load(&s, NULL);
    assert(s.theme == AIRY_DEFAULT_THEME);
}

int main(void) {
    snprintf(ini, sizeof(ini), "/tmp/airy_test_%d.ini", (int)getpid());
    test_custom_is_original();
    test_critical_never_hidden_by_presets();
    test_presets();
    test_warning_visibility();
    test_invalid_inputs();
    test_repeated_switching_is_stateless();
    test_migration_and_persistence();
    test_old_canopy_files();
    test_old_diag_layout();
    test_invalid_stored_values();
    unlink(ini);
    puts("test_profiles: all checks passed");
    return 0;
}
