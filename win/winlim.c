/* winlim.c: what a program may have, and the options of this version's own (winlim.h) */
#include <stdio.h>
#include <stdlib.h>
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "winlim.h"
#include "os.h"
extern unsigned int *SDmap;
extern int ForLimit, DoLimit, GosubLimit, LocalLimit, TempLimit;

static WinLimits G3 = {0, 512, 1024, 512, 100, 100, 1024, 10, 32, 16, 0x80000, 0x80000, 1024 * 1024, 0x4000, 0xD0800000, 0xD1700000, 0xD1780000 - 0x100, 0xD1780000};
WinLimits WinLim;
#define LARGE_HEAP 512                          /* megabytes, if none are asked for */

void WinLimitsSet(void) {                       /* at each start, before the firmware's */
    const char *o = OsOptionText("large");
    int mb = o ? (atoi(o) > 0 ? atoi(o) : LARGE_HEAP) : WinSetting("memory", 0);
    WinLim = G3;
    if(mb > 0) {
        if(mb < 16) mb = 16;
        if(mb > WIN_HEAP_MAX) mb = WIN_HEAP_MAX;
        if(OsLargeMemory(OS_LARGE, (uint32_t)mb << 20, OS_LARGE_PROG, 16 << 20, OS_LARGE_MAP, mb * 1024 + 4096))
            WinLim = (WinLimits){mb, TOP_MAXLOCALVARS, TOP_MAXGLOBALVARS, TOP_MAXSUBFUN, TOP_MAXGOSUB, TOP_MAXFORLOOPS, TOP_MAXTEMPSTRINGS, TOP_MAXOPENFILES, TOP_MAX_STRUCT_TYPES,
                TOP_MAX_STRUCT_MEMBERS, 16 << 20, 32 << 20, 32 << 20, mb * 1024 + 4096, OS_LARGE, OS_LARGE + ((uint32_t)mb << 20) - 0x80000, OS_LARGE + ((uint32_t)mb << 20) - 0x100, OS_LARGE_PROG};
        else OsLog("large memory: %d MB not to be had", mb);
    } else OsLargeMemory(0, 0, 0, 0, 0, 0);
    ForLimit = MAXFORLOOPS; DoLimit = MAXDOLOOPS; GosubLimit = MAXGOSUB; LocalLimit = MAXLOCALVARS; TempLimit = MAXTEMPSTRINGS;
    SDmap = (unsigned int *)(uintptr_t)(WinLim.large ? OS_LARGE_MAP : 0x30000000);
}

/* ---- the settings: name=value, a line each ---- */
#define SETTINGS 32
static struct { char name[24], value[256]; } Set[SETTINGS];
static int NSet = -1;
static void SettingsRead(void) {
    char l[300], *q; FILE *f;
    if(NSet >= 0) return;
    NSet = 0;
    if((f = OsSettings(0)) == NULL) return;
    while(NSet < SETTINGS && fgets(l, sizeof(l), f)) {
        l[strcspn(l, "\r\n")] = 0;
        if((q = strchr(l, '=')) == NULL) continue;
        *q++ = 0;
        snprintf(Set[NSet].name, sizeof(Set[0].name), "%s", l); snprintf(Set[NSet++].value, sizeof(Set[0].value), "%s", q);
    }
    fclose(f);
}
const char *WinSettingText(const char *name) {              /* "" if there is none */
    SettingsRead();
    for(int i = 0; i < NSet; i++) if(!strcmp(Set[i].name, name)) return Set[i].value;
    return "";
}
int WinSetting(const char *name, int def) { const char *t = WinSettingText(name); return *t ? atoi(t) : def; }
void WinSettingTextPut(const char *name, const char *value) {
    int i; FILE *f;
    SettingsRead();
    for(i = 0; i < NSet && strcmp(Set[i].name, name); i++) {}
    if(i == SETTINGS || (i < NSet && !strcmp(Set[i].value, value))) return;
    if(i == NSet) { snprintf(Set[i].name, sizeof(Set[i].name), "%s", name); NSet++; }
    snprintf(Set[i].value, sizeof(Set[i].value), "%s", value);
    if((f = OsSettings(1)) == NULL) return;
    for(i = 0; i < NSet; i++) if(Set[i].value[0]) fprintf(f, "%s=%s\n", Set[i].name, Set[i].value);
    fclose(f);
}
void WinSettingPut(const char *name, int value) { char t[16]; sprintf(t, "%d", value); WinSettingTextPut(name, t); }

/* ---- the options ---- */
extern int WinPathOption(char *p);                          /* wincmd.c */
int WinOption(char *p) {
    char *tp, *q; int mb = 0;
    if((tp = checkstring(p, "MEMORY")) != NULL) {
        if((q = checkstring(tp, "LARGE")) != NULL) {
            mb = LARGE_HEAP;
            if(*q == ',') mb = getint(q + 1, 16, WIN_HEAP_MAX);
            else if(*q) error("Syntax");
        } else if(!checkstring(tp, "CMM2")) error("Syntax");
        if(CurrentLinePtr) error("Invalid in a program");
        WinSettingPut("memory", mb);
        _excep_code = RESTART_NOAUTORUN;
        SoftReset();
        return 1;
    }
    return WinPathOption(p);
}
void WinOptionList(void) {
    char s[60];
    if(*WinSettingText("path")) { MMPrintString("OPTION DEFAULT PATH \""); MMPrintString((char *)WinSettingText("path")); MMPrintString("\"\r\n"); }
    if(WinLim.large) { sprintf(s, "OPTION MEMORY LARGE, %d\r\n", WinLim.large); MMPrintString(s); }
}
int WinOptionInfo(char *p, char *text) {
    if(checkstring(p, "MEMORY")) { if(WinLim.large) sprintf(text, "LARGE,%d", WinLim.large); else strcpy(text, "CMM2"); return 1; }
    if(checkstring(p, "DEFAULT PATH")) { strcpy(text, *WinSettingText("path") ? WinSettingText("path") : "A:/"); return 1; }
    return 0;
}
void WinOptionReset(void) { WinSettingPut("memory", 0); WinSettingTextPut("path", ""); }
