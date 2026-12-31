/* The serial ports. A program's COMn is the PC's own COMn, any of them (1 to 255). The CMM2's three UARTs are not used:
   every port goes the way of its USB serial devices (Serial.c), whose driver, TinyUSB's, these are the calls of. */
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "tusb.h"
#include "os.h"
extern void tuh_cdc_rx_cb(uint8_t idx), tuh_cdc_tx_complete_cb(uint8_t idx);
static uint8_t Sent[CDC_PORTS];                 /* something was written, and "all sent" is still to be told */

int ComNumber(const char *s) {                  /* of COMn: ..., or 0 */
    int n = 0, i;
    if(strncasecmp(s, "COM", 3) != 0) return 0;
    for(i = 3; s[i] >= '0' && s[i] <= '9' && i < 7; i++) n = n * 10 + s[i] - '0';
    return s[i] == ':' && n >= 1 && n <= CDC_PORTS ? n : 0;
}
const char *WinComNone(int n) { return n == 1 && OsPins() ? "(pins 8 and 10) is not switched on in Linux" : "not found"; }
const char *WinComSetup(int idx) {              /* the port opened with what OPEN asked for; NULL, or why not */
    static char m[64];
    struct s_cdccom *p = &CdcCom[idx];
    int r = OsComOpen(idx + 1, p->baud, p->data_bits, p->parity == CDC_LINE_CODING_PARITY_ODD ? 1 : p->parity == CDC_LINE_CODING_PARITY_EVEN ? 2 : 0,
                      p->stop_bits == CDC_LINE_CODING_STOP_BITS_2 ? 2 : 1);
    if(r == 0) return NULL;
    sprintf(m, r == OSCOM_BUSY ? "COM%d is in use by another program" : r == OSCOM_REFUSED ? "COM%d does not have that baud rate or format" : r == OSCOM_DENIED ? "COM%d: this user may not use serial ports" : "COM%d not found", idx + 1);
    return m;
}
void WinResetComs(void) { for(int i = 1; i <= CDC_PORTS; i++) OsComClose(i); memset(Sent, 0, sizeof(Sent)); }

/* TinyUSB's calls, for the device numbered idx */
bool tuh_cdc_mounted(uint8_t idx) { return idx < CDC_PORTS && (OsComOpened(idx + 1) ? OsComAlive(idx + 1) : OsComThere(idx + 1)); }
uint32_t tuh_cdc_read(uint8_t idx, void *buf, uint32_t n) { return OsComRead(idx + 1, buf, n); }
bool tuh_cdc_read_clear(uint8_t idx) { char b[256]; while(OsComRead(idx + 1, b, sizeof(b)) > 0); return true; }
uint32_t tuh_cdc_write_available(uint8_t idx) {
    int n = CFG_TUH_CDC_TX_BUFSIZE - OsComWaiting(idx + 1);
    if(n <= 0) WinRelax();                      /* it is waiting for room */
    return n < 0 ? 0 : n;
}
uint32_t tuh_cdc_write(uint8_t idx, const void *buf, uint32_t n) {
    uint32_t room = CFG_TUH_CDC_TX_BUFSIZE - OsComWaiting(idx + 1);
    if((int)room <= 0) return 0;
    Sent[idx] = 1;
    return OsComWrite(idx + 1, buf, n < room ? n : room);
}
uint32_t tuh_cdc_write_flush(uint8_t idx) { (void)idx; return 0; }
void WinComClose(int idx) { OsComClose(idx + 1); Sent[idx] = 0; }

/* what TinyUSB does when it is called: what has come is taken, and a port that came back is set up again */
void ComTask(void) {
    static uint32_t looked;
    uint32_t now = HAL_GetTick();
    int news = OsComNews, look = now - looked >= 500;
    if(!news && !look) return;
    OsComNews = 0; __sync_synchronize();        /* (before the rings are looked at, or what comes just now is not seen) */
    if(look) looked = now;
    for(int i = 0; i < CDC_PORTS; i++) {
        struct s_cdccom *p = &CdcCom[i];
        if(!p->open) continue;
        if(OsComAlive(i + 1)) {
            tuh_cdc_rx_cb(i);
            if(Sent[i] && OsComWaiting(i + 1) == 0) { Sent[i] = 0; if(p->TX_interrupt != NULL) { p->TX_complete = true; IntSignal(); } }
        } else if(look && !p->setup) {
            if(OsComOpened(i + 1)) { tuh_cdc_rx_cb(i); OsComClose(i + 1); }
            if(OsComThere(i + 1)) p->setup = true;                  /* (CdcService opens it) */
        }
    }
}
void tuh_task_ext(uint32_t timeout_ms, bool in_isr) {
    static bool in; (void)timeout_ms; (void)in_isr;
    if(in) return;
    in = true; ComTask(); in = false;
}
void USBTask(void) { tuh_task_ext(0, false); }
