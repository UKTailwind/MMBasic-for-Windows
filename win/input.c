/* What is typed: the window's keys as a USB keyboard's reports to KeyboardMap.c, their letters from Windows' own layout,
   and the clipboard's text as if typed. In the interrupt thread, the interpreter stopped. */
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "tusb.h"
#include "keyboard.h"
#include "KeyboardMap.h"
#include "os.h"
extern int cursorenable, cursorhidden;
extern void USBMouseAttached(int slot), WinMouseAt(int x, int y, int wheel, int buttons), PadsReset(void), PadTick(void);
extern int caps_lock, num_lock, scroll_lock;
extern int WinTyped; extern volatile char ConsoleRxBuf[]; extern volatile int ConsoleRxBufHead, ConsoleRxBufTail;
void USR_KEYBRD_ProcessData(uint8_t data);
extern const uint8_t *keylayout, UKkeyValue[], USkeyValue[], DEkeyValue[], FRkeyValue[], ESkeyValue[], BEkeyValue[];
static int Locks;
static void SetLocks(void) { num_lock = Locks & 1; caps_lock = Locks >> 1 & 1; scroll_lock = Locks >> 2 & 1; }

/* KeyboardMap.c asks for the letter a key gives (patches.py): -1 for a key without one, or one that MMBasic has no
   character for, which the firmware's own tables then have a say in */
static int One(int n, const uint16_t *c) { return n < 0 ? -1 : n == 0 ? 0 : *c < 128 ? *c : -1; }
int WinKeyChar(int key, int mods) {             /* KEYDOWN(: only a look */
    uint16_t c[2] = {0}; int m;
    if((mods & 0x11) && !(mods & 0x40)) return key < 0x04 ? -1 : (m = OsKeyLetter(key, 0, 0, 0, c)) == 1 && ((c[0] | 32) >= 'a' && (c[0] | 32) <= 'z') ? (c[0] & 31) : -1;
    return One(OsKeyLetter(key, mods, Locks, 0, c), c);
}
uint8_t WinKeyPress(int key, int mods) {        /* a key has gone down: accents wait for their letter */
    extern uint8_t APP_MapKeyToUsage(uint8_t, int);
    uint16_t c[2] = {0}; int n;
    if(mods & 0x99) return APP_MapKeyToUsage(key, mods);
    n = OsKeyLetter(key, mods, Locks, 1, c);
    if(n == 2 && c[0] < 128 && c[1] < 128) { USR_KEYBRD_ProcessData((uint8_t)c[0]); return (uint8_t)c[1]; }
    if(n == 1 && c[0] < 128) return (uint8_t)c[0];
    return n == 0 ? 0 : APP_MapKeyToUsage(key, mods);
}

static void Type(char c) {
    ConsoleRxBuf[ConsoleRxBufHead] = c; WinTyped = 1;
    ConsoleRxBufHead = (ConsoleRxBufHead + 1) % CONSOLE_RX_BUF_SIZE;
    if(OnKeyGOSUB != NULL) IntSignal();
}
volatile int WinPasteTo;                        /* set by the CMM2's code where it waits for keys (patches.py) */
static void Pasted(void) {                      /* a little at a time, as there is room */
    static int cr;
    for(int i = 0; i < 128; i++) {
        int n = (ConsoleRxBufHead - ConsoleRxBufTail + CONSOLE_RX_BUF_SIZE) % CONSOLE_RX_BUF_SIZE, c, kind;
        if(n > 128) return;
        if((c = OsPasteGet(&kind)) < 0) { cr = 0; return; }
        if(c == '\n' && cr) { cr = 0; continue; }
        cr = c == '\r';
        if(c == '\t' && kind != PASTE_KEYS) c = ' ';                    /* (a TAB at the prompt finds file names) */
        if(c != '\r' && c != '\n') { Type((char)c); continue; }
        Type('\r');
        if(kind == PASTE_FILE) Type('\n');                              /* AUTOSAVE writes what comes, as from a terminal */
    }
}
void WinPasteEnd(void) {                        /* at the prompt: the rest of a file's text, AUTOSAVE having stopped, is not commands */
    WinPasteTo = PASTE_KEYS;
    if(OsPasting() == PASTE_FILE) { OsPasteStop(); ConsoleRxBufTail = ConsoleRxBufHead; }
}
int WinClipIn(uint32_t *seq, const char **t) {  /* the editor's paste: Windows' text if it is newer than the editor's own; its length, or 0 */
    int n = 0;
    if(OsClipSeq() == *seq || (*t = OsClipGet(&n)) == NULL) return 0;
    *seq = OsClipSeq();
    return n;
}
/* A program puts the mouse somewhere. A game does so all the time, to the middle, and takes what it has moved since for
   its movement: so Windows' pointer is moved by the difference, not to the place, and what the hand does meanwhile, and the
   parts of a pixel, are not lost. Each of the window's words says how much of that it had done by then (bx, by). If the
   pointer was not where MMBasic had the mouse (a new MODE puts that in the middle), it goes to the place itself (sets). */
