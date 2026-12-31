/* What a program may have. An MMBasic for Windows is, unless told otherwise, a Colour Maximite 2 G3: the same memory, the same number of variables. OPTION MEMORY LARGE
   (or -large on the command line) gives a program the PC's. The CMM2's own files read these where they had constants (tools/patches.py). */
#ifndef LIMITS_H
#define LIMITS_H
#include <stdint.h>
typedef struct {
    int large;                                  /* the heap's megabytes; 0: a CMM2 G3's limits */
    int locals, globals, subs, gosubs, loops, temps, files, types, members;
    int progsize, load, edit, mapsize;        /* a program, as text while it is loaded, in the editor */
    uint32_t heap, heapexec, heapend, prog;
} WinLimits;
extern WinLimits WinLim;
/* the most they can be: the tables' sizes. (A variable's number is kept in 16 bits, a structure's type in 8) */
#define TOP_MAXLOCALVARS 4096
#define TOP_MAXGLOBALVARS 16384
#define TOP_MAXSUBFUN 8192
#define TOP_MAXGOSUB 1000
#define TOP_MAXFORLOOPS 1000
#define TOP_MAXDOLOOPS 1000
#define TOP_MAXTEMPSTRINGS 8192
#define TOP_MAXOPENFILES 128
#define TOP_MAX_STRUCT_TYPES 250
#define TOP_MAX_STRUCT_MEMBERS 100
#define WIN_HEAP_MAX 1024
#define WinHeapHas(a) ((uint32_t)(a) >= WinLim.heap && (uint32_t)(a) < WinLim.prog + (uint32_t)WinLim.progsize)
void WinLimitsSet(void);
int WinOption(char *p);                         /* OPTIONs of this version's own: 1, it was one */
void WinOptionList(void);
int WinOptionInfo(char *p, char *text);         /* MM.INFO(OPTION x) */
void WinOptionReset(void);
/* the settings that are not the CMM2's, in a text file beside its flash's: name=value */
int WinSetting(const char *name, int def);
void WinSettingPut(const char *name, int value);
const char *WinSettingText(const char *name); void WinSettingTextPut(const char *name, const char *v);
#endif
