/* cyw43.h for Windows: the few names of the Wi-Fi chip's driver that the WEB commands use, with the driver's values.
   There is no such chip here: win/lwip.c answers for the PC's network. */
#ifndef CYW43_INCLUDED_CYW43_H
#define CYW43_INCLUDED_CYW43_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "lwip/netif.h"
#ifndef __unused
#define __unused __attribute__((unused))
#endif
typedef unsigned int uint;
enum { CYW43_ITF_STA, CYW43_ITF_AP };
#define CYW43_LINK_DOWN 0
#define CYW43_LINK_JOIN 1
#define CYW43_LINK_NOIP 2
#define CYW43_LINK_UP 3
#define CYW43_LINK_FAIL (-1)
#define CYW43_LINK_NONET (-2)
#define CYW43_LINK_BADAUTH (-3)
#define CYW43_AUTH_OPEN 0
#define CYW43_AUTH_WPA2_MIXED_PSK 0x00400006
#define CYW43_NO_POWERSAVE_MODE 0
#define CYW43_TRACE_ASYNC_EV 1
#define CYW43_IOCTL_GET_VAR 0x20C
#define CYW43_IOCTL_SET_VAR 0x20F
#define PICO_OK 0
#define PICO_ERROR_TIMEOUT (-2)
#define PICO_ERROR_NO_DATA (-3)
#define PICO_ERROR_BADAUTH (-7)
#define PICO_ERROR_CONNECT_FAILED (-8)
typedef struct { uint32_t _0[5]; uint8_t bssid[6]; uint16_t _1[2]; uint8_t ssid_len, ssid[33]; uint32_t _2[5]; uint16_t channel, _3; uint8_t auth_mode; int16_t rssi; } cyw43_ev_scan_result_t;
typedef struct { uint32_t version; } cyw43_wifi_scan_options_t;
typedef struct { struct netif netif[2]; uint8_t itf_state; uint32_t trace_flags; volatile uint32_t wifi_scan_state, wifi_join_state; } cyw43_t;
extern cyw43_t cyw43_state;
int cyw43_wifi_pm(cyw43_t *self, uint32_t pm);
int cyw43_wifi_link_status(cyw43_t *self, int itf);
int cyw43_tcpip_link_status(cyw43_t *self, int itf);
int cyw43_wifi_leave(cyw43_t *self, int itf);
void dhcp_stop(struct netif *n);
int cyw43_wifi_get_rssi(cyw43_t *self, int32_t *rssi);
int cyw43_ioctl(cyw43_t *self, uint32_t cmd, size_t len, uint8_t *buf, uint32_t iface);
int cyw43_wifi_scan(cyw43_t *self, cyw43_wifi_scan_options_t *opts, void *env, int (*result_cb)(void *, const cyw43_ev_scan_result_t *));
static inline bool cyw43_wifi_scan_active(cyw43_t *self) { return self->wifi_scan_state == 1; }
uint32_t cyw43_hal_ticks_us(void);
uint32_t cyw43_hal_ticks_ms(void);
uint32_t cyw43_cmm2_rand(void);
static inline void cyw43_cmm2_log(const char *f, ...) { (void)f; }
#endif
