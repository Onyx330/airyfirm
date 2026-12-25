#include "core/airy_metrics.h"
#include "core/airy_v3_format.h"
#include "core/airy_video_stats.h"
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
    /* The SoC's own sensor: millidegrees, or whole degrees of a vendor kernel. */
    assert(airy_soc_temp_parse("cpu_thermal_zone\n","53210\n")==532 && airy_soc_temp_parse("cpu-thermal\n","53\n")==530);
    assert(airy_soc_temp_parse("ddr_thermal\n","53210\n")==-1 && airy_soc_temp_parse("cpu\n","")==-1 && airy_soc_temp_parse("cpu","5x")==-1);
    assert(airy_soc_temp_parse("cpu","0\n")==-1 && airy_soc_temp_parse("cpu","-5000\n")==-1 && airy_soc_temp_parse("cpu","999\n")==-1);
    /* On screen: a rate only when it is fresh, N/A otherwise. */
    airy_diag_snapshot_t s; airy_diag_snapshot_init(&s); airy_metrics_t m={0}; char out[1536];
    m.system.at=9000; m.system.display_fps=59.94; m.system.soc_decic=-1;
    airy_v3_page(2,0,&s,&m,9500,out,sizeof(out)); assert(strstr(out,"OSD Output FPS: 59.9"));
    airy_v3_page(5,0,&s,&m,9500,out,sizeof(out)); assert(strstr(out,"SoC TEMP N/A"));
    m.system.soc_decic=532;
    airy_v3_page(5,0,&s,&m,9500,out,sizeof(out)); assert(strstr(out,"SoC 53.2 C"));
    airy_v3_page(2,0,&s,&m,99000,out,sizeof(out)); assert(strstr(out,"OSD Output FPS: N/A"));
    airy_v3_page(5,0,&s,&m,99000,out,sizeof(out)); assert(strstr(out,"SoC TEMP N/A"));
    puts("V3: measured display rate and SoC temperature PASS");
}
static bool any(const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,const char *what) {
    char out[1536];
    for(int tab=0;tab<AIRY_TABS;tab++) for(int p=0;p<2;p++) { airy_v3_page(tab,p,s,m,now,out,sizeof(out)); if(strstr(out,what)) return true; }
    return false;
}
/* All readings there, while it records: nothing of the recorder on any page,
 * no bitrate and no latency number, and what is known is what was put in. */
static void contents(void) {
    static airy_metrics_t m; memset(&m,0,sizeof(m)); const uint64_t now=500000; char out[1536];
    airy_diag_snapshot_t s; airy_diag_snapshot_init(&s);
    s.source=AIRY_SRC_HDZERO; s.rec_active=true; strcpy(s.channel,"R1"); s.channel_mhz=5658; s.bw_narrow=0;
    s.cam_reported=true; s.cam_mode=3; s.vtx_temp_raw=0x84; s.goggle_temp_decic=415; s.input_mv=7920; s.input_cells=2; s.fan_level=5; s.fan_auto=true;
    m.sampled_at=m.config_at=m.sensor_at=m.osd_at=m.osd_rate_at=now-100; m.osd_rate=18; memcpy(m.fc,"BTFL",5); m.temperature=415; m.temperature_peak=430; m.input_mv_low=7610;
    for(int i=0;i<2;i++) { m.rx[i]=(airy_rx_t){.rssi={81,79},.dlq=7+i,.status=(uint8_t)!i,.valid=1,.version=3}; m.rx[i].rssi_at=m.rx[i].valid_at=m.rx[i].version_at=m.rx[i].vtx_at=now-100; }
    for(int i=0;i<30;i++) m.history[i]=(airy_history_t){.at=now-100-(29-i)*250,.rssi={81,79,70,66},.dlq={i==20?2:7,8},.vlq=i==22?3:8,.valid=1,.lock=1};
    m.history[30]=(airy_history_t){.at=now-11000,.rssi={1,1,1,1},.dlq={0,0},.vlq=0,.valid=1,.lock=1};
    m.head=30; m.count=31;
    m.system=(airy_system_t){.available=true,.cpu=23.1,.process_cpu=12,.load=.5,.uptime=60,.process_uptime=50,.mem_total=120000,.mem_available=60000,.rss=30000,.threads=20,.cpu_khz=1200000,.at=now-100,.display_fps=59.9,.soc_decic=530};
    static const char *const never[]={"DVR","REC","Record","Encode","ncode"," SD ","\nSD","WRITE","Mux","bitrate","MB/s","VI "};
    for(unsigned i=0;i<sizeof(never)/sizeof(never[0]);i++) assert(!any(&s,&m,now,never[i]));
    airy_v3_page(0,0,&s,&m,now,out,sizeof(out));
    assert(strstr(out,"LIVE RX Mbps: N/A\n") && strstr(out,"LIVE LATENCY ms: N/A\n") && strstr(out,"Video 540p90 16:9 (reported)") && strstr(out,"DLQ R0 7 R1 8") && strstr(out,"VLQ 8/8"));
    assert(strstr(out,"LATENCY LOCK ON") && strstr(out,"INPUT 7.92 V | 2S 3.96 V") && strstr(out,"BOX  41.5 C") && strstr(out,"CPU  23.1%"));
    airy_v3_page(1,1,&s,&m,now,out,sizeof(out)); assert(strstr(out,"R0 video OK YES") && strstr(out,"R1 video OK NO") && strstr(out,"R0 valid 1 | DLQ 7/8"));
    airy_v3_page(3,0,&s,&m,now,out,sizeof(out)); assert(strstr(out,"10s lowest DLQ R0 2 R1 8") && strstr(out,"10s lowest VLQ 3"));   /* 11 s ago does not count */
    airy_v3_page(5,0,&s,&m,now,out,sizeof(out)); assert(strstr(out,"VTX TEMP level 4/8") && strstr(out,"Fan command 5 /10 | AUTO") && strstr(out,"INPUT lowest 7.61 V") && strstr(out,"BOX peak 43.0 C"));
    /* Every number of the link goes when it is old, and with the source. */
    airy_v3_page(0,0,&s,&m,now+5000,out,sizeof(out)); assert(strstr(out,"DLQ R0 N/A R1 N/A") && strstr(out,"VLQ N/A\n") && strstr(out,"LATENCY LOCK N/A") && strstr(out,"Video N/A") && strstr(out,"CPU N/A"));
    airy_v3_page(3,0,&s,&m,now+5000,out,sizeof(out)); assert(strstr(out,"10s lowest VLQ N/A"));
    s.source=AIRY_SRC_ANALOG; airy_v3_page(1,1,&s,&m,now,out,sizeof(out)); assert(strstr(out,"R0 video OK N/A") && strstr(out,"R0 valid N/A"));
    /* A mode nobody reported is not one (AF-08). */
    s.source=AIRY_SRC_HDZERO; s.cam_reported=false; assert(!any(&s,&m,now,"540p90"));
    puts("V3: seven pages, nothing of the recorder, no invented numbers PASS");
}
int main(void) { video_rates(); transitions(); metrics(); canopy_layout(); format(); contents(); return 0; }