extern volatile struct s_nunstruct mousestruct[4];
int WinAppMouse;
static int AtX = -1, AtY, ByX, ByY, Sets;
void WinMouseTo(int c, int x, int y) {
    volatile struct s_nunstruct *m = &mousestruct[c]; uint32_t was = __get_PRIMASK();
    __disable_irq();
    int dx = x - m->ax, dy = y - m->ay, by = c == 2 && m->ax == AtX && m->ay == AtY;
    m->ax = x; m->ay = y;
    if(c == 2 && by && (dx || dy)) { ByX += dx; ByY += dy; OsPointerBy(dx, dy, HRes, VRes); }
    else if(c == 2 && !by) { Sets++; OsPointerTo(x, y, HRes, VRes); }
    if(c == 2) AtX = x, AtY = y;
    __set_PRIMASK(was);
}
void WinMouseIs(int *x, int *y, int *w, int *h) { *x = mousestruct[2].ax; *y = mousestruct[2].ay; *w = HRes; *h = VRes; }     /* (for the window) */
void LayerInputTick(void) {
    OsInput e;
    extern bool USBenabled;
    if(!USBenabled) return;
    if(HID[0].Device_type == 0) {               /* the keyboard is always there, in the first slot, and the mouse in the second */
        HID[1].Device_type = HID_ITF_PROTOCOL_MOUSE; HID[1].Device_address = 2; HID[1].active = true; HID[1].report_requested = true;
        USBMouseAttached(1);
        PadsReset();
        HID[0].Device_type = HID_ITF_PROTOCOL_KEYBOARD; HID[0].Device_address = 1; HID[0].active = true; HID[0].report_requested = true;
        int k = Option.USBKeyboard;
        keylayout = k == CONFIG_US ? USkeyValue : k == CONFIG_DE ? DEkeyValue : k == CONFIG_FR ? FRkeyValue : k == CONFIG_ES ? ESkeyValue : k == CONFIG_BE ? BEkeyValue : UKkeyValue;
        SetLocks();
    }
    while(OsInputGet(&e)) {
        if(e.kind == OSI_KEYS) {
            hid_keyboard_report_t r; memset(&r, 0, sizeof(r));
            Locks = e.locks; SetLocks();
            r.modifier = e.mods; memcpy(r.keycode, e.keys, 6);
            { extern uint8_t KeyRaw[8]; memcpy(KeyRaw, &r, 8); }       /* (for apps, keys_raw: on the CMM2 tuh_hid_report_received_cb does it) */
            memcpy((void *)&HID[0].report[1], &r, sizeof(r)); HID[0].report[0] = sizeof(r); HID[0].report_timer = 0;
            process_kbd_report(&r, 0);
            SetLocks();
        } else if(e.kind == OSI_MOUSE) {
            int x = (int)(e.x * HRes + 0.01f) + ByX - e.bx, y = (int)(e.y * VRes + 0.01f) + ByY - e.by;
            if(HRes <= 0) continue;
            if(e.sets != Sets) x = mousestruct[2].ax, y = mousestruct[2].ay;        /* from before a program put it elsewhere */
            AtX = x < 0 ? 0 : x >= HRes ? HRes - 1 : x; AtY = y < 0 ? 0 : y >= VRes ? VRes - 1 : y;
            WinMouseAt(AtX, AtY, e.wheel, e.buttons);
        } else if(e.kind == OSI_BREAK) {
            OsPasteStop();
            MMAbort = true; ConsoleRxBufHead = ConsoleRxBufTail; IntSignal();
        } else if(e.kind == OSI_PASTE) Type('V' & 31);
    }
    if(MMAbort) OsPasteStop();
    Pasted();
    PadTick();
    OsWindowPointer(!(cursorenable && !cursorhidden) && !WinAppMouse);      /* MMBasic's own pointer, the program's, or Windows' */
}
extern int TextChanged;                         /* Editor.c; cleared at the prompt (wincmd.c) */
const char *OsCloseQuestion(void) { return TextChanged ? "The text in the editor has changes that are not saved. Close MMBasic and lose them?" : NULL; }
void OsTitleTick(void) {                        /* the program's name in the window's title */
    static char was[STRINGSIZE + 80]; char t[STRINGSIZE + 80]; const char *n = NULL, *e;
    char *m = *(char *volatile *)&ProgMemory;       /* (another thread's: NULL for a moment after a reset, so it is read once) */
    if(m && ImageIsCurrentAt(m)) n = m + T_NEWLINE_HDR + IMAGE_NAME;
    if(n && (e = strrchr(n, '/')) != NULL) n = e + 1;
    if(n && *n) snprintf(t, sizeof(t), "%.200s - MMBasic", n); else strcpy(t, "MMBasic");
    if(OsMouseHint()) strcat(t, " - "), strcat(t, OsMouseHint());
    if(!strcmp(t, was)) return;
    strcpy(was, t);
    char u[700]; int k = 0;
    for(e = t; *e && k < 690; e++) if((uint8_t)*e < 128) u[k++] = *e; else u[k++] = '?';
    u[k] = 0;
    OsWindowTitle(u);
}
