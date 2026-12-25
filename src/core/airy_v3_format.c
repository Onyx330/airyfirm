#include "airy_v3_format.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#ifndef AIRY_BUILD_COMMIT
#define AIRY_BUILD_COMMIT "host-test / unavailable"
#define AIRY_BUILD_TIME "unavailable"
#endif

/* Diagnostics is about the link, the receiver, the picture and the goggle. The
 * recorder has no page and no line here. */
const char *const airy_tab_names[AIRY_TABS]={"OVERVIEW","RF","VIDEO","LINK","SYSTEM","POWER","DEBUG"};
static const char *age(uint64_t at,uint64_t now,char *b,size_t n) {
    if(!at) snprintf(b,n,"Waiting");
    else if(now<at) snprintf(b,n,"N/A clock reset");
    else snprintf(b,n,"%llums%s",(unsigned long long)(now-at),airy_fresh(at,now)?"":" STALE");
    return b;
}
static const char *val(int v,char *b,size_t n) { if(v<0) snprintf(b,n,"N/A"); else snprintf(b,n,"%d",v); return b; }
static const airy_history_t *latest(const airy_metrics_t *m,uint64_t now) {
    if(!m->count || !airy_fresh(m->sampled_at,now)) return NULL;
    return &m->history[(m->head+AIRY_HISTORY-1)%AIRY_HISTORY];
}
static void add(char *o,size_t n,const char *fmt,...) {
    size_t used=strlen(o); if(used>=n) return;
    va_list ap; va_start(ap,fmt); vsnprintf(o+used,n-used,fmt,ap); va_end(ap);
}
typedef struct { const airy_diag_snapshot_t *s; const airy_metrics_t *m; const airy_history_t *h; uint64_t now; char *out; size_t n; bool sys; } view_t;

/* ---- lines more than one page has ---- */
static void ln_mode(const view_t *v) {
    /* What the VTX reported, over a link that is there now. */
    const bool mode=v->s->cam_reported && v->h && v->h->valid==1 && v->s->cam_mode>=0 && v->s->cam_mode<9;
    if(mode) add(v->out,v->n,"Video %s %s (reported)\n",airy_diag_video_mode_name(v->s->cam_mode),v->s->cam_43?"4:3":"16:9");
    else add(v->out,v->n,"Video N/A\n");
}
static void ln_quality(const view_t *v) {
    char a[16],b[16];
    add(v->out,v->n,"DLQ R0 %s R1 %s\n",val(v->h?v->h->dlq[0]:-1,a,sizeof(a)),val(v->h?v->h->dlq[1]:-1,b,sizeof(b)));
    add(v->out,v->n,"VLQ %s%s\n",val(v->h?v->h->vlq:-1,a,sizeof(a)),v->h && v->h->vlq>=0?"/8":"");
}
static void ln_box(const view_t *v) {
    if(v->s->goggle_temp_decic==AIRY_DIAG_TEMP_UNKNOWN) add(v->out,v->n,"BOX TEMP N/A\n");
    else add(v->out,v->n,"BOX %5.1f C%s\n",v->s->goggle_temp_decic/10.0,v->s->overheat?" HOT":"");
}
static void ln_input(const view_t *v) {
    const int mv=v->s->input_mv, c=v->s->input_cells;
    if(mv<=500) add(v->out,v->n,"INPUT N/A\n");
    else if(c>0) add(v->out,v->n,"INPUT %.2f V | %dS %.2f V\n",mv/1000.0,c,mv/1000.0/c);
    else add(v->out,v->n,"INPUT %.2f V\n",mv/1000.0);
}
static void ln_vtx_temp(const view_t *v) {
    char a[16]; const int raw=v->s->vtx_temp_raw;       /* the VTX's level 0..8, not degrees */
    if(v->s->source==AIRY_SRC_HDZERO && (raw&0x80))
        add(v->out,v->n,"VTX TEMP level %s/8%s\n",val((raw&15)>8?8:raw&15,a,sizeof(a)),raw&0x40?" HOT":"");
    else add(v->out,v->n,"VTX TEMP level N/A\n");
}
static void ln_osd_out(const view_t *v) {
    if(v->sys && v->m->system.display_fps>=0) add(v->out,v->n,"OSD Output FPS: %.1f\n",v->m->system.display_fps);
    else add(v->out,v->n,"OSD Output FPS: N/A\n");
}
static void ln_cpu(const view_t *v) {
    if(v->sys && v->m->system.available && v->m->system.cpu>=0) add(v->out,v->n,"CPU %5.1f%%\n",v->m->system.cpu);
    else add(v->out,v->n,"CPU N/A / Waiting\n");
}
static void ln_ram(const view_t *v) {
    if(v->sys && v->m->system.available && v->m->system.mem_available>=0) add(v->out,v->n,"RAM avail %ld MiB\n",v->m->system.mem_available/1024);
    else add(v->out,v->n,"RAM N/A\n");
}
static void ln_channel(const view_t *v) {
    if(v->s->channel[0]) add(v->out,v->n,"CH %s %d MHz | %s (configured)\n",v->s->channel,v->s->channel_mhz,v->s->bw_narrow<0?"BW N/A":v->s->bw_narrow?"NARROW":"WIDE");
    else add(v->out,v->n,"CH N/A\n");
}

