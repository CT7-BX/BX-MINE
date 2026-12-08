#define BX_CONFIG_UI_TEST
#define BX_CONFIG_LOG_PATH "/dev/null"
#define main bx_config_native_entry
#include "../ps4-config/main.c"
#undef main
#include <assert.h>
#include <stdlib.h>
static int system_loaded,user_loaded,common_loaded,message_loaded,net_loaded,netctl_loaded,common_initialized;
static int dialog_open,dialog_closed,result_read;
static int net_calls,netctl_calls,info_calls,fail_netctl,fail_info,result_error,result_cancel,button=1;
static int close_error,terminate_error,scrub_result,exit_calls;
static OrbisMsgDialogResult *last_result;
static const int (*answers)[2];static size_t answer_count,answer_index;
static char last_message[512];
uint32_t sceSysmoduleLoadModuleInternal(enum OrbisSysModuleInternal id){
 switch(id){
  case ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE:system_loaded=1;break;
  case ORBIS_SYSMODULE_INTERNAL_USER_SERVICE:user_loaded=1;break;
  case ORBIS_SYSMODULE_INTERNAL_COMMON_DIALOG:common_loaded=1;break;
  case ORBIS_SYSMODULE_INTERNAL_NET:net_loaded=1;break;
  case ORBIS_SYSMODULE_INTERNAL_NETCTL:if(fail_netctl)return 0x80550001u;netctl_loaded=1;break;
  default:assert(0);
 }return 0;
}
int32_t sceSysmoduleLoadModule(int32_t id){assert(id==ORBIS_SYSMODULE_MESSAGE_DIALOG);assert(common_loaded&&common_initialized);message_loaded=1;return 0;}
int32_t sceUserServiceInitialize(void *p){assert(user_loaded&&p);return 0;}
int32_t sceUserServiceGetInitialUser(int32_t *p){assert(user_loaded);*p=0x12345;return 0;}
int32_t sceCommonDialogInitialize(void){assert(common_loaded);common_initialized=1;return 0;}
int32_t sceMsgDialogInitialize(void){assert(message_loaded&&common_initialized&&!dialog_open);dialog_closed=0;result_read=0;return 0;}
int32_t sceMsgDialogOpen(const OrbisMsgDialogParam *p){
 assert(p->baseParam.size==sizeof(p->baseParam));
 assert(p->baseParam.magic==(uint32_t)(ORBIS_COMMON_DIALOG_MAGIC_NUMBER+(uintptr_t)&p->baseParam));
 assert(p->size==sizeof(*p)&&p->userId==0x12345);
 assert(strlen(p->userMsgParam->msg)<sizeof(last_message));strcpy(last_message,p->userMsgParam->msg);
 dialog_open=1;return 0;
}
OrbisCommonDialogStatus sceMsgDialogUpdateStatus(void){assert(dialog_open);return ORBIS_COMMON_DIALOG_STATUS_FINISHED;}
int32_t sceMsgDialogGetResult(OrbisMsgDialogResult *r){
 assert(dialog_open&&!dialog_closed);result_read=1;
 /* An oversized foreign write must remain inside the caller's guarded buffer. */
 memset(r,0,128);r->mode=1;r->result=result_cancel?1:0;r->buttonId=button;
 if(answers){assert(answer_index<answer_count);r->result=answers[answer_index][0];r->buttonId=answers[answer_index][1];answer_index++;}
 last_result=r;
 return result_error?-1:0;
}
int32_t sceMsgDialogClose(void){assert(dialog_open&&result_read);dialog_closed=1;dialog_open=0;if(scrub_result)memset(last_result,0,128);return close_error?-1:0;}
int32_t sceMsgDialogTerminate(void){assert(dialog_closed&&!dialog_open);return terminate_error?-1:0;}
int32_t sceKernelUsleep(uint32_t n){(void)n;return 0;}
int32_t sceNetInit(void){assert(net_loaded);net_calls++;return 0;}
int32_t sceNetCtlInit(void){assert(net_loaded&&netctl_loaded);netctl_calls++;return 0;}
int32_t sceNetCtlGetInfo(int32_t type,OrbisNetCtlInfo *p){
 assert(type==14&&net_loaded&&netctl_loaded&&net_calls&&netctl_calls);info_calls++;
 if(fail_info)return -1;
 strcpy(p->ip_address,"192.168.1.7");return 0;
}
int32_t sceSystemServiceLoadExec(const char *p,const char *args[]){assert(system_loaded);assert(!strcmp(p,"exit")&&!args);if(answers)assert(answer_index==answer_count);exit_calls++;return 0;}
int main(void){
 const char *root=getenv("BX_UI_TEST_ROOT");assert(root);
 char bundled[1024],installed[1024],content[128]={0};bx_result power;
 snprintf(bundled,sizeof(bundled),"%s/bundled.ini",root);
 snprintf(installed,sizeof(installed),"%s/bx-mine-power.ini",root);
 assert(import_bundled_power(root,bundled,&power)==1);
 const char *fixture="enabled=true\ntoken=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n";
 FILE *file=fopen(bundled,"wb");assert(file);assert(fwrite(fixture,1,strlen(fixture),file)==strlen(fixture));assert(fclose(file)==0);
 assert(import_bundled_power(root,bundled,&power)==0);
 file=fopen(installed,"rb");assert(file);assert(fread(content,1,sizeof(content)-1,file)==strlen(fixture));assert(fclose(file)==0);assert(!strcmp(content,fixture));
 file=fopen(bundled,"wb");assert(file);assert(fputs("enabled=true\ntoken=invalid\n",file)>=0);assert(fclose(file)==0);
 assert(import_bundled_power(root,bundled,&power)<0);
 memset(content,0,sizeof(content));file=fopen(installed,"rb");assert(file);assert(fread(content,1,sizeof(content)-1,file)==strlen(fixture));assert(fclose(file)==0);assert(!strcmp(content,fixture));
 assert(init_ui()==0);
 assert(dialog("Start","Install","Other")==1);
 button=2;assert(dialog("More","One","Two")==2);
 /* A FINISHED dialog may report already-closed/already-terminated during
    cleanup. Both choices must survive, even if cleanup clears the result. */
 close_error=1;scrub_result=1;button=1;
 assert(dialog("Install despite closed state","Install","More")==1);
 terminate_error=1;button=2;
 assert(dialog("More despite terminated state","Install","More")==2);
 close_error=terminate_error=scrub_result=0;
 char long_message[1024];memset(long_message,'a',sizeof(long_message)-1);long_message[1023]=0;
 assert(dialog(long_message,"OK",NULL)==2);assert(strlen(last_message)==511);
 result_error=1;assert(dialog("Read error","Install","Other")==-1);result_error=0;
 result_cancel=1;assert(dialog("Canceled","Install","Other")==0);result_cancel=0;
 button=17;assert(dialog("Unexpected answer","Install","Other")==-1);button=1;
 char ip[16];assert(local_ip(ip)==0);assert(!strcmp(ip,"192.168.1.7"));
 net_calls=netctl_calls=info_calls=0;net_loaded=netctl_loaded=0;fail_netctl=1;
 assert(local_ip(ip)<0);assert(net_calls==0&&netctl_calls==0&&info_calls==0);
 fail_netctl=0;fail_info=1;assert(local_ip(ip)<0);assert(info_calls==1);
 /* Exercise the real outer menu: an invalid result and submenu cancellation
    must return to the menu, and only an explicit Exit may close the app. */
 const int flow[][2]={{0,17},{0,2},{1,0},{1,0},{0,1},{1,0},{0,2}};
 fail_info=0;answers=flow;answer_count=sizeof(flow)/sizeof(flow[0]);answer_index=0;
 assert(bx_config_native_entry()==0);assert(answer_index==answer_count&&exit_calls==1);answers=NULL;
 puts("Config UI regression checks passed: module loading, signed failures, dialog lifecycle, bounded messages and result validation.");return 0;
}
