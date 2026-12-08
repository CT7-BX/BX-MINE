#ifndef BX_POWER_H
#define BX_POWER_H
#include <stddef.h>
int bx_power_parse(const char *text,size_t size,char token[65],int *enabled);
#ifdef BX_PS4
void bx_power_wake(void (*log)(const char *));
#endif
#endif
