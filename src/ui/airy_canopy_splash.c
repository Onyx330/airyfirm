#include "airy_canopy_splash.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <lvgl/lvgl.h>
#include <log/log.h>
#include "core/airy_canopy_hud.h"
#include "core/app_state.h"
#include "core/osd.h"
#include "core/settings.h"
#include "driver/dm5680.h"
#include "driver/screen.h"
#include "platform/paths.h"
#include "ui/page_common.h"

static lv_obj_t *veil,*title,*loader,*bar;
static uint32_t *title_pixels;
static bool finished,transitioning;
/* How long the boot screen has really been on screen. Only turns of the UI loop
 * with the panel lit count, each for at most TURN_MS: a source switch holds the
 * loop for seconds, and when the drone's picture arrives its camera mode power
 * cycles the panel while the loop runs on. By the clock alone the boot screen
 * was over before anyone saw it, depending on when the signal came. */
#define SEEN_MS 1500
#define TURN_MS 150
static uint32_t seen_ms,last_turn;
static unsigned choice;

static bool video_ready(void) {
    /* rx_valid is the HDZero receiver's flag: it never comes on analog, AV or
     * HDMI, where the veil would stay over a live picture. */
    if(g_source_info.source!=SOURCE_HDZERO) return true;
#ifdef EMULATOR_BUILD
    if(getenv("AIRY_CANOPY_TEST_NO_SIGNAL")) return false;
    /* The signal comes this many ms after the boot screen could first be up. */
    const char *at=getenv("AIRY_CANOPY_TEST_SIGNAL_MS");
    if(at) { static uint32_t t0; if(!t0) t0=lv_tick_get()|1u; if(lv_tick_elaps(t0)<(uint32_t)atoi(at)) return false; }
#endif
    return rx_status[0].rx_valid || rx_status[1].rx_valid;
}

unsigned airy_canopy_message_index(uint32_t entropy) { return entropy % 3u; }

static void free_title(void) {
    free(title_pixels);
    title_pixels=NULL;
}

