#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <orbis/CommonDialog.h>
#include <orbis/MsgDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/NetCtl.h>
#include <orbis/libkernel.h>
#include "core.h"
#include "payload.h"

/* Follows OpenOrbis' system-dialog sample; no firmware offsets or kernel patches. */
static int dialog(const char *text,const char *first,const char *second) {
    OrbisMsgDialogParam param;OrbisMsgDialogUserMessageParam user;
    OrbisMsgDialogButtonsParam buttons;OrbisMsgDialogResult result;
    memset(&param,0,sizeof(param));memset(&user,0,sizeof(user));memset(&buttons,0,sizeof(buttons));memset(&result,0,sizeof(result));
    param.baseParam.size=sizeof(param.baseParam);
    param.baseParam.magic=(uint32_t)(ORBIS_COMMON_DIALOG_MAGIC_NUMBER+(uintptr_t)&param.baseParam);
    param.size=sizeof(param);param.mode=ORBIS_MSG_DIALOG_MODE_USER_MSG;param.userMsgParam=&user;
    user.msg=text;
    if(second){user.buttonType=ORBIS_MSG_DIALOG_BUTTON_TYPE_2BUTTONS;buttons.msg1=first;buttons.msg2=second;user.buttonsParam=&buttons;}
    else user.buttonType=ORBIS_MSG_DIALOG_BUTTON_TYPE_OK;
    int rc=sceMsgDialogInitialize();if(rc<0)return -1;
    rc=sceMsgDialogOpen(&param);
    if(rc<0){sceMsgDialogTerminate();return -1;}
    for(;;){
        OrbisCommonDialogStatus status=sceMsgDialogUpdateStatus();
        if(status==ORBIS_COMMON_DIALOG_STATUS_FINISHED)break;
        if(status==ORBIS_COMMON_DIALOG_STATUS_NONE){sceMsgDialogTerminate();return -1;}
        sceKernelUsleep(16000);
    }
    rc=sceMsgDialogGetResult(&result);sceMsgDialogTerminate();
    if(rc<0||result.result!=ORBIS_COMMON_DIALOG_RESULT_OK)return 0;
    return (int)result.buttonId;
}
static int local_ip(char ip[16]) {
    OrbisNetCtlInfo info;memset(&info,0,sizeof(info));
    sceNetCtlInit();
    if(sceNetCtlGetInfo(ORBIS_NET_CTL_INFO_IP_ADDRESS,&info)<0||!info.ip_address[0])return -1;
    memcpy(ip,info.ip_address,16);ip[15]=0;return 0;
}
static void install(int enabled) {
    char ip[16],text[2700];bx_result r;
    if(local_ip(ip)){dialog("Nao foi possivel detectar o IPv4 do PS4. Conecte o console a rede local e abra novamente.","OK",NULL);return;}
    int rc=bx_install("/data",bx_payload,sizeof(bx_payload),ip,enabled,&r);
    if(rc)snprintf(text,sizeof(text),"BX-MINE Config - configuracao nao concluida\n\n%s\n\nBackup, se criado:\n%s",r.message,r.backup);
    else snprintf(text,sizeof(text),"BX-MINE Config - configuracao concluida\n\n%s\n\nIPv4 do PS4: %s\nPonte: %s\n\nAtive Enable Plugin Loader no GoldHEN se ainda estiver desligado. Feche este app e abra Minecraft CUSA00265 / 03.43.\n\n%s",r.message,ip,enabled?"ATIVA (experimental)":"DESATIVADA (teste de carregamento)",enabled?"Entrada no servidor ainda depende do teste no console.":"Depois de 10 segundos, use Diagnostico neste app. Esperado no log: plugin-loaded-experimental e disabled.");
    dialog(text,"OK",NULL);
}
int main(void) {
    if(sceSysmoduleLoadModule(ORBIS_SYSMODULE_MESSAGE_DIALOG)<0||sceCommonDialogInitialize()<0){
        printf("BX-MINE Config: dialog initialization failed.\n");return 1;
    }
    for(;;){
        int choice=dialog("BX-MINE Config 0.2.0 - Auto Power\n\nInstala o plugin, detecta o IP local e configura o servidor BX-MINE na Falix. Preserva os outros plugins e faz backup antes de substituir arquivos.\n\nFeche Minecraft antes de continuar.\n\nA primeira instalacao usa a ponte desativada para verificar o carregamento. Jogar sem PSN/PS Plus ainda nao foi validado.","Instalar tudo","Mais opcoes");
        if(choice==1){install(0);continue;}
        if(choice!=2)break;
        choice=dialog("Auto Power\n\nAtive uma vez em bx-mine-power.4rt949zpj8.workers.dev e coloque bx-mine-power.ini na raiz do pendrive.\n\nA chave Falix fica cifrada no servico; o console recebe somente acesso para pedir o inicio. A Falix desliga quando o mundo fica vazio.","Automacao","Ponte / backup");
        if(choice==1){
            int option=dialog("Auto Power - mantenha Minecraft fechado.\n\nImportar USB procura bx-mine-power.ini na raiz do USB0 ou USB1. Desativar preserva o acesso local e deixa de enviar pedidos. Revogue os acessos pelo site se quiser invalida-los.","Importar USB","Desativar");
            bx_result power;
            if(option==1){const char *usb=access("/mnt/usb0/bx-mine-power.ini",F_OK)==0?"/mnt/usb0/bx-mine-power.ini":"/mnt/usb1/bx-mine-power.ini";bx_import_power("/data",usb,&power);dialog(power.message,"OK",NULL);}
            else if(option==2){bx_import_power("/data",NULL,&power);dialog(power.message,"OK",NULL);}
            continue;
        }
        if(choice!=2)break;
        choice=dialog("BX-MINE Config - teste da ponte\n\nAtivar configura enabled=true e atualiza o IPv4 local. O aplicativo nao altera autenticacao do Minecraft nem inicia a hospedagem Falix.\n\nMantenha Minecraft fechado durante a configuracao.","Ativar ponte","Outras opcoes");
        if(choice==1){install(1);continue;}
        if(choice!=2)break;
        choice=dialog("BX-MINE Config - manutencao\n\nDesativar reinstala a configuracao de teste com enabled=false, mantendo backup do estado anterior.","Desativar ponte","Backup / log");
        if(choice==1){install(0);continue;}
        if(choice!=2)break;
        choice=dialog("BX-MINE Config - recuperacao\n\nRestaurar desfaz a ultima operacao deste aplicativo. Se os arquivos tiverem alteracoes externas, a restauracao sera interrompida para preserva-las.","Restaurar backup","Diagnostico");
        bx_result r;
        if(choice==1){bx_restore("/data",&r);dialog(r.message,"OK",NULL);}
        else if(choice==2){bx_diagnose("/data",bx_payload,sizeof(bx_payload),&r);dialog(r.message,"OK",NULL);}
        else break;
        if(dialog("Voltar ao menu do BX-MINE Config?","Voltar","Sair")!=1)break;
    }
    return 0;
}