/* ---- the seven pages, two views each ---- */
static void overview(const view_t *v,int page) {
    if(!page) {
        add(v->out,v->n,"LIVE RX Mbps: N/A\nLIVE LATENCY ms: N/A\n");
        ln_mode(v); ln_quality(v);
        add(v->out,v->n,"LATENCY LOCK %s\n",!v->h || v->h->lock<0?"N/A":v->h->lock?"ON":"OFF");
        ln_box(v); ln_input(v); ln_cpu(v); ln_osd_out(v);
    } else {
        ln_channel(v);
        if(v->h && v->h->rssi[0]>=0) add(v->out,v->n,"R0 ANT RAW %d / %d\n",v->h->rssi[0],v->h->rssi[1]); else add(v->out,v->n,"R0 ANT RAW N/A\n");
        if(v->h && v->h->rssi[2]>=0) add(v->out,v->n,"R1 ANT RAW %d / %d\n",v->h->rssi[2],v->h->rssi[3]); else add(v->out,v->n,"R1 ANT RAW N/A\n");
        ln_vtx_temp(v); ln_ram(v);
        add(v->out,v->n,"Signal losses %llu | lock losses %llu\n",(unsigned long long)v->m->signal.losses,(unsigned long long)v->m->lock.losses);
    }
}
static void rf(const view_t *v,int page) {
    const airy_metrics_t *m=v->m; char a[64],b[64];
    if(!page) {
        for(int i=0;i<4;i++) {
            int lo,hi; double avg; unsigned count;
            airy_rssi_stats(m,i,v->now,&lo,&avg,&hi,&count);
            add(v->out,v->n,"R%d A%d RAW %s",i/2,i%2,val(v->h?v->h->rssi[i]:-1,a,sizeof(a)));
            if(count) add(v->out,v->n," | 10s %d/%.1f/%d\n",lo,avg,hi);
            else add(v->out,v->n," | min/avg/max N/A\n");
        }
        for(int i=0;i<2;i++) add(v->out,v->n,"R%d RSSI age %s\n",i,age(m->rx[i].rssi_at,v->now,a,sizeof(a)));
        ln_channel(v);
        add(v->out,v->n,"RAW is not dBm");
        return;
    }
    for(int i=0;i<2;i++) {
        const airy_rx_t *r=&m->rx[i];
        add(v->out,v->n,"R%d valid %s | DLQ %s/8\n",i,val(v->h && airy_fresh(r->valid_at,v->now)?!!r->valid:-1,a,sizeof(a)),val(v->h?v->h->dlq[i]:-1,b,sizeof(b)));
        /* DM5680 answer 0x12, status byte: b0 = video OK (driver/dm5680.h). */
        add(v->out,v->n,"R%d video OK %s\n",i,!v->h || !airy_fresh(r->rssi_at,v->now)?"N/A":r->status&1?"YES":"NO");
        add(v->out,v->n,"RX FW %s",r->version_at?val(r->version,a,sizeof(a)):"Waiting");
        if(r->vtx_at) add(v->out,v->n," | VTX type/ver/status %02X/%02X/%02X\n",r->vtx_type,r->vtx_version,r->vtx_status);
        else add(v->out,v->n," | VTX Waiting\n");
        add(v->out,v->n,"VTX report age %s\n",age(r->vtx_at,v->now,a,sizeof(a)));
    }
    add(v->out,v->n,"TX power: N/A (no verified power report)\nVTX config age %s",age(m->config_at,v->now,a,sizeof(a)));
}
static void video(const view_t *v,int page) {
    static const int fps[]={50,60,30,90,60,60,90,30,24};
    const airy_diag_snapshot_t *s=v->s; char a[16];
    const bool mode=s->cam_reported && v->h && v->h->valid==1 && s->cam_mode>=0 && s->cam_mode<9;
    if(!page) {
        add(v->out,v->n,"Source %s\n",s->source==AIRY_SRC_HDZERO?"HDZero":s->source==AIRY_SRC_ANALOG?"Analog":s->source==AIRY_SRC_HDMI_IN?"HDMI":s->source==AIRY_SRC_AV_IN?"AV":"Other");
        ln_mode(v);
        add(v->out,v->n,"Mode FPS %s (not measured)\n",val(mode?fps[s->cam_mode]:-1,a,sizeof(a)));
        add(v->out,v->n,"LATENCY LOCK %s\n",!v->h || v->h->lock<0?"N/A":v->h->lock?"ON":"OFF");
        ln_osd_out(v);
        add(v->out,v->n,"Observed mode changes %llu",(unsigned long long)v->m->mode_changes);
    } else add(v->out,v->n,"Camera FPS: N/A (FPGA, no counter)\nFrame jitter / drops: N/A\nLive latency ms: N/A (no camera timestamp)\nMode period is NOT total latency");
}
static void link_page(const view_t *v,int page) {
    const airy_metrics_t *m=v->m; char a[64],b[16];
    if(!page) {
        add(v->out,v->n,"Observed video valid %s\n",val(v->h?v->h->valid:-1,a,sizeof(a)));
        ln_quality(v);
        /* The weak moment a glance at the live figure misses. */
        add(v->out,v->n,"10s lowest DLQ R0 %s R1 %s\n",val(v->h?airy_quality_low(m,0,v->now):-1,a,sizeof(a)),val(v->h?airy_quality_low(m,1,v->now):-1,b,sizeof(b)));
        add(v->out,v->n,"10s lowest VLQ %s\n",val(v->h?airy_quality_low(m,2,v->now):-1,a,sizeof(a)));
        if(!v->h || m->osd_rate<0 || !airy_fresh(m->osd_rate_at,v->now)) add(v->out,v->n,"OSD packets/s N/A\n");
        else add(v->out,v->n,"OSD %5.1f pkt/s | %s\n",m->osd_rate,age(m->osd_at,v->now,a,sizeof(a)));
        add(v->out,v->n,"Valid->invalid events %llu\nLast loss monotonic %llums\nCompleted outages %llums | max %llums\nOpen outage %llums\n",(unsigned long long)m->signal.losses,(unsigned long long)m->signal.last_loss,(unsigned long long)m->signal.total_ms,(unsigned long long)m->signal.longest_ms,(unsigned long long)(m->signal.since && v->now>=m->signal.since?v->now-m->signal.since:0));
        add(v->out,v->n,"Unknown intervals not counted");
    } else {
        add(v->out,v->n,"OSD CRC-accepted packets %llu\nOSD CRC rejects %llu | length rejects %llu\nOSD sequence gaps: N/A\nLock losses %llu | last %llums\nLock outage completed %llums | max %llums\nCurrent lock %llums\nOSD errors are NOT RF video packet loss",(unsigned long long)m->osd_ok,(unsigned long long)m->osd_crc_errors,(unsigned long long)m->osd_length_errors,(unsigned long long)m->lock.losses,(unsigned long long)m->lock.last_loss,(unsigned long long)m->lock.total_ms,(unsigned long long)m->lock.longest_ms,(unsigned long long)(v->h && m->lock_since && v->now>=m->lock_since?v->now-m->lock_since:0));
    }
}
static void system_page(const view_t *v,int page) {
    const airy_system_t *p=&v->m->system; char a[64],b[64];
    if(!p->available || !v->sys) { add(v->out,v->n,page?"System measurements unavailable\nEmulator does not impersonate BoxPro sensors":"CPU / RAM: N/A / STALE"); return; }
    if(!page) {
        ln_cpu(v);
        if(p->process_cpu>=0) add(v->out,v->n,"App CPU %5.1f%% (one core=100%%)\n",p->process_cpu); else add(v->out,v->n,"App CPU Waiting\n");
        add(v->out,v->n,"Load1 %.2f | CPU kHz %s\n",p->load,val(p->cpu_khz,a,sizeof(a)));
        ln_ram(v);
        add(v->out,v->n,"App RSS %s KiB | Threads %s\n",val(p->rss,a,sizeof(a)),val(p->threads,b,sizeof(b)));
        add(v->out,v->n,"System uptime %.1fs | App %.1fs",p->uptime,p->process_uptime);
    } else {
        add(v->out,v->n,"RAM total %s KiB\n",val(p->mem_total,a,sizeof(a)));
        add(v->out,v->n,"RAM available %s KiB\n",val(p->mem_available,a,sizeof(a)));
        add(v->out,v->n,"RAM used %s KiB\n",val(p->mem_available>=0?p->mem_total-p->mem_available:-1,a,sizeof(a)));
        add(v->out,v->n,"Sample age %s",age(p->at,v->now,a,sizeof(a)));
    }
}
static void power(const view_t *v,int page) {
    const airy_diag_snapshot_t *s=v->s; const airy_metrics_t *m=v->m; char a[64];
    const bool sensor=airy_fresh(m->sensor_at,v->now);
    if(!page) {
        ln_box(v);
        if(sensor && m->temperature!=-1) add(v->out,v->n,"BOX peak %.1f C | trend %+.2f C/s\n",m->temperature_peak/10.0,m->temperature_trend);
        if(v->sys && v->m->system.soc_decic>0) add(v->out,v->n,"SoC %.1f C\n",v->m->system.soc_decic/10.0); else add(v->out,v->n,"SoC TEMP N/A\n");
        ln_vtx_temp(v);
        add(v->out,v->n,"Fan command %s /10 | %s\n",val(s->fan_level,a,sizeof(a)),s->fan_auto?"AUTO":"MANUAL");
        ln_input(v);
        if(sensor && m->input_mv_low>0) add(v->out,v->n,"INPUT lowest %.2f V\n",m->input_mv_low/1000.0);
    } else {
        add(v->out,v->n,"Overheat flag %s\n",sensor?m->thermal?"YES":"NO":"N/A");
        add(v->out,v->n,"Sensor sample age %s\n",age(m->sensor_at,v->now,a,sizeof(a)));
        add(v->out,v->n,"VTX config age %s\n",age(m->config_at,v->now,a,sizeof(a)));
        add(v->out,v->n,"Fan is a command, not a measured speed\nVTX TEMP is a level 0..8, not degrees");
    }
}
static void debug(const view_t *v,int page) {
    const airy_metrics_t *m=v->m; char a[64];
    if(!page) {
        for(int i=0;i<2;i++) {
            const airy_rx_t *r=&m->rx[i];
            add(v->out,v->n,"R%d status last 0x%02X | %s\n",i,r->status,age(r->rssi_at,v->now,a,sizeof(a)));
            add(v->out,v->n,"R%d valid age %s\n",i,age(r->valid_at,v->now,a,sizeof(a)));
            if(r->reg_at) add(v->out,v->n,"R%d last register 0x%02X (address unknown)\n",i,r->reg);
            else add(v->out,v->n,"R%d register Waiting (no polling)\n",i);
        }
        add(v->out,v->n,"FC %.4s | font %d | grid %d (last)\nConfig age %s\nFPGA timing/version: N/A",m->config_at?m->fc:"N/A",m->font,m->osd_grid,age(m->config_at,v->now,a,sizeof(a)));
    } else add(v->out,v->n,"Runtime version: %s\nV3 build: %s\nBuild UTC: %s\nBoard: %s\nObservation start %llums monotonic\nHistory %u/%u samples\nCounter scope: this process only",m->system.version[0]?m->system.version:"Waiting",AIRY_BUILD_COMMIT,AIRY_BUILD_TIME,
#ifdef HDZBOXPRO
        "BoxPro",
#else
        "Other",
#endif
        (unsigned long long)m->observation_start,m->count,AIRY_HISTORY);
}
void airy_v3_page(int tab,int page,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,char *out,size_t n) {
    static void (*const pages[AIRY_TABS])(const view_t *,int)={overview,rf,video,link_page,system_page,power,debug};
    if(!n) return;
    out[0]=0;
    if(tab<0 || tab>=AIRY_TABS) return;
    const view_t v={s,m,s->source==AIRY_SRC_HDZERO?latest(m,now):NULL,now,out,n,m->system.at && airy_fresh(m->system.at,now)};
    pages[tab](&v,page);
}
