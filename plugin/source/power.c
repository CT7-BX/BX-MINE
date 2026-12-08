#include "power.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
int bx_power_parse(const char *text,size_t size,char token[65],int *enabled) {
    if(!text||size>256||memchr(text,0,size))return -1;
    char copy[257];memcpy(copy,text,size);copy[size]=0;unsigned seen=0;
    *enabled=0;token[0]=0;
    char *line=copy;
    while(*line){
        char *end=strchr(line,'\n');if(end)*end=0;
        size_t n=strlen(line);if(n&&line[n-1]=='\r')line[--n]=0;
        if(!strncmp(line,"enabled=",8)){
            if(seen&1)return -1;
            if(!strcmp(line+8,"true"))*enabled=1;
            else if(strcmp(line+8,"false"))return -1;
            seen|=1;
        }else if(!strncmp(line,"token=",6)){
            if((seen&2)||strlen(line+6)!=64)return -1;
            for(size_t i=6;i<70;i++)if(!((line[i]>='a'&&line[i]<='f')||(line[i]>='0'&&line[i]<='9')))return -1;
            memcpy(token,line+6,65);seen|=2;
        }else if(*line)return -1;
        if(!end)break;
        line=end+1;
    }
    return seen==3?0:-1;
}
#ifdef BX_PS4
#include <orbis/Net.h>
#define sceSslTerm bx_sdk_incomplete_sceSslTerm
#include <orbis/Ssl.h>
#undef sceSslTerm
#define sceHttpSetRecvTimeOut bx_sdk_incomplete_sceHttpSetRecvTimeOut
#define sceHttpSetResolveRetry bx_sdk_incomplete_sceHttpSetResolveRetry
#include <orbis/Http.h>
#undef sceHttpSetRecvTimeOut
#undef sceHttpSetResolveRetry
#include <orbis/Sysmodule.h>

/* Some SDK versions leave these two prototypes incomplete. These signatures
   are the public libSceHttp/libSceSsl APIs; contexts are private to this call. */
extern int32_t sceHttpSetRecvTimeOut(int32_t id,uint32_t usec);
extern int32_t sceHttpSetResolveRetry(int32_t id,int32_t count);
extern int32_t sceSslTerm(int32_t sslCtxId);

void bx_power_wake(void (*log)(const char *)) {
    FILE *file=fopen("/data/bx-mine-power.ini","rb");
    if(!file){log("auto-power-not-configured");return;}
    char config[257],token[65],authorization[80];
    size_t size=fread(config,1,sizeof(config),file);int failed=ferror(file);fclose(file);
    int enabled=0;
    if(failed||size==sizeof(config)||bx_power_parse(config,size,token,&enabled)){log("auto-power-config-invalid");return;}
    if(!enabled){log("auto-power-disabled");return;}
    // An already-loaded module is fine. No module is unloaded or game context terminated.
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    int pool=-1,ssl=-1,http=-1,tmpl=-1,connection=-1,request=-1;int32_t status=0;
    const char *url="https://bx-mine-power.4rt949zpj8.workers.dev/api/wake";
    pool=sceNetPoolCreate("bx-auto-power",256*1024,0);if(pool<0)goto done;
    ssl=sceSslInit(256*1024);if(ssl<0)goto done;
    http=sceHttpInit(pool,ssl,256*1024);if(http<0)goto done;
    tmpl=sceHttpCreateTemplate(http,"BX-MINE/0.2 AutoPower",ORBIS_HTTP_VERSION_1_1,0);if(tmpl<0)goto done;
    // Certificate verification stays enabled. No insecure callback/option is installed.
    if(sceHttpSetResolveTimeOut(tmpl,1000000)<0||sceHttpSetResolveRetry(tmpl,0)<0||
       sceHttpSetConnectTimeOut(tmpl,2000000)<0||sceHttpSetSendTimeOut(tmpl,1000000)<0||
       sceHttpSetRecvTimeOut(tmpl,3000000)<0)goto done;
    connection=sceHttpCreateConnectionWithURL(tmpl,url,false);if(connection<0)goto done;
    request=sceHttpCreateRequestWithURL(connection,ORBIS_METHOD_POST,url,0);if(request<0)goto done;
    snprintf(authorization,sizeof(authorization),"Bearer %s",token);
    if(sceHttpAddRequestHeader(request,"Authorization",authorization,0)<0||sceHttpSendRequest(request,NULL,0)<0||sceHttpGetStatusCode(request,&status)<0)goto done;
done:
    if(request>=0)sceHttpDeleteRequest(request);
    if(connection>=0)sceHttpDeleteConnection(connection);
    if(tmpl>=0)sceHttpDeleteTemplate(tmpl);
    if(http>=0)sceHttpTerm(http);
    if(ssl>=0)sceSslTerm(ssl);
    if(pool>=0)sceNetPoolDestroy(pool);
    memset(token,0,sizeof(token));memset(authorization,0,sizeof(authorization));memset(config,0,sizeof(config));
    if(status==200)log("auto-power-already-running");
    else if(status==202)log("auto-power-start-requested-wait-host");
    else if(status==403)log("auto-power-verification-required-open-falix-panel");
    else if(status==401)log("auto-power-device-unauthorized");
    else if(status==429)log("auto-power-rate-limited");
    else log("auto-power-unconfirmed-check-panel");
}
#endif
