#include "airy_v3_format.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#ifndef AIRY_BUILD_COMMIT
#define AIRY_BUILD_COMMIT "host-test / unavailable"
#define AIRY_BUILD_TIME "unavailable"
#endif

const char *const airy_tab_names[AIRY_TABS]={"OVERVIEW","RF","VIDEO","LINK","SYSTEM","DVR","DEBUG"};
static const char *age(uint64_t at,uint64_t now,char *b,size_t n) {
    if(!at) snprintf(b,n,"Waiting");
    else if(now<at) snprintf(b,n,"N/A clock reset");
    else snprintf(b,n,"%llums%s",(unsigned long long)(now-at),airy_fresh(at,now)?"":" STALE");
    return b;
}
static const char *val(int v,char *b,size_t n) { if(v<0) snprintf(b,n,"N/A"); else snprintf(b,n,"%d",v); return b; }
/* A measured rate, or why there is none. */
static const char *rate(const airy_metrics_t *m,uint64_t now,double v,const char *why,char *b,size_t n) {
    if(m->system.at && airy_fresh(m->system.at,now) && v>=0) snprintf(b,n,"%.1f",v); else snprintf(b,n,"N/A%s",why);
    return b;
}
static const airy_history_t *latest(const airy_metrics_t *m,uint64_t now) {
    if(!m->count || !airy_fresh(m->sampled_at,now)) return NULL;
    return &m->history[(m->head+AIRY_HISTORY-1)%AIRY_HISTORY];
}
void airy_v3_widget(int id,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,char *out,size_t n) {
    const airy_history_t *h=s->source==AIRY_SRC_HDZERO?latest(m,now):NULL;
    char a[40],b[40];
    switch(id) {
    case AW_RX: snprintf(out,n,"LIVE RX Mbps: N/A");
        break;
    case AW_FPS: snprintf(out,n,"VI FPS: N/A");
        break;
    case AW_VLQ: snprintf(out,n,"VLQ %s/8",val(h?h->vlq:-1,a,sizeof(a)));
        break;
    case AW_DLQ: snprintf(out,n,"DLQ R0 %s R1 %s",val(h?h->dlq[0]:-1,a,sizeof(a)),val(h?h->dlq[1]:-1,b,sizeof(b)));
        break;
    case AW_RSSI:
        if(h && h->rssi[0]>=0 && h->rssi[2]>=0) snprintf(out,n,"R0 %3d/%3d\nR1 %3d/%3d RAW",h->rssi[0],h->rssi[1],h->rssi[2],h->rssi[3]);
        else snprintf(out,n,"ANT RAW: N/A / STALE");
        break;
    case AW_TEMP:
        if(s->goggle_temp_decic==AIRY_DIAG_TEMP_UNKNOWN) snprintf(out,n,"BOX TEMP N/A");
        else snprintf(out,n,"BOX %5.1f C%s",s->goggle_temp_decic/10.0,s->overheat?" HOT":"");
        break;
    case AW_LOCK: snprintf(out,n,"LATENCY LOCK %s",!h || h->lock<0?"N/A":h->lock?"ON":"OFF");
        break;
    case AW_CPU:
        if(!m->system.available || !airy_fresh(m->system.at,now) || m->system.cpu<0) snprintf(out,n,"CPU N/A / Waiting");
        else snprintf(out,n,"CPU %5.1f%%",m->system.cpu);
        break;
    case AW_RAM:
        if(m->system.mem_available<0 || !m->system.available || !airy_fresh(m->system.at,now)) snprintf(out,n,"RAM N/A");
        else snprintf(out,n,"RAM avail %ld MiB",m->system.mem_available/1024);
        break;
    case AW_OSD:
        if(!h || m->osd_rate<0 || !airy_fresh(m->osd_rate_at,now)) snprintf(out,n,"OSD packets/s N/A");
        else snprintf(out,n,"OSD %5.1f pkt/s\n%s",m->osd_rate,age(m->osd_at,now,a,sizeof(a)));
        break;
    default: if(n) out[0]=0;
    }
}
static void add(char *o,size_t n,const char *fmt,...) {
    size_t used=strlen(o); if(used>=n) return;
    va_list ap; va_start(ap,fmt); vsnprintf(o+used,n-used,fmt,ap); va_end(ap);
}
void airy_v3_page(int tab,int page,const airy_diag_snapshot_t *s,const airy_metrics_t *m,uint64_t now,char *out,size_t n) {
    if(!n) return;
    out[0]=0;
    const airy_history_t *h=s->source==AIRY_SRC_HDZERO?latest(m,now):NULL;
    char a[64],b[64],w[100];
    if(tab==0) {
        int ids[]={AW_RX,AW_FPS,AW_VLQ,AW_DLQ,AW_LOCK,AW_TEMP,AW_CPU,AW_RAM};
        for(unsigned i=0;i<sizeof(ids)/sizeof(ids[0]);i++) { airy_v3_widget(ids[i],s,m,now,w,sizeof(w)); add(out,n,"%s\n",w); }
        add(out,n,"OSD OUT FPS: %s\n",rate(m,now,m->system.display_fps,"",a,sizeof(a)));
        add(out,n,"LIVE LATENCY ms: N/A");
    } else if(tab==1) {
        if(!page) {
            for(int i=0;i<4;i++) {
                int lo,hi; double avg; unsigned count;
                airy_rssi_stats(m,i,now,&lo,&avg,&hi,&count);
                add(out,n,"R%d A%d RAW %s",i/2,i%2,val(h?h->rssi[i]:-1,a,sizeof(a)));
                if(count) add(out,n," | 10s %d/%.1f/%d\n",lo,avg,hi);
                else add(out,n," | min/avg/max N/A\n");
            }
            for(int i=0;i<2;i++) add(out,n,"R%d RSSI age %s\n",i,age(m->rx[i].rssi_at,now,a,sizeof(a)));
            add(out,n,"CH %s %d MHz | %s (configured)\nRAW is not dBm",s->channel,s->channel_mhz,s->bw_narrow<0?"BW N/A":s->bw_narrow?"NARROW":"WIDE");
        } else {
            for(int i=0;i<2;i++) {
                const airy_rx_t *r=&m->rx[i];
                add(out,n,"R%d valid %s | DLQ %s/8\n",i,val(h?(i==0? (airy_fresh(r->valid_at,now)?!!r->valid:-1):(airy_fresh(r->valid_at,now)?!!r->valid:-1)):-1,a,sizeof(a)),val(h?h->dlq[i]:-1,b,sizeof(b)));
                add(out,n,"RX FW %s",r->version_at?val(r->version,a,sizeof(a)):"Waiting");
                if(r->vtx_at) add(out,n," | VTX type/ver/status %02X/%02X/%02X\n",r->vtx_type,r->vtx_version,r->vtx_status);
                else add(out,n," | VTX Waiting\n");
                add(out,n,"VTX report age %s\n",age(r->vtx_at,now,a,sizeof(a)));
            }
            add(out,n,"TX power: N/A (no verified power report)\nVTX config age %s",age(m->config_at,now,a,sizeof(a)));
        }
    } else if(tab==2) {
        static const int fps[]={50,60,30,90,60,60,90,30,24};
        bool mode=s->cam_reported && h && h->valid==1 && s->cam_mode>=0 && s->cam_mode<9;
        add(out,n,"Source %s\n",s->source==AIRY_SRC_HDZERO?"HDZero":s->source==AIRY_SRC_ANALOG?"Analog":s->source==AIRY_SRC_HDMI_IN?"HDMI":s->source==AIRY_SRC_AV_IN?"AV":"Other");
        if(!page) {
            add(out,n,"Video %s (reported)\nMode FPS %s (not measured)\nAspect %s (reported)\n",mode?airy_diag_video_mode_name(s->cam_mode):"N/A",val(mode?fps[s->cam_mode]:-1,a,sizeof(a)),mode?(s->cam_43?"4:3":"16:9"):"N/A");
            add(out,n,"VI Input FPS: N/A\nDisplay FPS: N/A (FPGA)\n");
            add(out,n,"OSD Output FPS: %s\n",rate(m,now,m->system.display_fps,"",a,sizeof(a)));
            add(out,n,"DVR Encode FPS: %s\n",rate(m,now,m->system.encode_fps,s->rec_active?"":" (not recording)",a,sizeof(a)));
            add(out,n,"Observed mode changes %llu",(unsigned long long)m->mode_changes);
        } else add(out,n,"Frame interval min/avg/max: N/A\nFrame jitter / stalls: N/A\nDropped / repeated frames: N/A\nVI buffer occupancy / timeout: N/A\nLive latency ms: N/A (no camera timestamp)\nMode period is NOT total latency");
    } else if(tab==3) {
        if(!page) {
            add(out,n,"Observed video valid %s\n",val(h?h->valid:-1,a,sizeof(a)));
            airy_v3_widget(AW_OSD,s,m,now,w,sizeof(w)); add(out,n,"%s\n",w);
            add(out,n,"Valid->invalid events %llu\nLast loss monotonic %llums\nCompleted outages %llums | max %llums\nOpen outage %llums\n",(unsigned long long)m->signal.losses,(unsigned long long)m->signal.last_loss,(unsigned long long)m->signal.total_ms,(unsigned long long)m->signal.longest_ms,(unsigned long long)(m->signal.since && now>=m->signal.since?now-m->signal.since:0));
            add(out,n,"Unknown intervals not counted");
        } else {
            add(out,n,"OSD CRC-accepted packets %llu\nOSD CRC rejects %llu | length rejects %llu\nOSD sequence gaps: N/A\nLock losses %llu | last %llums\nLock outage completed %llums | max %llums\nCurrent lock %llums\nOSD errors are NOT RF video packet loss",(unsigned long long)m->osd_ok,(unsigned long long)m->osd_crc_errors,(unsigned long long)m->osd_length_errors,(unsigned long long)m->lock.losses,(unsigned long long)m->lock.last_loss,(unsigned long long)m->lock.total_ms,(unsigned long long)m->lock.longest_ms,(unsigned long long)(h && m->lock_since && now>=m->lock_since?now-m->lock_since:0));
        }
    } else if(tab==4) {
        const airy_system_t *p=&m->system;
        if(!page) {
            airy_v3_widget(AW_TEMP,s,m,now,w,sizeof(w)); add(out,n,"%s\n",w);
            if(airy_fresh(m->sensor_at,now) && m->temperature!=-1)
                add(out,n,"Peak %.1f C | trend %+.2f C/s\n",m->temperature_peak/10.0,m->temperature_trend);
            add(out,n,"Fan %s | VTX TEMP level %s\n",s->fan_auto?"AUTO":"MANUAL",
                airy_fresh(m->config_at,now) && (m->vtx_temp&0x80)?val(m->vtx_temp&15,a,sizeof(a)):"N/A");
            add(out,n,"Fan command %s /10 | RPM N/A\nInput %s mV\n",val(s->fan_level,a,sizeof(a)),s->input_mv>0?val(s->input_mv,b,sizeof(b)):"N/A");
            if(p->available && airy_fresh(p->at,now)) {
                if(p->cpu>=0) add(out,n,"CPU total %5.1f%%\n",p->cpu); else add(out,n,"CPU total Waiting\n");
                if(p->process_cpu>=0) add(out,n,"App CPU %5.1f%% (one core=100%%)\n",p->process_cpu); else add(out,n,"App CPU Waiting\n");
                add(out,n,"Load1 %.2f | CPU kHz %s\n",p->load,val(p->cpu_khz,a,sizeof(a)));
            } else add(out,n,"CPU / RAM: N/A / STALE\n");
        } else if(p->available && airy_fresh(p->at,now)) {
            add(out,n,"RAM total %s KiB\n",val(p->mem_total,a,sizeof(a)));
            add(out,n,"RAM available %s KiB\n",val(p->mem_available,a,sizeof(a)));
            add(out,n,"RAM used %s KiB\n",val(p->mem_available>=0?p->mem_total-p->mem_available:-1,a,sizeof(a)));
            add(out,n,"App RSS %s KiB | Threads %s\n",val(p->rss,a,sizeof(a)),val(p->threads,b,sizeof(b)));
            add(out,n,"System uptime %.1fs | App %.1fs\nSample age %s",p->uptime,p->process_uptime,age(p->at,now,a,sizeof(a)));
        } else add(out,n,"System measurements unavailable\nEmulator does not impersonate BoxPro sensors");
    } else if(tab==5) {
        add(out,n,"DVR %s | Format %s\nSD %s | Free %ld MB\nRecord OSD %s (configured)\nDVR BR preset %d (configured)\nEncode FPS: %s\nEncode Mbps: %s (file, not RX)\nMux / write error counters: N/A\nSD WRITE MB/s: N/A",s->rec_active?"ON":"OFF",s->rec_ts?"TS":"MP4",s->sd_ready?"READY":"NOT READY",s->sd_free_mb,s->record_osd?"YES":"NO",s->bitrate_scale,
            rate(m,now,m->system.encode_fps,"",a,sizeof(a)),rate(m,now,m->system.encode_mbps,"",b,sizeof(b)));
    } else {
        if(!page) {
            for(int i=0;i<2;i++) {
                const airy_rx_t *r=&m->rx[i];
                add(out,n,"R%d status last 0x%02X | %s\n",i,r->status,age(r->rssi_at,now,a,sizeof(a)));
                add(out,n,"R%d valid age %s\n",i,age(r->valid_at,now,a,sizeof(a)));
                if(r->reg_at) add(out,n,"R%d last register 0x%02X (address unknown)\n",i,r->reg);
                else add(out,n,"R%d register Waiting (no polling)\n",i);
            }
            add(out,n,"FC %.4s | font %d | grid %d (last)\nConfig age %s\nFPGA timing/version: N/A",m->config_at?m->fc:"N/A",m->font,m->osd_grid,age(m->config_at,now,a,sizeof(a)));
        } else add(out,n,"Runtime version: %s\nV3 build: %s\nBuild UTC: %s\nBoard: %s\nObservation start %llums monotonic\nHistory %u/%u samples\nCounter scope: this process only\nVI/Display timestamps: unsupported",m->system.version[0]?m->system.version:"Waiting",AIRY_BUILD_COMMIT,AIRY_BUILD_TIME,
#ifdef HDZBOXPRO
            "BoxPro",
#else
            "Other",
#endif
            (unsigned long long)m->observation_start,m->count,AIRY_HISTORY);
    }
}
