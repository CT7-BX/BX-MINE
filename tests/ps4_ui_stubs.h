#ifndef BX_PS4_UI_STUBS_H
#define BX_PS4_UI_STUBS_H
/* Test-only ABI subset. Production builds include the real OpenOrbis headers. */
#include <stdint.h>
#include <stddef.h>
enum OrbisSysModuleInternal {
 ORBIS_SYSMODULE_INTERNAL_NETCTL=0x80000009u,
 ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE=0x80000010u,
 ORBIS_SYSMODULE_INTERNAL_USER_SERVICE=0x80000011u,
 ORBIS_SYSMODULE_INTERNAL_COMMON_DIALOG=0x80000018u,
 ORBIS_SYSMODULE_INTERNAL_NET=0x8000001cu
};
#define ORBIS_SYSMODULE_MESSAGE_DIALOG 4
#define ORBIS_KERNEL_PRIO_FIFO_LOWEST 767
#define ORBIS_COMMON_DIALOG_MAGIC_NUMBER 0xc0d1a109u
#define ORBIS_MSG_DIALOG_MODE_USER_MSG 1
#define ORBIS_MSG_DIALOG_BUTTON_TYPE_2BUTTONS 9
#define ORBIS_MSG_DIALOG_BUTTON_TYPE_OK 0
#define ORBIS_COMMON_DIALOG_RESULT_OK 0
#define ORBIS_COMMON_DIALOG_RESULT_USER_CANCELED 1
typedef enum {ORBIS_COMMON_DIALOG_STATUS_NONE=0,ORBIS_COMMON_DIALOG_STATUS_RUNNING=2,ORBIS_COMMON_DIALOG_STATUS_FINISHED=3} OrbisCommonDialogStatus;
typedef struct {int32_t priority;} OrbisUserServiceInitializeParams;
typedef struct {size_t size;uint8_t reserved[36];uint32_t magic;} OrbisCommonDialogBaseParam;
typedef struct {const char *msg1,*msg2;char reserved[32];} OrbisMsgDialogButtonsParam;
typedef struct {int32_t buttonType,padding;const char *msg;OrbisMsgDialogButtonsParam *buttonsParam;char reserved[24];} OrbisMsgDialogUserMessageParam;
typedef struct {
 OrbisCommonDialogBaseParam baseParam;size_t size;int32_t mode,padding;
 OrbisMsgDialogUserMessageParam *userMsgParam;void *progBarParam,*sysMsgParam;
 int32_t userId;char reserved[40];int32_t padding2;
} OrbisMsgDialogParam;
typedef struct {int32_t mode,result,buttonId;char reserved[32];} OrbisMsgDialogResult;
typedef union {char ip_address[16];char padding[256];} OrbisNetCtlInfo;
#define ORBIS_NET_CTL_INFO_IP_ADDRESS 14
uint32_t sceSysmoduleLoadModuleInternal(enum OrbisSysModuleInternal);
int32_t sceSysmoduleLoadModule(int32_t);
int32_t sceUserServiceInitialize(void *);
int32_t sceUserServiceGetInitialUser(int32_t *);
int32_t sceCommonDialogInitialize(void);
int32_t sceMsgDialogInitialize(void);
int32_t sceMsgDialogOpen(const OrbisMsgDialogParam *);
OrbisCommonDialogStatus sceMsgDialogUpdateStatus(void);
int32_t sceMsgDialogGetResult(OrbisMsgDialogResult *);
int32_t sceMsgDialogClose(void);
int32_t sceMsgDialogTerminate(void);
int32_t sceKernelUsleep(uint32_t);
int32_t sceNetInit(void);
int32_t sceNetCtlInit(void);
int32_t sceNetCtlGetInfo(int32_t,OrbisNetCtlInfo *);
int32_t sceSystemServiceLoadExec(const char *,const char *[]);
#endif
