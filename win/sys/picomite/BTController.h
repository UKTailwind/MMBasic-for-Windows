/* Bluetooth is Windows' own here: what WebMite_cmm2.c asks of the firmware's Bluetooth host, answered "none". */
#ifndef BTCONTROLLER_H
#define BTCONTROLLER_H
enum { BTC_NONE, BTC_CYW43, BTC_DONGLE };
#define BTController BTC_NONE
static inline int btc_available(void) { return 0; }
#endif
