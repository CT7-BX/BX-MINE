/* BX-MINE 0.1: experimental RakNet UDP bridge. No PSN/authentication patches. */
#include "bridge.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef BX_PS4
#include <orbis/Net.h>
#include <orbis/libkernel.h>
typedef struct { uint8_t len, family; uint16_t port; uint32_t ip; char zero[8]; } bx_addr;
#define BX_AF 2
#define BX_WAIT 0x80 /* SCE_NET_MSG_DONTWAIT */
static int udp_open(void) { return sceNetSocket("bxmine", BX_AF, 2, 17); }
static void udp_close(int s) { sceNetSocketClose(s); }
static int udp_bind(int s, bx_addr *a) { return sceNetBind(s, (OrbisNetSockaddr *)a, sizeof(*a)); }
static int udp_connect(int s, bx_addr *a) { return sceNetConnect(s, (OrbisNetSockaddr *)a, sizeof(*a)); }
static int udp_recv(int s, void *b, size_t n, bx_addr *a) {
    OrbisNetSocklen_t z = sizeof(*a);
    return sceNetRecvfrom(s, b, n, BX_WAIT, (OrbisNetSockaddr *)a, &z);
}
static int udp_read(int s, void *b, size_t n) { return sceNetRecv(s, b, n, BX_WAIT); }
static int udp_write(int s, const void *b, size_t n) { return sceNetSend(s,b,n,BX_WAIT); }
static int udp_send(int s, const void *b, size_t n, bx_addr *a) {
    return sceNetSendto(s,b,n,BX_WAIT,(OrbisNetSockaddr *)a,sizeof(*a));
}
static void pause_loop(void) { sceKernelUsleep(3000); }
static uint64_t now_ms(void) { return sceKernelGetProcessTime()/1000; }
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
typedef struct sockaddr_in bx_addr;
#define BX_AF AF_INET
static int udp_open(void) { return socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); }
static void udp_close(int s) { close(s); }
static int udp_bind(int s, bx_addr *a) { return bind(s,(struct sockaddr *)a,sizeof(*a)); }
static int udp_connect(int s, bx_addr *a) { return connect(s,(struct sockaddr *)a,sizeof(*a)); }
static int udp_recv(int s, void *b, size_t n, bx_addr *a) {
    socklen_t z=sizeof(*a); return (int)recvfrom(s,b,n,MSG_DONTWAIT,(struct sockaddr *)a,&z);
}
static int udp_read(int s, void *b, size_t n) { return (int)recv(s,b,n,MSG_DONTWAIT); }
static int udp_write(int s,const void *b,size_t n) { return (int)send(s,b,n,MSG_DONTWAIT); }
static int udp_send(int s,const void *b,size_t n,bx_addr *a) {
    return (int)sendto(s,b,n,MSG_DONTWAIT,(struct sockaddr *)a,sizeof(*a));
}
static void pause_loop(void) { struct timespec t={0,3000000}; nanosleep(&t,NULL); }
static uint64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
#endif

