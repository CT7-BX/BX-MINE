#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stddef.h>
#ifdef BX_CONFIG_UI_TEST
#include "../tests/ps4_ui_stubs.h"
#else
#include <orbis/CommonDialog.h>
#include <orbis/MsgDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/NetCtl.h>
#include <orbis/libkernel.h>
#include <orbis/Net.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include "../plugin/source/notify.h"
#endif
#include "core.h"
#include "payload.h"

#ifndef BX_CONFIG_LOG_PATH
#define BX_CONFIG_LOG_PATH "/data/bx-mine-config-startup.log"
#endif
#ifndef BX_CONFIG_BUNDLED_POWER_PATH
#define BX_CONFIG_BUNDLED_POWER_PATH "/app0/bx-mine-power.ini"
#endif
/* A configured private package carries a console capability, never a Falix key.
   Generic packages have no such file and preserve any existing activation. */
static int import_bundled_power(const char *root,const char *path,bx_result *result) {
    if(access(path,F_OK)!=0)return 1;
    return bx_import_power(root,path,result);
}
static int32_t dialog_user=0;
static int32_t last_dialog_api=-1,last_dialog_code=-1,last_dialog_button=-1;
static void ui_log(const char *event,int32_t rc) {
    char line[256];int n=snprintf(line,sizeof(line),"BX-MINE Config 0.2.3: %s rc=0x%08x\n",event,(unsigned)rc);
    int fd=open(BX_CONFIG_LOG_PATH,O_WRONLY|O_CREAT|O_APPEND,0644);
    if(fd>=0){if(n>0&&(size_t)n<sizeof(line)){ssize_t ignored=write(fd,line,(size_t)n);(void)ignored;fsync(fd);}close(fd);}
}
static void menu_error(void) {
    static int reported=0;
    ui_log("menu-read-error-staying-open",-1);
    if(!reported){
        reported=1;
#ifndef BX_CONFIG_UI_TEST
        char notice[256];
        snprintf(notice,sizeof(notice),"BX-MINE: erro no menu. API=%08x resultado=%08x botao=%d. O app continua aberto.",(unsigned)last_dialog_api,(unsigned)last_dialog_code,(int)last_dialog_button);
        int rc=bx_native_notify(notice);
        ui_log("menu-error-notification",rc);
#endif
    }
    sceKernelUsleep(1000000);
}
static int load_internal(enum OrbisSysModuleInternal module,const char *label) {
    ui_log(label,0);
    // The SDK declares an unsigned return; cast before testing an error code.
    int32_t rc=(int32_t)sceSysmoduleLoadModuleInternal(module);
    ui_log(label,rc);return rc<0?-1:0;
}
static int init_ui(void) {
    ui_log("main-enter",0);
    if(load_internal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE,"load-system-service")||
       load_internal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE,"load-user-service")||
       load_internal(ORBIS_SYSMODULE_INTERNAL_COMMON_DIALOG,"load-common-dialog"))return -1;
    OrbisUserServiceInitializeParams user;memset(&user,0,sizeof(user));user.priority=ORBIS_KERNEL_PRIO_FIFO_LOWEST;
    int32_t rc=sceUserServiceInitialize(&user);ui_log("user-initialize",rc);
    rc=sceUserServiceGetInitialUser(&dialog_user);ui_log("user-get-initial",rc);
    if(rc<0||dialog_user<0)return -1;
    rc=sceCommonDialogInitialize();ui_log("common-dialog-initialize",rc);if(rc<0)return -1;
    rc=sceSysmoduleLoadModule(ORBIS_SYSMODULE_MESSAGE_DIALOG);ui_log("load-message-dialog",rc);
    return rc<0?-1:0;
}
/* Load each library before its first call; no firmware offsets or kernel patches. */
static int dialog(const char *text,const char *first,const char *second) {
    last_dialog_api=last_dialog_code=last_dialog_button=-1;
    OrbisMsgDialogParam param;OrbisMsgDialogUserMessageParam user;
    OrbisMsgDialogButtonsParam buttons;
    union {OrbisMsgDialogResult value;unsigned char space[256];} result;
    char bounded[512];size_t length=0;
    while(text[length]&&length<sizeof(bounded)-1){unsigned char c=(unsigned char)text[length];bounded[length]=(c>=32&&c<127)||c=='\n'?(char)c:'?';length++;}
    bounded[length]=0;
    memset(&param,0,sizeof(param));memset(&user,0,sizeof(user));memset(&buttons,0,sizeof(buttons));memset(&result,0,sizeof(result));
    param.baseParam.size=sizeof(param.baseParam);
    param.baseParam.magic=(uint32_t)(ORBIS_COMMON_DIALOG_MAGIC_NUMBER+(uintptr_t)&param.baseParam);
    param.size=sizeof(param);param.mode=ORBIS_MSG_DIALOG_MODE_USER_MSG;param.userMsgParam=&user;
    param.userId=dialog_user;user.msg=bounded;
    if(second){user.buttonType=ORBIS_MSG_DIALOG_BUTTON_TYPE_2BUTTONS;buttons.msg1=first;buttons.msg2=second;user.buttonsParam=&buttons;}
    else user.buttonType=ORBIS_MSG_DIALOG_BUTTON_TYPE_OK;
    int rc=sceMsgDialogInitialize();last_dialog_api=rc;ui_log("dialog-initialize",rc);if(rc<0)return -1;
    rc=sceMsgDialogOpen(&param);
    last_dialog_api=rc;
    ui_log("dialog-open",rc);if(rc<0){sceMsgDialogTerminate();return -1;}
    for(;;){
        OrbisCommonDialogStatus status=sceMsgDialogUpdateStatus();
        if(status==ORBIS_COMMON_DIALOG_STATUS_FINISHED)break;
        if(status==ORBIS_COMMON_DIALOG_STATUS_NONE){ui_log("dialog-status-none",status);sceMsgDialogTerminate();return -1;}
        sceKernelUsleep(16000);
    }
    rc=sceMsgDialogGetResult(&result.value);ui_log("dialog-get-result",rc);
    last_dialog_api=rc;last_dialog_code=result.value.result;last_dialog_button=result.value.buttonId;
    /* Capture the answer before cleanup. FINISHED dialogs can already be
       closed, so cleanup errors must never erase a valid user selection. */
    ui_log("dialog-result-mode",result.value.mode);
    ui_log("dialog-result-code",result.value.result);
    ui_log("dialog-result-button",result.value.buttonId);
    int selected=-1;
    if(rc>=0){
        if(result.value.result==ORBIS_COMMON_DIALOG_RESULT_USER_CANCELED)selected=0;
        else if(result.value.result!=ORBIS_COMMON_DIALOG_RESULT_OK)ui_log("dialog-result-error",result.value.result);
        else if(result.value.buttonId==1||result.value.buttonId==2)selected=(int)result.value.buttonId;
        else ui_log("dialog-result-invalid",result.value.buttonId);
    }
    int close_rc=sceMsgDialogClose();ui_log("dialog-close",close_rc);
    int term_rc=sceMsgDialogTerminate();ui_log("dialog-terminate",term_rc);
    ui_log("dialog-choice",selected);return selected;
}
static int menu_dialog(const char *text,const char *first,const char *second) {
    int result=dialog(text,first,second);
    if(result<0)menu_error();
    return result;
}
static int local_ip(char ip[16]) {
    ui_log("local-ip-begin",0);
    if(load_internal(ORBIS_SYSMODULE_INTERNAL_NET,"load-net")||
       load_internal(ORBIS_SYSMODULE_INTERNAL_NETCTL,"load-netctl"))return -1;
    OrbisNetCtlInfo info;memset(&info,0,sizeof(info));
    int32_t rc=sceNetInit();ui_log("net-initialize",rc);
    rc=sceNetCtlInit();ui_log("netctl-initialize",rc);
    rc=sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS,&info);ui_log("netctl-get-ip",rc);
    info.ip_address[15]=0;
    if(rc<0||!info.ip_address[0]||!strcmp(info.ip_address,"0.0.0.0"))return -1;
    memcpy(ip,info.ip_address,16);ip[15]=0;return 0;
}
static void install(int enabled,int setup_power) {
    ui_log("install-selected",enabled);
    char ip[16],text[2700];bx_result r;
    if(local_ip(ip)){dialog("Nao foi possivel detectar o IPv4 do PS4. Conecte o console a rede local e abra novamente.","OK",NULL);return;}
    ui_log("install-files-begin",0);
    int rc=bx_install("/data",bx_payload,sizeof(bx_payload),ip,enabled,&r);ui_log("install-files-result",rc);
    bx_result power;int power_rc=1;
    if(!rc&&setup_power){power_rc=import_bundled_power("/data",BX_CONFIG_BUNDLED_POWER_PATH,&power);ui_log("bundled-power-result",power_rc);}
#ifndef BX_CONFIG_UI_TEST
    int notice=bx_native_notify(rc||power_rc<0?"BX-MINE: a configuracao nao foi concluida. Consulte a mensagem do configurador.":"BX-MINE 0.2.3: arquivos instalados e verificados. Ative Enable Plugin Loader no GoldHEN.");
    ui_log("install-result-notification",notice);
#endif
    if(rc)snprintf(text,sizeof(text),"BX-MINE Config - configuracao nao concluida\n\n%s\n\nBackup, se criado:\n%s",r.message,r.backup);
    else if(power_rc<0)snprintf(text,sizeof(text),"BX-MINE Config - instalacao parcial\n\nPlugin instalado; Auto Power nao importado.\n%s\n\nA configuracao anterior do Auto Power foi preservada. Verifique o arquivo do pacote antes de repetir.",power.message);
    else snprintf(text,sizeof(text),"BX-MINE Config - arquivos verificados\n\nIPv4: %s\nPonte: %s\nAuto Power: %s\n\nAtive Enable Plugin Loader no GoldHEN. Feche este app e abra Minecraft CUSA00265 / 03.43.\n\nA Falix pode exigir verificacao no navegador. Entrada no mundo ainda requer teste no PS4.\n\nBackup: %s",ip,enabled?"ATIVA (experimental)":"DESATIVADA (teste de carregamento)",power_rc==0?"ACESSO IMPORTADO DO PACOTE":"configuracao avulsa preservada",r.backup);
    dialog(text,"OK",NULL);
}
int main(void) {
    if(init_ui()<0){
        ui_log("startup-failed",-1);printf("BX-MINE Config: inspect /data/bx-mine-config-startup.log\n");return 1;
    }
    for(;;){
        int choice=menu_dialog("BX-MINE Config 0.2.3 - Auto Power\n\nInstala o plugin, detecta o IP e faz backup. Instalar tudo tambem importa o acesso incluido neste pacote, quando houver.\n\nFeche Minecraft. A ponte fica desativada para o primeiro teste. Ative Enable Plugin Loader no GoldHEN.\n\nA Falix pode exigir verificacao no navegador. Entrada no mundo sem PSN/PS Plus ainda nao foi validada.","Instalar tudo","Mais opcoes");
        if(choice==1){install(0,1);continue;}
        if(choice==0){if(menu_dialog("Fechar o BX-MINE Config?","Continuar","Sair")==2)break;continue;}
        if(choice!=2)continue;
        choice=menu_dialog("Auto Power\n\nAtive uma vez em bx-mine-power.4rt949zpj8.workers.dev e coloque bx-mine-power.ini na raiz do pendrive.\n\nA chave Falix fica cifrada no servico; o console recebe somente acesso para pedir o inicio. A Falix desliga quando o mundo fica vazio.","Automacao","Ponte / backup");
        if(choice==1){
            int option=menu_dialog("Auto Power - mantenha Minecraft fechado.\n\nImportar USB procura bx-mine-power.ini na raiz do USB0 ou USB1. Desativar preserva o acesso local e deixa de enviar pedidos. Revogue os acessos pelo site se quiser invalida-los.","Importar USB","Desativar");
            bx_result power;
            if(option==1){const char *usb=access("/mnt/usb0/bx-mine-power.ini",F_OK)==0?"/mnt/usb0/bx-mine-power.ini":"/mnt/usb1/bx-mine-power.ini";bx_import_power("/data",usb,&power);dialog(power.message,"OK",NULL);}
            else if(option==2){bx_import_power("/data",NULL,&power);dialog(power.message,"OK",NULL);}
            continue;
        }
        if(choice!=2)continue;
        choice=menu_dialog("BX-MINE Config - teste da ponte\n\nAtivar configura enabled=true e atualiza o IPv4 local. O aplicativo nao altera autenticacao do Minecraft nem inicia a hospedagem Falix.\n\nMantenha Minecraft fechado durante a configuracao.","Ativar ponte","Outras opcoes");
        if(choice==1){install(1,0);continue;}
        if(choice!=2)continue;
        choice=menu_dialog("BX-MINE Config - manutencao\n\nDesativar reinstala a configuracao de teste com enabled=false, mantendo backup do estado anterior.","Desativar ponte","Backup / log");
        if(choice==1){install(0,0);continue;}
        if(choice!=2)continue;
        choice=menu_dialog("BX-MINE Config - recuperacao\n\nRestaurar desfaz a ultima operacao deste aplicativo. Se os arquivos tiverem alteracoes externas, a restauracao sera interrompida para preserva-las.","Restaurar backup","Diagnostico");
        bx_result r;
        if(choice==1){bx_restore("/data",&r);dialog(r.message,"OK",NULL);}
        else if(choice==2){bx_diagnose("/data",bx_payload,sizeof(bx_payload),&r);dialog(r.message,"OK",NULL);}
        else continue;
        if(menu_dialog("Voltar ao menu do BX-MINE Config?","Voltar","Sair")==2)break;
    }
    ui_log("exit-requested",0);
    int32_t exit_rc=sceSystemServiceLoadExec("exit",NULL);ui_log("exit-returned",exit_rc);
    return 0;
}
