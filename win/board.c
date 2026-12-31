/* The parts of the CMM2's own files that are not copied (tools/patches.py): the card's driver, the HDMI chip's, the start of
   a loadable program. */
#include "main.h"
#include "Hardware_Includes.h"
#include "ff.h"
#include "diskio.h"
#include "os.h"
extern void error(char *msg, ...);
#include "HdmiAudio.h"
int SDIOcard, SDspeedRun, CurrentSPISpeed, G3Hardware;
BYTE NotReadyDrive;
extern volatile BYTE SDCardStat;
int sdio_detect(void) { return 0; }
void sdio_test(char *p) { (void)p; error("Not available on Windows"); }
BYTE MDD_SDSPI_CardDetectState(void) { return 1; }                      /* A: is always there */
void disk_timerproc(void) { SDCardStat &= ~(STA_NODISK | STA_PROTECT); }
DSTATUS disk_status(BYTE d) { return d ? 0 : SDCardStat; }
void InitFileIO(void) { SDCardStat = STA_NOINIT; }
BYTE (*xchg_byte)(BYTE); void (*xmit_byte_multi)(const BYTE *, int); void (*rcvr_byte_multi)(BYTE *, int);
BYTE xchg_bitbang(BYTE d) { (void)d; return 0xFF; }
BYTE xchg_spi(BYTE d) { (void)d; return 0xFF; }
void xmit_bitbang_multi(const BYTE *b, int n) { (void)b; (void)n; }
void xmit_spi_multi(const BYTE *b, int n) { (void)b; (void)n; }
void rcvr_bitbang_multi(BYTE *b, int n) { memset(b, 0xFF, n); }
void rcvr_spi_multi(BYTE *b, int n) { memset(b, 0xFF, n); }
void MS7210_ResetStart(void) {}
void MS7210_Release(void) {}
int MS7210_Start(void) {                        /* a G3: 16-bit sound (HdmiAudio.c), every mode's picture whole; -testg2 (for tests) a G2 */
    G3Hardware = !OsOptionText("testg2");
    if(G3Hardware) HdmiAudioStart();
    return G3Hardware;
}
void MS7210_Mode(void) {}
void MS7210_Pll(RCC_PLL3InitTypeDef *p, int mode) { (void)p; (void)mode; }
const char *BoardSignOn(void) { return "MMBasic for Windows\r\n"; }
unsigned char *SbrkFloor(void) { return (unsigned char *)(uintptr_t)WinLim.heap; }
