/* The letter a key gives with this PC's own keyboard layout, for the interrupt: a table, made in the window's thread from what X, or else libxkbcommon, says of each
   key. MMBasic has the letters below 128 only (win/input.c), so any other is told as one letter that it has not; an accent waits for the letter it goes on. */
#include <SDL.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include "os.h"
#include "keys.h"
/* from USB's numbers for the keys, 0x04 to 0x38, to Linux's; X's are 8 more */
static const uint8_t Code[0x35] = {30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50, 49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 21, 44, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    28, 1, 14, 15, 57, 12, 13, 26, 27, 43, 43, 39, 40, 41, 51, 52, 53};
static uint32_t Tab[2][4][0x65]; static volatile int Now = -1;          /* [which][Shift 1, AltGr 2][key]: X's number for what it gives */

static struct {                                 /* libX11, as SDL has it loaded: a connection of our own */
    void *lib, *dpy; void *(*open)(const char *); int (*close)(void *); unsigned long (*sym)(void *, uint8_t, int, int); int (*state)(void *, unsigned, uint8_t *); int (*look)(void *, uint8_t, unsigned, unsigned *, unsigned long *);
} X; static int Group;
static int XGroup(void) { uint8_t s[64] = {0}; return X.dpy && !X.state(X.dpy, 0x100, s) ? s[0] : 0; }
static int XThere(void) {
    const char *d = SDL_GetCurrentVideoDriver();
    if(!d || strcmp(d, "x11")) return 0;
    if(!X.lib && (X.lib = dlopen("libX11.so.6", RTLD_NOW)) != NULL) { X.open = dlsym(X.lib, "XOpenDisplay"); X.close = dlsym(X.lib, "XCloseDisplay"); X.sym = dlsym(X.lib, "XkbKeycodeToKeysym"); X.look = dlsym(X.lib, "XkbLookupKeySym"); X.state = dlsym(X.lib, "XkbGetState"); }
    if(!X.lib || !X.open || !X.close || !X.sym || !X.state) return 0;
    if(X.dpy) X.close(X.dpy);                   /* (a new one has the new layout) */
    return (X.dpy = X.open(NULL)) != NULL;
}
static struct { void *lib, *map; int (*syms)(void *, uint32_t, uint32_t, uint32_t, const uint32_t **); } K;
static int KThere(void) {                       /* no X: by the name of the layout that this PC is set to */
    static char layout[40], variant[40]; struct { const char *rules, *model, *layout, *variant, *options; } n = {0}; void *c, *(*ctx)(int), *(*map)(void *, void *, int); const char *e = getenv("XKB_DEFAULT_LAYOUT"); char l[200]; FILE *f;
    if(K.map) return 1;
    if(!K.lib && (K.lib = dlopen("libxkbcommon.so.0", RTLD_NOW)) == NULL) return 0;
    if(!e || !*e) if((f = fopen("/etc/default/keyboard", "re")) != NULL) {
        while(fgets(l, sizeof(l), f)) if(sscanf(l, "XKBLAYOUT=\"%39[^\"\n]", layout) != 1 && sscanf(l, "XKBLAYOUT=%39[^\"\n]", layout) != 1 && sscanf(l, "XKBVARIANT=\"%39[^\"\n]", variant) != 1) sscanf(l, "XKBVARIANT=%39[^\"\n]", variant);
        fclose(f);
        if(*layout) n.layout = layout, n.variant = variant;
    }
    ctx = dlsym(K.lib, "xkb_context_new"); map = dlsym(K.lib, "xkb_keymap_new_from_names"); K.syms = dlsym(K.lib, "xkb_keymap_key_get_syms_by_level");
    return ctx && map && K.syms && (c = ctx(0)) != NULL && (K.map = map(c, &n, 0)) != NULL;
}
static uint32_t SymOf(int code, int group, int level) {
    const uint32_t *s;
    if(X.dpy) return X.sym(X.dpy, code + 8, group, level);
    return K.map && K.syms(K.map, code + 8, group, level, &s) > 0 ? s[0] : 0;
}
/* An on-screen keyboard, or a program that types, numbers its keys as it likes, and the desktop then has its list in place of the real one: a character may be where Esc was.
   What such a key gives is looked up in the real keyboard's table: that key is pressed in its place, with what it needs of Shift, AltGr and Ctrl (USB's bits) */
