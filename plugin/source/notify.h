#ifndef BX_NATIVE_NOTIFY_H
#define BX_NATIVE_NOTIFY_H
#include <stdio.h>
#include <string.h>
#include <orbis/libkernel.h>
/* Native OS notification. No network request or extra module is required. */
static inline int bx_native_notify(const char *message) {
    OrbisNotificationRequest request;
    memset(&request,0,sizeof(request));
    request.type=NotificationRequest;
    request.targetId=-1;
    snprintf(request.message,sizeof(request.message),"%s",message);
    return sceKernelSendNotificationRequest(0,&request,sizeof(request),0);
}
#endif
