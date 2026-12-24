#include "core/airy_metrics.h"
#include "core/airy_v3_format.h"
#include "core/airy_video_stats.h"
#include "core/airy_layout.h"
#include "core/airy_canopy_layout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <minIni.h>

static void transitions(void) {
    airy_transition_t t={.previous=-1};
    airy_transition_update(&t,0,100); assert(t.losses==0);
    airy_transition_update(&t,1,200);
    airy_transition_update(&t,0,300); assert(t.losses==1);
    airy_transition_update(&t,0,400); assert(t.losses==1);
    airy_transition_update(&t,1,600); assert(t.total_ms==300 && t.longest_ms==300);
    airy_transition_update(&t,-1,700); airy_transition_update(&t,0,800); assert(t.losses==1);
    airy_transition_update(&t,1,900); assert(t.total_ms==300);
    airy_transition_update(&t,0,1000); airy_transition_update(&t,1,500); assert(t.previous==-1);
    assert(!airy_fresh(0,100)); assert(!airy_fresh(300,200)); assert(!airy_fresh(100,2000));
    assert(airy_fresh(100,1600));
    double p; assert(!airy_cpu_delta(0,0,0,0,&p));
    assert(!airy_cpu_delta(2,1,3,1,&p)); assert(!airy_cpu_delta(10,11,0,0,&p));
    assert(airy_cpu_delta(1000,600,500,300,&p) && p==40);
}
static void metrics(void) {
    airy_metrics_t m; uint8_t r0[]={101,102,7,0x11},r1[]={201,202,8,0x01},v=1;
    airy_metrics_enable(true);
    for(uint64_t now=10000;now<80000;now+=250) {
        airy_metrics_rx(0,0,r0,now); airy_metrics_rx(1,0,r1,now);
        airy_metrics_rx(0,1,&v,now); airy_metrics_rx(1,1,&v,now);
        airy_metrics_sample(true,8,true,now);
    }
    airy_metrics_snapshot(&m); assert(m.count==AIRY_HISTORY);
    airy_history_t *h=&m.history[(m.head+AIRY_HISTORY-1)%AIRY_HISTORY];
    assert(h->rssi[0]==101 && h->rssi[1]==102 && h->rssi[2]==201 && h->rssi[3]==202);
    int lo,hi; double avg; unsigned count;
    airy_rssi_stats(&m,2,79750,&lo,&avg,&hi,&count); assert(count && lo==201 && hi==201 && avg==201);
    airy_metrics_sample(true,8,true,90000); airy_metrics_snapshot(&m);
    h=&m.history[(m.head+AIRY_HISTORY-1)%AIRY_HISTORY]; assert(h->rssi[0]==-1 && h->valid==-1);
    assert(m.signal.losses==0); /* stale is not observed loss */
    airy_metrics_osd(0); airy_metrics_osd(1); airy_metrics_osd(2); airy_metrics_snapshot(&m);
    assert(m.osd_ok==1 && m.osd_crc_errors==1 && m.osd_length_errors==1);
}
static void layout(void) {
    char path[256]; const char *tmp=getenv("TMPDIR"); if(!tmp) tmp=".";
    snprintf(path,sizeof(path),"%s/airy-v3-test-%lu.ini",tmp,(unsigned long)airy_mono_ms());
    airy_layout_t a,b;
    for(int level=0;level<3;level++) for(int r=0;r<2;r++) {
        airy_layout_default(&a,level,r); a.widget[2].x=300+level*10; a.widget[2].font=2;
        assert(airy_layout_save(&a,level,r,path)); airy_layout_load(&b,level,r,path); assert(memcmp(&a,&b,sizeof(a))==0);
    }
    airy_widget_t w={1,-300,9999,9999,99,-1,99,1}; airy_layout_clamp(&w,true);
    assert(w.x>=168 && w.x+w.width<=1112 && w.y+72<=712 && w.opacity==0 && w.font==2);
    ini_puts("airy_v3","layout_0_0","9999999999999999999999999999999999999",path);
    airy_layout_load(&a,0,false,path); airy_layout_default(&b,0,false); assert(!memcmp(&a,&b,sizeof(a)));
    assert(!airy_layout_save(&a,0,0,"/nonexistent/airy.ini"));
    remove(path);
}
static void canopy_layout(void) {
    char path[256]; const char *tmp=getenv("TMPDIR"); if(!tmp) tmp=".";
    snprintf(path,sizeof(path),"%s/airy-canopy-test-%lu.ini",tmp,(unsigned long)airy_mono_ms());
    airy_canopy_layout_t a,b;
    airy_canopy_layout_default(&a,true);
    assert(a.panel[0].x<100 && a.panel[1].x+a.panel[1].width>1200);
    a.panel[0].x=40; a.panel[1].opacity=128; a.panel[0].enabled=0;
    assert(airy_canopy_layout_save(&a,true,path));
    airy_canopy_layout_load(&b,true,path); assert(!memcmp(&a,&b,sizeof(a)));
    airy_canopy_layout_default(&a,false);
    assert(airy_canopy_layout_save(&a,false,path));
    airy_canopy_layout_load(&b,false,path); assert(!memcmp(&a,&b,sizeof(a)));
    airy_canopy_layout_load(&b,true,path); assert(b.panel[0].x==40);
    airy_widget_t w={1,-300,9000,9000,20,-10,0,0};
    airy_canopy_layout_clamp(&w);
    assert(w.x==8 && w.y==512 && w.x+w.width<=1272 && w.opacity==32);
    ini_puts("airy_canopy","layout_43","broken",path);
    airy_canopy_layout_load(&b,true,path); airy_canopy_layout_default(&a,true);
    assert(!memcmp(&a,&b,sizeof(a)));
    remove(path);
}
static void format(void) {
    airy_diag_snapshot_t s; airy_diag_snapshot_init(&s);
    airy_metrics_t m={0}; char out[1536];
    for(int source=0;source<=AIRY_SRC_OTHER;source++) {
        s.source=source;
        for(int tab=0;tab<AIRY_TABS;tab++) for(int p=0;p<2;p++) {
            airy_v3_page(tab,p,&s,&m,100,out,sizeof(out)); assert(strlen(out)<sizeof(out));
            for(size_t n=1;n<80;n++) { char b[81]; memset(b,0x55,sizeof(b)); airy_v3_page(tab,p,&s,&m,100,b,n); assert(b[n-1]==0 || strlen(b)<n); assert(b[n]==0x55); }
        }
    }
    airy_v3_widget(AW_RX,&s,&m,100,out,sizeof(out)); assert(!strcmp(out,"LIVE RX Mbps: N/A"));
    airy_v3_widget(AW_FPS,&s,&m,100,out,sizeof(out)); assert(!strcmp(out,"VI FPS: N/A"));
    puts("V3: transitions, stale data, mapping, ring, CPU, persistence, bounds, N/A PASS");
}
/* Text laid out as disp_sys_show prints it (strings of mkapp/app/ko/disp.ko). */
static void video_rates(void) {
    uint64_t n=7;
    assert(airy_disp_parse("screen 0:\nde_rate 432000000 hz, ref_fps:60\nmgr0: 1280x720\n\tvdpo output mode(5)\tfps:60.6\t1280x 720\n\terr:0\tskip:3\tirq:123456789012\tvsync:0\tvsync_skip:0\t\n",&n) && n==123456789012ull);
    n=7;
    assert(!airy_disp_parse("",&n) && !airy_disp_parse("screen 0:\n\terr:0\tirq:5\n",&n));
    assert(!airy_disp_parse("\tvdpo output mode(5)\tfps:60.6",&n) && !airy_disp_parse("vdpo output irq:x",&n) && n==7);
    assert(airy_rate(100,1000,190,2000)==90 && airy_rate(0,0,90,1000)==-1);       /* no first sample */
    assert(airy_rate(100,1000,90,2000)==-1 && airy_rate(1,2000,9,1000)==-1);      /* restarted, clock stepped */
    assert(airy_rate(1,1000,9,1100)==-1 && airy_rate(1,1000,9,9000)==-1);         /* too short, too old */
    airy_encstat_t e={0}; char line[96]; uint64_t at; double fps,mbps; unsigned lines=0;
    for(unsigned i=0;i<=270;i++) if(airy_encstat_frame(&e,47222,5000+i*1000/90,line,sizeof(line))) {
        lines++; assert(airy_encstat_parse(line,&at,&fps,&mbps));
        assert(fps>89 && fps<91 && mbps>33 && mbps<35 && at>=6000);
    }
    assert(lines==3);
    assert(!airy_encstat_parse("",&at,&fps,&mbps) && !airy_encstat_parse("1 2 3",&at,&fps,&mbps));
    assert(!airy_encstat_parse("6000 90 4250000 100",&at,&fps,&mbps)); /* cut short: 100 of 1000 */
    assert(!airy_encstat_parse("6000 90 4250000 0\n",&at,&fps,&mbps));
    /* On screen: a rate only when it is fresh, N/A otherwise. */
    airy_diag_snapshot_t s; airy_diag_snapshot_init(&s); airy_metrics_t m={0}; char out[1536];
    m.system.at=9000; m.system.display_fps=59.94; m.system.encode_fps=-1; m.system.encode_mbps=-1;
    airy_v3_page(2,0,&s,&m,9500,out,sizeof(out)); assert(strstr(out,"OSD Output FPS: 59.9") && strstr(out,"DVR Encode FPS: N/A (not recording)"));
    airy_v3_page(2,0,&s,&m,99000,out,sizeof(out)); assert(strstr(out,"OSD Output FPS: N/A"));
    m.system.encode_fps=89.9; m.system.encode_mbps=34;
    airy_v3_page(5,0,&s,&m,9500,out,sizeof(out)); assert(strstr(out,"Encode FPS: 89.9") && strstr(out,"Encode Mbps: 34.0 (file, not RX)"));
    puts("V3: measured display and encoder rates PASS");
}
int main(void) { video_rates(); transitions(); metrics(); layout(); canopy_layout(); format(); return 0; }
