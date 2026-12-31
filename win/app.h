/* Loadable programs and modules (win/app.c), for core/Src/Loader.c. */
#ifndef WIN_APP_H
#define WIN_APP_H
#include "cmm2img.h"
char *WinAppName(char *fname);
const cmm2xip_header *WinAppLoad(char *fname, cmm2img_header *h);              /* a program's file, or the exe's own of that name; or an error */
const cmm2xip_header *WinModLoad(int slot, char *fname, cmm2img_header *h);    /* a module, the same */
void *WinModMemory(int slot, uint32_t size, int which);                         /* its stack (0) or its heap (1) */
void WinModFree(int slot);
void WinAppDone(void);
void WinAppReset(void);
int WinInApp(void);
uint32_t WinAppStack(uint32_t asked);
extern uint32_t ldmodsp;
extern void *ldmodfn;
#endif