static uint16_t port_be(uint16_t n) { unsigned char b[2]={(unsigned char)(n>>8),(unsigned char)n}; uint16_t r; memcpy(&r,b,2); return r; }
static bx_addr address(uint32_t ip, uint16_t port) {
    bx_addr a; memset(&a,0,sizeof(a));
#ifdef BX_PS4
    a.len=sizeof(a); a.family=BX_AF; a.port=port_be(port); a.ip=ip;
#else
    a.sin_family=BX_AF; a.sin_port=port_be(port); a.sin_addr.s_addr=ip;
#ifdef __APPLE__
    a.sin_len=sizeof(a);
#endif
#endif
    return a;
}
static uint32_t addr_ip(const bx_addr *a) {
#ifdef BX_PS4
    return a->ip;
#else
    return a->sin_addr.s_addr;
#endif
}
static uint16_t addr_port(const bx_addr *a) {
#ifdef BX_PS4
    return a->port;
#else
    return a->sin_port;
#endif
}
int bx_ipv4(const char *s,uint32_t *out) {
    unsigned char bytes[4];
    for(int i=0;i<4;i++) {
        if(*s<'0'||*s>'9') return -1;
        unsigned v=0, digits=0;
        while(*s>='0'&&*s<='9') { v=v*10+(unsigned)(*s++-'0'); if(++digits>3||v>255) return -1; }
        bytes[i]=(unsigned char)v;
        if(i<3) { if(*s++!='.') return -1; } else if(*s) return -1;
    }
    memcpy(out,bytes,4); return 0;
}
static char *trim(char *s) {
    while(*s==' '||*s=='\t') s++;
    size_t n=strlen(s); while(n&&(s[n-1]=='\n'||s[n-1]=='\r'||s[n-1]==' '||s[n-1]=='\t')) s[--n]=0;
    return s;
}
int bx_read_config(const char *path,bx_config *c) {
    memset(c,0,sizeof(*c)); c->remote_port=19132; c->listen_port=19132;
    FILE *f=fopen(path,"r"); if(!f) return -1;
    char line[256]; unsigned seen=0; int bad=0;
    while(fgets(line,sizeof(line),f)) {
        if(!strchr(line,'\n')&&!feof(f)) { bad=1; break; }
        char *s=trim(line); if(!*s||*s=='#'||*s==';') continue;
        char *eq=strchr(s,'='); if(!eq) { bad=1;break; } *eq++=0;
        char *key=trim(s), *value=trim(eq); unsigned bit=0;
        if(!strcmp(key,"enabled")) {bit=1; if(!strcmp(value,"true")) c->enabled=1; else if(strcmp(value,"false")) bad=1;}
        else if(!strcmp(key,"remote_ip")) {bit=2; if(strlen(value)>=16) bad=1; else strcpy(c->remote_ip,value);}
        else if(!strcmp(key,"console_ip")) {bit=4; if(strlen(value)>=16) bad=1; else strcpy(c->console_ip,value);}
        else if(!strcmp(key,"remote_port")||!strcmp(key,"listen_port")) {
            bit=!strcmp(key,"remote_port")?8:16; char *end; long v=strtol(value,&end,10);
            if(!*value||*end||v<1024||v>65535) bad=1;
            else if(bit==8)c->remote_port=(uint16_t)v; else c->listen_port=(uint16_t)v;
        } else {bad=1;break;}
        if(seen&bit)bad=1; seen|=bit;
    }
    if(ferror(f))bad=1;
    fclose(f);
    if(bad||!(seen&1))return -2;
    if(!c->enabled)return 0;
    uint32_t ip,local;
    if((seen&6)!=6||bx_ipv4(c->remote_ip,&ip)||bx_ipv4(c->console_ip,&local))return -2;
    unsigned char b[4]; memcpy(b,&ip,4);
    if(b[0]==0||b[0]>=224||ip==0xffffffffu)return -2;
    memcpy(b,&local,4); if(b[0]==0||b[0]>=224)return -2;
    if(ip==local && c->remote_port==c->listen_port)return -2;
    return 0;
}
static const unsigned char magic[16]={0,255,255,0,254,254,254,254,253,253,253,253,18,52,86,120};
size_t bx_rewrite_pong(unsigned char *p,size_t n,size_t cap,uint16_t port) {
    if(n<35||p[0]!=0x1c||memcmp(p+17,magic,16))return n;
    size_t text_n=((size_t)p[33]<<8)|p[34];
    if(text_n!=n-35||text_n>=1800)return n;
    char text[1800],out[2048]; memcpy(text,p+35,text_n);text[text_n]=0;
    if(strncmp(text,"MCPE;",5))return n;
    size_t used=0;int field=0;char *start=text;
    while(start<text+text_n) {
        char *end=strchr(start,';');if(!end)return n;
        char replacement[16];const char *value=start;size_t len=(size_t)(end-start);
        if(field==10||field==11) {snprintf(replacement,sizeof(replacement),"%u",field==10?port:0);value=replacement;len=strlen(value);}
        if(used+len+1>=sizeof(out))return n;
        memcpy(out+used,value,len);used+=len;out[used++]=';';field++;start=end+1;
    }
    if(field<12||35+used>cap)return n;
    p[33]=(unsigned char)(used>>8);p[34]=(unsigned char)used;memcpy(p+35,out,used);return used+35;
}
typedef struct {int fd;bx_addr peer;uint64_t last,window;unsigned count;} session;
int bx_relay(const bx_config *c,atomic_int *running,bx_log_fn log) {
    if(!c->enabled){log("disabled");return 0;}
    uint32_t remote_ip,console_ip,loopback;bx_ipv4("127.0.0.1",&loopback);
    if(bx_ipv4(c->remote_ip,&remote_ip)||bx_ipv4(c->console_ip,&console_ip))return -1;
    bx_addr remote=address(remote_ip,c->remote_port),bind_addr=address(0,c->listen_port);
    int listener=udp_open();if(listener<0){log("socket-failed");return -2;}
    /* Do not reuse the game's socket: fail instead of stealing its listener. */
    if(udp_bind(listener,&bind_addr)<0){udp_close(listener);log("port-in-use");return -3;}
    session slots[16];for(int i=0;i<16;i++)slots[i].fd=-1;
    log("relay-listening-experimental");
    while(atomic_load(running)) {
        unsigned char data[2049];uint64_t now=now_ms();
        for(int k=0;k<64;k++) {
            bx_addr peer;memset(&peer,0,sizeof(peer));int n=udp_recv(listener,data,sizeof(data),&peer);
            if(n<0)break;if(n==0||n>2048)continue;
            uint32_t src=addr_ip(&peer);if(src!=console_ip&&src!=loopback)continue;
            int idx=-1,free_idx=-1;
            for(int i=0;i<16;i++) {
                if(slots[i].fd<0){free_idx=i;continue;}
                if(addr_ip(&slots[i].peer)==src&&addr_port(&slots[i].peer)==addr_port(&peer))idx=i;
            }
            if(idx<0) {
                /* New sessions must start with a valid RakNet discovery/handshake. */
                int valid_ping=(data[0]==1||data[0]==2)&&n>=33&&!memcmp(data+9,magic,16);
                int valid_open=data[0]==5&&n>=18&&!memcmp(data+1,magic,16);
                if(free_idx<0||(!valid_ping&&!valid_open))continue;
                int fd=udp_open();if(fd<0)continue;
                if(udp_connect(fd,&remote)<0){udp_close(fd);continue;}
                idx=free_idx;slots[idx]=(session){fd,peer,now,now,0};log("session-opened");
            }
            session *s=&slots[idx];if(now-s->window>=1000){s->window=now;s->count=0;}
            if(++s->count>1024)continue;
            s->last=now;udp_write(s->fd,data,(size_t)n);
        }
        for(int i=0;i<16;i++) {
            session *s=&slots[i];if(s->fd<0)continue;
            if(now-s->last>60000){udp_close(s->fd);s->fd=-1;continue;}
            for(int k=0;k<32;k++) {
                int n=udp_read(s->fd,data,sizeof(data));if(n<0)break;if(n==0||n>2048)continue;
                size_t z=bx_rewrite_pong(data,(size_t)n,2048,c->listen_port);
                udp_send(listener,data,z,&s->peer);
            }
        }
        pause_loop();
    }
    for(int i=0;i<16;i++)if(slots[i].fd>=0)udp_close(slots[i].fd);
    udp_close(listener);log("relay-stopped");return 0;
}
