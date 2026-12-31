/* hw.c: the registers that a loadable program uses itself */
#ifndef WIN_HW_H
#define WIN_HW_H
#include "cmm2win.h"
void WinHwPll3(RCC_PLL3InitTypeDef *p);
void WinHwMode(LTDC_HandleTypeDef *h);
void WinHwLayer(LTDC_HandleTypeDef *h, LTDC_LayerCfgTypeDef *c, int n);
void WinHwAddress(uint32_t a, int n);
void WinHwLineEvent(uint32_t line);
uint32_t WinHwLine(double part);
int WinHwChanged(void);                         /* a program has the display otherwise than the firmware set it */
int WinHwPicture(OsFrame *f, uint32_t *bytes, int *hs);
void WinHwFill(OsFrame *f);
void WinHwSettle(void);
void WinHwDone(void);
uint32_t WinHw(uint32_t address);
extern int WinHwUsed;                           /* the program looked at a register since this was last cleared */
int WinTimerIs(void *timer);
extern uint64_t WinBack; void WinCount5(void);                       /* hal.c, for pins.c */
void WinPinTick(void); void WinPinEdges(void); void WinPinsReset(void); void WinCountStart(int on);
uint32_t WinCycles(void), WinScanline(void);
const cmm2win_services *WinHwServices(void);
#endif
