/* What Bluetooth and the C library's heap would give. */
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
extern void error(char *msg, ...);
/* Bluetooth: the PC's own is Windows' business */
uint32_t *volatile BtRing; volatile uint32_t BtRingW; int BtStarted; volatile bool bt_tlv_dirty;
static uint8_t nun[256]; void *const BtNunstruct = nun; volatile int BtNunfoundc[4]; char *BtNunInterruptc[4];
void bt_keyboard_poll(void) {}
void bt_info(unsigned char *tp, char *out) { (void)tp; *out = 0; }
extern int PicoFlavour(void);
void cmd_bluetooth(void) { if(!PicoFlavour()) error("Not available on Windows"); }  /* (taken with OPTION PICOMITE, and does nothing) */
int LoaderNoSbrk;
uint32_t SystemHeapFree(void) { return 0x4000000; }
int SbrkUnused(void) { return 1; }
