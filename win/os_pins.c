/* Windows: no computer that it runs on has the CMM2's connector (win/pins.c); lin/os_pins.c is a Raspberry Pi's. */
#include "os.h"
volatile int OsPinNews;
int OsPins(void) { return 0; }
void OsExact(int on) { (void)on; }
const char *OsPinSet(int g, int mode, int pull, int level, int edges) { (void)g; (void)mode; (void)pull; (void)level; (void)edges; return 0; }
void OsPinPut(int g, int level) { (void)g; (void)level; }
int OsPinGet(int g) { (void)g; return 0; }
int OsPinLevel(int g, uint32_t *n) { (void)g; *n = 0; return 0; }
int OsPinEdge(OsEdge *e) { (void)e; return 0; }
const char *OsPwmCan(int g, uint64_t per) { (void)g; (void)per; return 0; }
void OsPwm(int g, uint64_t per, uint64_t high) { (void)g; (void)per; (void)high; }
const char *OsPulses(int g, const uint8_t *p, int n, int a, int b, int c) { (void)g; (void)p; (void)n; (void)a; (void)b; (void)c; return 0; }
int OsI2cOpen(int bus, const char **why) { (void)bus; *why = 0; return 0; }
void OsI2cClose(int bus) { (void)bus; }
int OsI2cXfer(int bus, int addr, const uint8_t *w, int wn, uint8_t *r, int rn, uint32_t timeout) { (void)bus; (void)addr; (void)w; (void)wn; (void)r; (void)rn; (void)timeout; return 1; }
int OsSpiOpen(int bus, int mode, const char **why) { (void)bus; (void)mode; *why = 0; return 0; }
void OsSpiClose(int bus) { (void)bus; }
int OsSpiXfer(int bus, uint32_t hz, const uint8_t *t, uint8_t *r, int n, const char **why) { (void)bus; (void)hz; (void)t; (void)r; (void)n; *why = 0; return 0; }
int OsTemperature(double *t) { (void)t; return 0; }
