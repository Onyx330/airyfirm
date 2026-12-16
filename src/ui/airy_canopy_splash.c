#include "airy_canopy_splash.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <lvgl/lvgl.h>
#include <log/log.h>
#include "core/app_state.h"
#include "core/settings.h"
#include "driver/dm5680.h"
#include "platform/paths.h"

static lv_obj_t *veil,*message,*subtitle,*loader,*bar;
static bool finished,transitioning;
static uint32_t shown_at;
static unsigned choice;

static bool video_ready(void) {
#ifdef EMULATOR_BUILD
    if(getenv("AIRY_CANOPY_TEST_NO_SIGNAL")) return false;
#endif
    return rx_status[0].rx_valid || rx_status[1].rx_valid;
}

unsigned airy_canopy_message_index(uint32_t entropy) { return entropy % 3u; }

static void finished_anim(lv_anim_t *a) {
    (void)a;
    if(veil) lv_obj_del(veil);
    lv_img_cache_set_size(0);
    veil=NULL; finished=true; transitioning=false;
}
static void fade(void *obj,int32_t value) { lv_obj_set_style_opa(obj,(lv_opa_t)value,0); }

void airy_canopy_splash_init(void) {
    uint32_t entropy=(uint32_t)time(NULL) ^ ((uint32_t)getpid()<<16);
    FILE *f=fopen("/dev/urandom","rb");
    if(f) { uint32_t v; if(fread(&v,sizeof(v),1,f)==1) entropy=v; fclose(f); }
    choice=airy_canopy_message_index(entropy);
#ifdef EMULATOR_BUILD
    /* Deterministic visual checks; production always uses session entropy. */
    const char *forced=getenv("AIRY_CANOPY_TEST_MESSAGE");
    if(forced && forced[0]>='0' && forced[0]<='2' && !forced[1])
        choice=(unsigned)(forced[0]-'0');
#endif
}

static void create_splash(void) {
    int w=lv_disp_get_hor_res(NULL),h=lv_disp_get_ver_res(NULL);
    veil=lv_obj_create(lv_layer_top());
    lv_obj_set_size(veil,w,h); lv_obj_set_pos(veil,0,0);
    lv_obj_set_style_bg_color(veil,lv_color_hex(0x08090c),0);
    lv_obj_set_style_bg_opa(veil,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(veil,0,0);
    lv_obj_set_style_pad_all(veil,0,0);
    lv_obj_clear_flag(veil,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);

    char path[320];
#ifdef EMULATOR_BUILD
    const char *override=getenv("AIRY_CANOPY_BG");
    if(override && *override) snprintf(path,sizeof(path),"%s",override);
    else
#endif
    snprintf(path,sizeof(path),"%s/AIRYFIRM/background.png",path_extsd());
    struct stat st;
    /* The original 2560x1440 PNG takes too long in LVGL's software decoder
     * on the emulator. Keep the waiting screen responsive until a bounded,
     * display-sized asset has been validated on BoxPro hardware. */
    if(!video_ready() && stat(path,&st)==0 && st.st_size>0 && st.st_size<2000000) {
        char lvpath[325]; snprintf(lvpath,sizeof(lvpath),"A:%s",path);
        lv_img_header_t header;
        if(lv_img_decoder_get_info(lvpath,&header)==LV_RES_OK &&
           header.w<=1280 && header.h<=720) {
            /* LVGL's default zero-entry cache would decode on every refresh.
             * Retain one decoded frame only while the boot veil exists. */
            lv_img_cache_set_size(1);
            lv_obj_t *img=lv_img_create(veil);
            lv_img_set_src(img,lvpath);
            lv_img_set_zoom(img,w==1920?384:256);
            lv_obj_align(img,LV_ALIGN_CENTER,0,0);
            LOGI("AIRY CANOPY background: %s",path);
        }
    }
    message=lv_label_create(veil);
    lv_label_set_recolor(message,true);
    static const char *const lines[]={
        "#E52535 I BELIEVE# IN YOU",
        "YOU ARE #E52535 THE BIRD#",
        "#E52535 FLYING TODAY?# BRRRRR"
    };
    lv_label_set_text(message,lines[choice]);
    lv_obj_set_width(message,w-40);
    lv_label_set_long_mode(message,LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(message,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_style_text_font(message,&lv_font_montserrat_48,0);
    lv_obj_set_style_text_color(message,lv_color_white(),0);
    lv_obj_set_style_shadow_color(message,lv_color_black(),0);
    lv_obj_set_style_shadow_width(message,12,0);
    lv_obj_set_style_shadow_opa(message,LV_OPA_COVER,0);
    lv_obj_align(message,LV_ALIGN_CENTER,0,-32);
    subtitle=lv_label_create(veil);
    lv_label_set_text(subtitle,"inspired by fpvOS");
    lv_obj_set_style_text_color(subtitle,lv_color_white(),0);
    lv_obj_set_style_text_font(subtitle,w>=1920?&lv_font_montserrat_24:&lv_font_montserrat_16,0);
    lv_obj_align_to(subtitle,message,LV_ALIGN_OUT_BOTTOM_MID,0,10);
    loader=lv_obj_create(veil);
    lv_obj_set_size(loader,w>=1920?240:160,4);
    lv_obj_set_style_bg_color(loader,lv_color_white(),0);
    lv_obj_set_style_border_width(loader,0,0); lv_obj_set_style_pad_all(loader,0,0);
    lv_obj_align_to(loader,subtitle,LV_ALIGN_OUT_BOTTOM_MID,0,22);
    bar=lv_obj_create(loader);
    lv_obj_set_size(bar,w>=1920?60:40,4);
    lv_obj_set_style_bg_color(bar,lv_color_hex(0xE52535),0);
    lv_obj_set_style_border_width(bar,0,0); lv_obj_set_style_pad_all(bar,0,0);
    lv_anim_t anim; lv_anim_init(&anim);
    lv_anim_set_var(&anim,bar); lv_anim_set_exec_cb(&anim,(lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_values(&anim,0,w>=1920?180:120);
    lv_anim_set_time(&anim,1100); lv_anim_set_repeat_count(&anim,LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_playback_time(&anim,1100); lv_anim_start(&anim);
    shown_at=lv_tick_get();
}

void airy_canopy_splash_update(void) {
    if(finished || g_setting.airy.profile!=AIRY_PROFILE_CANOPY || !g_setting.airy.canopy_boot) return;
    if(!veil) {
        if(g_app_state==APP_STATE_VIDEO) create_splash();
        return;
    }
    if(g_app_state!=APP_STATE_VIDEO) {
        lv_anim_del(bar,NULL);
        lv_obj_del(veil); lv_img_cache_set_size(0); veil=NULL; finished=true; return;
    }
    if(!transitioning && lv_tick_elaps(shown_at)>600 &&
       video_ready()) {
        transitioning=true;
        lv_anim_del(bar,NULL);
        lv_anim_t anim; lv_anim_init(&anim);
        lv_anim_set_var(&anim,veil); lv_anim_set_exec_cb(&anim,fade);
        lv_anim_set_values(&anim,255,0); lv_anim_set_time(&anim,380);
        lv_anim_set_ready_cb(&anim,finished_anim); lv_anim_start(&anim);
    }
}
