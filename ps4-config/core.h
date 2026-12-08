#ifndef BX_CONFIG_CORE_H
#define BX_CONFIG_CORE_H
#include <stddef.h>
typedef struct { char message[2048]; char backup[512]; } bx_result;
int bx_install(const char *root, const unsigned char *prx, size_t size,
               const char *console_ip, int enabled, bx_result *result);
int bx_restore(const char *root, bx_result *result);
int bx_import_power(const char *root,const char *source,bx_result *result);
int bx_diagnose(const char *root, const unsigned char *prx, size_t size, bx_result *result);
#ifdef BX_TEST
void bx_test_fail_at(int write_number);
#endif
#endif
