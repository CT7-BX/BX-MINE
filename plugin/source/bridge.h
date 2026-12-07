#ifndef BX_BRIDGE_H
#define BX_BRIDGE_H
#include <stdint.h>
#include <stddef.h>
#include <stdatomic.h>
typedef struct {
    char remote_ip[16];
    char console_ip[16];
    uint16_t remote_port;
    uint16_t listen_port;
    int enabled;
} bx_config;
typedef void (*bx_log_fn)(const char *);
int bx_read_config(const char *path, bx_config *cfg);
int bx_relay(const bx_config *cfg, atomic_int *running, bx_log_fn log);
size_t bx_rewrite_pong(unsigned char *packet, size_t len, size_t cap, uint16_t port);
int bx_ipv4(const char *text, uint32_t *network_order);
#endif
