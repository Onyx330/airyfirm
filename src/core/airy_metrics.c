#include "airy_metrics.h"
#include "airy_video_stats.h"
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static airy_metrics_t data = {.signal.previous = -1, .lock.previous = -1,
    .system = {.display_fps = -1, .soc_decic = -1}};
static atomic_bool enabled, video_enabled;
static uint64_t last_osd_count;

void airy_metrics_config(int mode,int ratio43,int font,const char *fc,int temp,int type,int version,int lock) {
    pthread_mutex_lock(&mutex);
    if(data.config_at && data.mode!=mode) data.mode_changes++;
    data.mode=mode; data.ratio43=ratio43; data.font=font; memcpy(data.fc,fc,4); data.fc[4]=0;
    data.vtx_temp=temp; data.vtx_type=type; data.vtx_version=version; data.fc_lock=lock;
    data.config_at=airy_mono_ms();
    pthread_mutex_unlock(&mutex);
}
void airy_metrics_grid(int grid) { pthread_mutex_lock(&mutex); data.osd_grid=grid; pthread_mutex_unlock(&mutex); }
void airy_metrics_sensor(int t,int fan,int mv,int thermal) {
    uint64_t now=airy_mono_ms();
    pthread_mutex_lock(&mutex);
    if(t!=-1 && t>=-400 && t<=1500) {
        if(!data.sensor_at || t>data.temperature_peak) data.temperature_peak=t;
        if(data.sensor_at && now>data.sensor_at && data.temperature!=-1)
            data.temperature_trend=100.0*(t-data.temperature)/(now-data.sensor_at); /* C/s */
    }
    /* Below 0.5 V is no supply reading, but a missing sensor (as on USB). */
    if(mv>500 && (!data.input_mv_low || mv<data.input_mv_low)) data.input_mv_low=mv;
    data.temperature=t; data.fan=fan; data.input_mv=mv; data.thermal=thermal; data.sensor_at=now;
    pthread_mutex_unlock(&mutex);
}