int KeysOdd;
int KeysOddKey(unsigned code, unsigned state, int *mods) {      /* its number for USB, 0: the real keyboard has none like it */
    static const struct { uint16_t sym; uint8_t usage; } other[] = {{0xFF0D, 0x28}, {0xFF1B, 0x29}, {0xFF08, 0x2A}, {0xFF09, 0x2B}, {' ', 0x2C}, {0xFF63, 0x49}, {0xFF50, 0x4A}, {0xFF55, 0x4B}, {0xFFFF, 0x4C},
        {0xFF57, 0x4D}, {0xFF56, 0x4E}, {0xFF53, 0x4F}, {0xFF51, 0x50}, {0xFF54, 0x51}, {0xFF52, 0x52}};
    unsigned long sym = 0; unsigned used;
    *mods = (state & 4 ? 0x01 : 0) | (state & 8 ? 0x04 : 0);
    if(!X.dpy || !X.look(X.dpy, code, state, &used, &sym) || !sym) return 0;
    if(sym >= 0xFFBE && sym <= 0xFFC9) return *mods |= state & 1 ? 0x02 : 0, 0x3A + sym - 0xFFBE;
    for(unsigned i = 0; i < sizeof(other) / sizeof(other[0]); i++) if(other[i].sym == sym) return *mods |= state & 1 ? 0x02 : 0, other[i].usage;
    for(int l = 0; l < 4; l++) for(int u = 4; u <= 0x64; u++) if(Tab[Now][l][u] == sym) return *mods |= (l & 1 ? 0x02 : 0) | (l & 2 ? 0x40 : 0), u;
    return 0;
}
void KeysMake(void) {
    int t = Now == 0; char all[60]; int n = 0;
    KeysOdd = XThere() && X.look && Now >= 0 && (X.sym(X.dpy, 9, 0, 0) != 0xFF1B || X.sym(X.dpy, 36, 0, 0) != 0xFF0D);
    if(KeysOdd) { OsLog("the keys are an on-screen keyboard's"); return; }
    if(!X.dpy && !KThere()) { OsLog("the keyboard's layout is not known: OPTION USBKEYBOARD's is used"); return; }
    Group = XGroup(); memset(Tab[t], 0, sizeof(Tab[t]));
    for(int u = 4; u <= 0x64; u = u == 0x38 ? 0x64 : u + 1) {
        int c = u == 0x64 ? 86 : Code[u - 4]; uint32_t *p[4]; for(int l = 0; l < 4; l++) p[l] = &Tab[t][l][u];
        for(int g = Group;; g = 0) { for(int l = 0; l < 4; l++) *p[l] = SymOf(c, g, l); if(*p[0] || !g) break; }     /* (a key that all the layouts have alike) */
        if(!*p[1]) *p[1] = *p[0];
        if(!*p[2]) *p[2] = *p[0];
        if(!*p[3]) *p[3] = *p[2] != *p[0] ? *p[2] : *p[1];
        if(u < 0x1E && *p[0] > 32 && *p[0] < 127) all[n++] = (char)*p[0];
    }
    all[n] = 0; __sync_synchronize(); Now = t;
    OsLog("the keyboard's layout, by %s, its group %d: %s", X.dpy ? "X" : "libxkbcommon", Group, all);
}
void KeysCheck(void) { if(X.dpy && XGroup() != Group) KeysMake(); }

/* X's number: a letter as in Latin-1, or one MMBasic has not; 0 none; an accent that waits: DEAD and what it is by itself */
#define DEAD 0x10000
static int Letter(int usage, int mods, int locks) {
    static const char dead[] = "`'^~\0\0.\"\0\"\0,"; int l = ((mods & 0x22) != 0) | ((mods & 0x40) != 0) << 1; uint32_t s;
    if(usage == 0x28) return '\r';
    if(usage == 0x2A) return 8;
    if(usage == 0x2B) return 9;
    if(usage == 0x2C) return ' ';
    s = Tab[Now][l][usage];
    if(locks & 2) { uint32_t a = Tab[Now][l & 2][usage], b = Tab[Now][l | 1][usage]; if((a >= 'a' && a <= 'z' && b == a - 32) || (a >= 0xE0 && a <= 0xFE && b == a - 32)) s = l & 1 ? a : b; }    /* (Caps Lock: letters only) */
    if(!s) return 0;
    if(s >= 0xFE50 && s < 0xFE50 + sizeof(dead)) return DEAD | (dead[s - 0xFE50] ? dead[s - 0xFE50] : 0xB7);
    if((s >= 0x20 && s < 0x7F) || (s >= 0xA0 && s < 0x100)) return s;
    return s >= 0xFD00 && s < 0x1000000 ? 0 : 0xFFFD;        /* (a key that does something) */
}
static int Joins(int accent, int c) {           /* is there such a letter? */
    static const struct { char a; const char *on; } k[] = {{'`', "aeiounwAEIOUNW"}, {'\'', "aeiouyclnrszAEIOUYCLNRSZ"}, {'^', "aeioucghjswyAEIOUCGHJSWY"}, {'~', "anoiuANOIU"}, {'"', "aeiouyAEIOUY"}, {',', "cstgklnrCSTGKLNR"}, {'.', "czgeiCZGEI"}};
    for(unsigned i = 0; i < sizeof(k) / sizeof(k[0]); i++) if(k[i].a == accent && c < 128) return strchr(k[i].on, c) != NULL;
    return c < 128 && ((c | 32) >= 'a' && (c | 32) <= 'z');
}
int OsKeyLetter(int usage, int mods, int locks, int press, uint16_t two[2]) {   /* how many letters, or -1: not a key with a letter */
    static int dead; int c;
    if(Now < 0 || !((usage >= 0x04 && usage <= 0x27) || (usage >= 0x2C && usage <= 0x38) || usage == 0x64)) { if(press && usage < 0xE0) dead = 0; return -1; }
    c = Letter(usage, mods, locks);
    if(!press) { if(!c || c & DEAD) return 0; two[0] = c; return 1; }
    if(!c) return 0;
    if(!dead) { if(c & DEAD) { dead = c & 0xFFFF; return 0; } two[0] = c; return 1; }
    int a = dead; dead = 0; c &= 0xFFFF;
    if(c == ' ' || (c == a && usage != 0x2C)) { two[0] = a; return 1; }         /* the accent alone */
    if(Joins(a, c)) { two[0] = 0xFFFD; return 1; }
    two[0] = a; two[1] = c;
    return 2;
}
