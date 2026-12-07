#include "../plugin/source/bridge.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv) {
    assert(argc==2);
    uint32_t ip;
    assert(bx_ipv4("192.168.1.100",&ip)==0);
    const char *bad[]={"", "1.2.3", "1.2.3.4.5", "256.2.3.4", "-1.2.3.4", "1.2.3.4\n", "1111.2.3.4", "1..3.4"};
    for(size_t i=0;i<sizeof(bad)/sizeof(*bad);i++)assert(bx_ipv4(bad[i],&ip)<0);
    unsigned char packet[2048]={0x1c};
    const unsigned char magic[]={0,255,255,0,254,254,254,254,253,253,253,253,18,52,86,120};
    memcpy(packet+17,magic,16);
    const char *text="MCPE;world;999;26.34;2;8;123;BX;Survival;1;19132;19133;";
    size_t n=strlen(text);packet[33]=(unsigned char)(n>>8);packet[34]=(unsigned char)n;memcpy(packet+35,text,n);
    size_t z=bx_rewrite_pong(packet,n+35,sizeof(packet),23456);
    assert(z==n+35-4); /* 19133 replaced by 0; five-digit IPv4 port unchanged. */
    packet[z]=0;
    assert(strstr((char *)packet+35,";23456;0;")!=NULL);
    assert((((size_t)packet[33]<<8)|packet[34])==z-35);
    packet[17]=42;
    assert(bx_rewrite_pong(packet,z,sizeof(packet),1)==z);
    for(size_t i=0;i<35;i++)assert(bx_rewrite_pong(packet,i,sizeof(packet),1)==i);
    FILE *f=fopen(argv[1],"w");assert(f);fputs("enabled=false\n",f);fclose(f);
    bx_config cfg;assert(bx_read_config(argv[1],&cfg)==0&&!cfg.enabled);
    f=fopen(argv[1],"w");assert(f);fputs("enabled=true\nenabled=false\n",f);fclose(f);
    assert(bx_read_config(argv[1],&cfg)<0);
    f=fopen(argv[1],"w");assert(f);fputs("enabled=true\nremote_ip=192.0.2.1\nconsole_ip=192.168.1.100\nremote_port=19132\nlisten_port=19132\n",f);fclose(f);
    assert(bx_read_config(argv[1],&cfg)==0&&cfg.enabled);
    puts("C bridge: IPv4, malformed packets, Pong rewrite and config checks passed");
    return 0;
}