uint64_t airy_mono_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
bool airy_fresh(uint64_t at, uint64_t now) {
    return at && now >= at && now - at <= AIRY_STALE_MS;
}
void airy_transition_update(airy_transition_t *s, int value, uint64_t now) {
    if (value < 0 || (s->since && now < s->since)) {
        s->previous = -1; s->since = 0; return;
    }
    if (s->previous == 1 && value == 0) {
        s->losses++; s->last_loss = now; s->since = now;
    }
    if (s->previous == 0 && s->since && value == 1) {
        uint64_t span = now - s->since;
        s->total_ms += span;
        if (span > s->longest_ms) s->longest_ms = span;
        s->since = 0;
    }
    s->previous = value;
}
void airy_metrics_rx(unsigned rx, unsigned kind, const uint8_t *v, uint64_t now) {
    if (rx > 1 || !v) return;
    pthread_mutex_lock(&mutex);
    airy_rx_t *r = &data.rx[rx];
    switch (kind) {
    case 0: r->rssi[0]=v[0]; r->rssi[1]=v[1]; r->dlq=v[2]; r->status=v[3]; r->rssi_at=now; break;
    case 1: r->valid=v[0]; r->valid_at=now; break;
    case 2: r->version=v[0]; r->version_at=now; break;
    case 3: r->vtx_type=v[0]; r->vtx_version=v[1]; r->vtx_status=v[2]; r->vtx_at=now; break;
    case 4: r->reg=v[0]; r->reg_at=now; break;
    }
    pthread_mutex_unlock(&mutex);
}
void airy_metrics_osd(unsigned result) {
    uint64_t now=airy_mono_ms();
    pthread_mutex_lock(&mutex);
    if (!result) { data.osd_ok++; data.osd_at=now; }
    else if (result == 1) data.osd_crc_errors++;
    else data.osd_length_errors++;
    pthread_mutex_unlock(&mutex);
}
void airy_metrics_sample(bool observing, int vlq, bool lock, uint64_t now) {
    pthread_mutex_lock(&mutex);
    if (!observing || !atomic_load(&enabled)) {
        data.lock_since=0;
        airy_transition_update(&data.signal,-1,now);
        airy_transition_update(&data.lock,-1,now);
        pthread_mutex_unlock(&mutex); return;
    }
    if (data.sampled_at && now >= data.sampled_at && now-data.sampled_at < 250) {
        pthread_mutex_unlock(&mutex); return;
    }
    if (data.sampled_at && (now < data.sampled_at || now-data.sampled_at > AIRY_STALE_MS)) {
        data.lock_since=0;
        airy_transition_update(&data.signal,-1,now);
        airy_transition_update(&data.lock,-1,now);
    }
    if (!data.observation_start) data.observation_start=now;
    data.sampled_at=now;
    bool a=airy_fresh(data.rx[0].valid_at,now), b=airy_fresh(data.rx[1].valid_at,now);
    int valid=(a && data.rx[0].valid) || (b && data.rx[1].valid) ? 1 : a && b ? 0 : -1;
    airy_transition_update(&data.signal,valid,now);
    if(valid<0 || !lock) data.lock_since=0;
    else if(!data.lock_since) data.lock_since=now;
    airy_transition_update(&data.lock,valid >= 0 ? (int)lock : -1,now);
    airy_history_t *h=&data.history[data.head];
    h->at=now; h->valid=valid; h->lock=valid>=0 ? (int)lock : -1;
    h->vlq=airy_fresh(data.osd_at,now) && vlq>=0 && vlq<=8 ? vlq : -1;
    for (int i=0;i<2;i++) {
        bool fresh=airy_fresh(data.rx[i].rssi_at,now);
        h->dlq[i]=fresh && data.rx[i].dlq<=8 ? data.rx[i].dlq : -1;
        for (int j=0;j<2;j++) h->rssi[2*i+j]=fresh ? data.rx[i].rssi[j] : -1;
    }
    data.head=(data.head+1)%AIRY_HISTORY;
    if (data.count<AIRY_HISTORY) data.count++;
    if (!data.osd_rate_at || now<data.osd_rate_at) {
        data.osd_rate_at=now; last_osd_count=data.osd_ok; data.osd_rate=-1;
    } else if (now-data.osd_rate_at>=1000) {
        data.osd_rate=1000.0*(data.osd_ok-last_osd_count)/(now-data.osd_rate_at);
        data.osd_rate_at=now; last_osd_count=data.osd_ok;
    }
    pthread_mutex_unlock(&mutex);
}
void airy_metrics_snapshot(airy_metrics_t *out) {
    pthread_mutex_lock(&mutex); *out=data; pthread_mutex_unlock(&mutex);
}
void airy_metrics_enable(bool on) {
    bool previous=atomic_exchange(&enabled,on);
    if (previous && !on) {
        pthread_mutex_lock(&mutex);
        airy_transition_update(&data.signal,-1,0); airy_transition_update(&data.lock,-1,0);
        data.lock_since=0; data.osd_rate_at=0;
        pthread_mutex_unlock(&mutex);
    }
}
void airy_rssi_stats(const airy_metrics_t *m,int ant,uint64_t now,int *lo,double *avg,int *hi,unsigned *n) {
    *n=0; *lo=255; *hi=0; *avg=0;
    if (ant<0 || ant>3) return;
    for(unsigned i=0;i<m->count;i++) {
        const airy_history_t *h=&m->history[i];
        int v=h->rssi[ant];
        if (now<h->at || now-h->at>10000 || v<0) continue;
        if(v<*lo) *lo=v;
        if(v>*hi) *hi=v;
        *avg+=v; (*n)++;
    }
    if(*n) *avg/=*n;
}
int airy_quality_low(const airy_metrics_t *m,int which,uint64_t now) {
    int lo=-1;
    for(unsigned i=0;i<m->count;i++) {
        const airy_history_t *h=&m->history[i];
        const int v=which==2?h->vlq:which==0||which==1?h->dlq[which]:-1;
        if(now<h->at || now-h->at>10000 || v<0) continue;
        if(lo<0 || v<lo) lo=v;
    }
    return lo;
}
bool airy_cpu_delta(uint64_t total,uint64_t idle,uint64_t pt,uint64_t pi,double *p) {
    if(total<=pt || idle<pi || idle-pi>total-pt) return false;
    *p=100.0*(double)((total-pt)-(idle-pi))/(double)(total-pt); return true;
}
void airy_metrics_video_enable(bool on) { atomic_store(&video_enabled,on); }
static bool read_file(const char *path,char *out,size_t n) {
    FILE *f=path?fopen(path,"r"):NULL;
    if(!f) return false;
    size_t got=fread(out,1,n-1,f); fclose(f); out[got]=0;
    return got>0;
}
/* The emulator has no such counter: only a test may name a file for it. */
static void read_video(airy_system_t *s) {
    static uint64_t frames0,at0;
#ifdef EMULATOR_BUILD
    const char *disp=getenv("AIRY_EMU_DISP_SYS");
#else
    const char *disp=AIRY_DISP_SYS;
#endif
    static char text[4097];
    uint64_t frames;
    s->display_fps=-1;
    if(!atomic_load(&video_enabled)) { at0=0; return; }
    if(read_file(disp,text,sizeof(text)) && airy_disp_parse(text,&frames)) {
        const uint64_t now=airy_mono_ms();
        s->display_fps=airy_rate(frames0,at0,frames,now);
        frames0=frames; at0=now;
    } else at0=0;
}
/* The SoC's own sensor, from Linux' thermal class: N/A where the kernel has none. */
static void read_soc_temp(airy_system_t *s) {
#ifdef EMULATOR_BUILD
    const char *dir=getenv("AIRY_EMU_THERMAL");
#else
    const char *dir="/sys/class/thermal/thermal_zone0";
#endif
    char path[160],type[64],temp[32];
    s->soc_decic=-1;
    if(!dir || !atomic_load(&video_enabled)) return;
    snprintf(path,sizeof(path),"%s/type",dir); if(!read_file(path,type,sizeof(type))) return;
    snprintf(path,sizeof(path),"%s/temp",dir); if(!read_file(path,temp,sizeof(temp))) return;
    s->soc_decic=airy_soc_temp_parse(type,temp);
}
/* Only this worker reads procfs/sysfs. Never holds the snapshot mutex during I/O. */
static void *system_worker(void *unused) {
    (void)unused;
    uint64_t prev_total=0,prev_idle=0,prev_proc=0,prev_at=0;
    for (;;) {
        struct timespec pause={1,0}; nanosleep(&pause,NULL);
        if (!atomic_load(&enabled)) { prev_total=prev_at=0; continue; }
        airy_system_t s={.cpu=-1,.process_cpu=-1,.load=-1,.uptime=-1,
            .mem_total=-1,.mem_available=-1,.rss=-1,.threads=-1,.cpu_khz=-1,.process_uptime=-1};
        s.at=airy_mono_ms();
        read_video(&s);
        read_soc_temp(&s);
#if defined(__linux__) && !defined(EMULATOR_BUILD)
        FILE *f=fopen("/proc/stat","r");
        unsigned long long u,n,sy,id,wa,irq,soft,steal;
        uint64_t total=0,idle=0;
        if(f) {
            if(fscanf(f,"cpu %llu %llu %llu %llu %llu %llu %llu %llu",&u,&n,&sy,&id,&wa,&irq,&soft,&steal)==8) {
                total=u+n+sy+id+wa+irq+soft+steal; idle=id+wa;
                if(prev_total) airy_cpu_delta(total,idle,prev_total,prev_idle,&s.cpu);
                prev_total=total; prev_idle=idle; s.available=true;
            }
            fclose(f);
        }
        char line[512];
        f=fopen("/proc/meminfo","r");
        if(f) { while(fgets(line,sizeof(line),f)) {
            if(sscanf(line,"MemTotal: %ld kB",&s.mem_total)==1) continue;
            sscanf(line,"MemAvailable: %ld kB",&s.mem_available);
        } fclose(f); }
        f=fopen("/proc/self/status","r");
        if(f) { while(fgets(line,sizeof(line),f)) {
            if(sscanf(line,"VmRSS: %ld kB",&s.rss)==1) continue;
            sscanf(line,"Threads: %ld",&s.threads);
        } fclose(f); }
        f=fopen("/proc/uptime","r"); if(f) { if(fscanf(f,"%lf",&s.uptime)!=1) s.uptime=-1; fclose(f); }
        f=fopen("/proc/loadavg","r"); if(f) { if(fscanf(f,"%lf",&s.load)!=1) s.load=-1; fclose(f); }
        f=fopen("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq","r");
        if(f) { if(fscanf(f,"%ld",&s.cpu_khz)!=1) s.cpu_khz=-1; fclose(f); }
        f=fopen("/proc/self/stat","r");
        if(f) {
            if(fgets(line,sizeof(line),f)) {
                char *p=strrchr(line,')'); unsigned field=3; uint64_t proc=0;
                if(p) {
                    char *save=NULL;
                    uint64_t start=0;
                    for(char *t=strtok_r(p+2," ",&save);t;t=strtok_r(NULL," ",&save),field++) {
                        if(field==14 || field==15) proc+=strtoull(t,NULL,10);
                        if(field==22) start=strtoull(t,NULL,10);
                    }
                    long hz=sysconf(_SC_CLK_TCK);
                    if(hz>0 && s.uptime>=0) s.process_uptime=s.uptime-(double)start/hz;
                    if(prev_at && s.at>prev_at && proc>=prev_proc && hz>0)
                        s.process_cpu=100000.0*(proc-prev_proc)/((s.at-prev_at)*hz); /* one core = 100% */
                    prev_proc=proc; prev_at=s.at;
                }
            } fclose(f);
        }
        f=fopen("/mnt/app/version","r");
        if(f) { if(fgets(s.version,sizeof(s.version),f)) s.version[strcspn(s.version,"\r\n")]=0; fclose(f); }
#else
        (void)prev_total; (void)prev_at; (void)prev_idle; (void)prev_proc;
        snprintf(s.version,sizeof(s.version),"EMULATOR - hardware unavailable");
#endif
        pthread_mutex_lock(&mutex); data.system=s; pthread_mutex_unlock(&mutex);
    }
    return NULL;
}
bool airy_metrics_system_start(void) {
    static bool started;
    if(started) return true;
    pthread_t t;
    if(pthread_create(&t,NULL,system_worker,NULL)) return false;
    pthread_detach(t); started=true; return true;
}