static void finished_anim(lv_anim_t *a) {
    (void)a;
    if(veil) lv_obj_del(veil);
    free_title();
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
    /* The title in the Canopy's own face (Chakra Petch, the HUD atlas) over a
     * soft dark band, so it reads over any landscape. */
    static const char *const lines[][2]={
        {"I BELIEVE"," IN YOU"},
        {"YOU ARE ","THE BIRD"},
        {"FLYING TODAY?"," BRRRRR"}
    };
    static const bool red_first[]={true,false,true};
    const int band_h=h*30/100, band_y=(h-band_h)/2;
    title_pixels=calloc((size_t)w*band_h,sizeof(uint32_t));
    if(title_pixels) {
        airy_canopy_surface_t surf={0,band_y,w,band_h,title_pixels};
        const float px=h*64.0f/720.0f, sub=h*19.0f/720.0f;
        for(int y=0;y<band_h;y++) {
            float t=(float)(y-band_h/2)/(band_h/2.0f); if(t<0) t=-t;
            const uint32_t a=(uint32_t)(0.62f*(1.0f-t*t)*255.0f);
            for(int x=0;x<w;x++) title_pixels[(size_t)y*w+x]=(a<<24)|0x08090Cu;
        }
        const char *const *line=lines[choice];
        const float w0=airy_canopy_flat_text_width(line[0],px), w1=airy_canopy_flat_text_width(line[1],px);
        const float x0=(w-(w0+w1))/2.0f, base=band_y+band_h/2.0f+px*0.18f;
        for(int pass=0;pass<2;pass++) {
            const float o=pass?0.0f:h*2.0f/720.0f;
            const uint32_t c0=pass?(red_first[choice]?0xE52535u:0xFFFFFFu):0x000000u;
            const uint32_t c1=pass?(red_first[choice]?0xFFFFFFu:0xE52535u):0x000000u;
            airy_canopy_draw_flat_text(&surf,line[0],x0+o,base+o,px,c0,pass?1.0f:0.55f);
            airy_canopy_draw_flat_text(&surf,line[1],x0+w0+o,base+o,px,c1,pass?1.0f:0.55f);
        }
        const char *credit="inspired by fpvOS";
        airy_canopy_draw_flat_text(&surf,credit,(w-airy_canopy_flat_text_width(credit,sub))/2.0f,
                                   base+px*0.62f,sub,0xFFFFFFu,0.9f);
        title=lv_canvas_create(veil);
        lv_canvas_set_buffer(title,title_pixels,w,band_h,LV_IMG_CF_TRUE_COLOR_ALPHA);
        lv_obj_set_pos(title,0,band_y);
    }
    loader=lv_obj_create(veil);
    lv_obj_set_size(loader,w>=1920?240:160,4);
    lv_obj_set_style_bg_color(loader,lv_color_white(),0);
    lv_obj_set_style_border_width(loader,0,0); lv_obj_set_style_pad_all(loader,0,0);
    lv_obj_align(loader,LV_ALIGN_CENTER,0,h*30/100/2+h/36);
    bar=lv_obj_create(loader);
    lv_obj_set_size(bar,w>=1920?60:40,4);
    lv_obj_set_style_bg_color(bar,lv_color_hex(0xE52535),0);
    lv_obj_set_style_border_width(bar,0,0); lv_obj_set_style_pad_all(bar,0,0);
    lv_anim_t anim; lv_anim_init(&anim);
    lv_anim_set_var(&anim,bar); lv_anim_set_exec_cb(&anim,(lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_values(&anim,0,w>=1920?180:120);
    lv_anim_set_time(&anim,1100); lv_anim_set_repeat_count(&anim,LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_playback_time(&anim,1100); lv_anim_start(&anim);
    last_turn=lv_tick_get();
    LOGI("AIRY boot screen: up");
}

static void drop(void) {
    if(!veil) return;
    lv_anim_del(bar,NULL); lv_anim_del(veil,NULL);
    lv_obj_del(veil); free_title(); lv_img_cache_set_size(0);
    veil=NULL; transitioning=false;
}
bool airy_canopy_splash_covers(void) { return veil && !transitioning; }
bool airy_canopy_splash_dismiss(void) {
    if(!veil) return false;
    drop(); finished=true;
    return true;
}
void airy_canopy_splash_update(void) {
    if(finished || !g_setting.airy.canopy || !g_setting.airy.canopy_boot) return;
    if(!veil) {
        if(g_app_state==APP_STATE_VIDEO) create_splash();
        return;
    }
    if(g_app_state!=APP_STATE_VIDEO) {
        /* Left before it was really seen (the source selection at power-on goes
         * in and out of the video view): it is still due at the next entry. */
        drop(); finished=seen_ms>=SEEN_MS; return;
    }
    const uint32_t turn=lv_tick_elaps(last_turn);
    last_turn=lv_tick_get();
    const bool lit=screen_panel_lit();
    if(lit) seen_ms+=turn>TURN_MS?TURN_MS:turn;
    /* A flat battery or an overheating goggle does not wait for the signal. */
    if(seen_ms>=SEEN_MS && osd_goggle_warning_on()) { drop(); finished=true; return; }
    if(!transitioning && lit && seen_ms>=SEEN_MS && video_ready()) {
        LOGI("AIRY boot screen: over after %u ms on a lit panel",(unsigned)seen_ms);
        transitioning=true;
        lv_anim_del(bar,NULL);
        lv_anim_t anim; lv_anim_init(&anim);
        lv_anim_set_var(&anim,veil); lv_anim_set_exec_cb(&anim,fade);
        lv_anim_set_values(&anim,255,0); lv_anim_set_time(&anim,380);
        lv_anim_set_ready_cb(&anim,finished_anim); lv_anim_start(&anim);
    }
}
