#include "bridge.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef BX_PS4
#include "power.h"
#include <orbis/libkernel.h>
#include "notify.h"
#define PUBLIC __attribute__((visibility("default")))
#define HIDDEN __attribute__((weak,visibility("hidden")))
PUBLIC const char *g_pluginName="BX-MINE Bridge";
PUBLIC const char *g_pluginDesc="Experimental LAN bridge for CUSA00265 03.43; no PSN patches";
PUBLIC const char *g_pluginAuth="BX";
PUBLIC uint32_t g_pluginVersion=0x00000003;
static atomic_int running=0;
static OrbisPthread worker;
static int started=0;
static void log_event(const char *message) {
    FILE *f=fopen("/data/bx-mine.log","a");
    if(f){fprintf(f,"BX-MINE 0.2.3: %s\n",message);fclose(f);}
}
static void notify_event(const char *message) {
    int rc=bx_native_notify(message);
    log_event(rc<0?"notification-not-confirmed":"notification-requested");
}
/* Check actual installed title/update instead of trusting plugins.ini alone. */
static unsigned le16(const unsigned char *p){return p[0]|((unsigned)p[1]<<8);}
static unsigned le32(const unsigned char *p){return le16(p)|(le16(p+2)<<16);}
static int expected_game(void) {
    unsigned char b[16384];FILE *f=fopen("/app0/sce_sys/param.sfo","rb");if(!f)return 0;
    size_t n=fread(b,1,sizeof(b),f);fclose(f);
    if(n<20||memcmp(b,"\0PSF",4))return 0;
    size_t keys=le32(b+8),values=le32(b+12),count=le32(b+16);int title=0,version=0;
    if(count>256||20+count*16>n||keys>=n||values>=n)return 0;
    for(size_t i=0;i<count;i++) {
        const unsigned char *e=b+20+i*16;size_t key=keys+le16(e),val=values+le32(e+12),len=le32(e+4);
        if(key>=n||val>=n||len>n-val||!memchr(b+key,0,n-key)||!memchr(b+val,0,len))return 0;
        if(!strcmp((char *)b+key,"TITLE_ID"))title=!strcmp((char *)b+val,"CUSA00265");
        if(!strcmp((char *)b+key,"APP_VER"))version=!strcmp((char *)b+val,"03.43");
    }
    return title&&version;
}
static void *run_bridge(void *unused) {
    (void)unused;
    /* Wait for the game to initialize networking; unload remains responsive. */
    for(int i=0;i<100&&atomic_load(&running);i++)sceKernelUsleep(100000);
    if(atomic_load(&running)) {
        bx_power_wake(log_event);
        if(!atomic_load(&running))return NULL;
        bx_config c;
        if(bx_read_config("/data/bx-mine.ini",&c))log_event("config-missing-or-invalid");
        else bx_relay(&c,&running,log_event);
    }
    return NULL;
}
PUBLIC int32_t plugin_load(int32_t argc,const char *argv[]) {
    (void)argc;(void)argv;
    if(started)return 0;
    if(!expected_game()){log_event("title-or-update-mismatch");notify_event("BX-MINE: titulo/update diferente de CUSA00265 / 03.43. Ponte nao iniciada.");return 0;}
    atomic_store(&running,1);
    if(scePthreadCreate(&worker,NULL,run_bridge,NULL,"bxmine")!=0){atomic_store(&running,0);log_event("thread-failed");notify_event("BX-MINE: falha ao iniciar o plugin. Consulte /data/bx-mine.log.");return 0;}
    started=1;log_event("plugin-loaded-experimental");
    notify_event("BX-MINE 0.2.3: plugin carregado. Isso ainda nao confirma entrada no servidor.");return 0;
}
PUBLIC int32_t plugin_unload(int32_t argc,const char *argv[]) {
    (void)argc;(void)argv;atomic_store(&running,0);
    if(started){scePthreadJoin(worker,NULL);started=0;}
    return 0;
}
HIDDEN int32_t module_start(int64_t argc,const void *args){(void)argc;(void)args;return 0;}
HIDDEN int32_t module_stop(int64_t argc,const void *args){(void)argc;(void)args;return 0;}
#else
#include <signal.h>
static atomic_int running=1;
static void stop(int s){(void)s;atomic_store(&running,0);}
static void log_event(const char *s){fprintf(stderr,"BX-MINE: %s\n",s);}
int main(int argc,char **argv) {
    if(argc!=2){fprintf(stderr,"Usage: bx-relay CONFIG.ini\n");return 2;}
    bx_config c;if(bx_read_config(argv[1],&c)){fprintf(stderr,"Invalid configuration\n");return 2;}
    signal(SIGINT,stop);signal(SIGTERM,stop);return bx_relay(&c,&running,log_event)?1:0;
}
#endif
