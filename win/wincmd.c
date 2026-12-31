/* wincmd.c: the commands and functions that only MMBasic for Windows has (the 5.07 version's): SYSTEM, QUIT, RESTART, CONSOLE, TCP, TRON, TROFF, BACKLIGHT; GETIP$(, COMPORT(,
   GAMEPAD(; LIST COM PORTS, PLAY CONVERT, MATH(UPSAMPLE), MM.INFO(ENVVAR), the old GAMEPAD, TURTLE and GUI BEEP words. They are not in MMBasic's tables: each is looked for only where a
   program would stop with an error, so a Colour Maximite's program can have a SUB called Quit or an array called gamepad(). */
#include "MMBasic_Includes.h"
#include "Hardware_Includes.h"
#include "Thread.h"
#include "keyboard.h"
#include "USBGamepad.h"
#include "turtle.h"
#include "os.h"
#include "os_net.h"
int FatWindowsPath(const char *p, char *os);
int FatFromWindows(const char *os, char *p, int n);
int FatFolder(const char *p);
const char *WinSettingText(const char *name); void WinSettingTextPut(const char *name, const char *v);
extern char filepath[]; extern void DefaultModeSet(int first, int force);
extern char EndLine[];
extern void command_print(char *cmd);
extern void cmd_trace(void), cmd_play(void), cmd_gamepad(void), cmd_chdir(void), cmd_run(void);
static OsRun *Running;
static NetS Tcp = NET_NONE;
static int ConsoleWas = -1;                     /* OPTION CONSOLE while CONSOLE prints; -1: it does not */

void WinNoHardware(void) {                      /* SETPIN, I2C, SPI, PWM and the rest: tools/patches.py */
    if(PicoFlavour() != PICO_NONE && !strcasecmp(commandname(cmdtoken), "SetPin")) {
        char *p = strrchr(cmdline, ',');        /* SETPIN rx, tx, COM1: which every PicoMite program gives before OPEN "COM1:" */
        if(p && (checkstring(p + 1, "COM1") || checkstring(p + 1, "COM2"))) return;
    }
    error("Not available on Windows");
}

static void Tidy(void) {                        /* what an error left */
    if(ConsoleWas >= 0) { OptionConsole = ConsoleWas; ConsoleWas = -1; }
    if(Running) { OsRunEnd(Running, 1); Running = NULL; }
}
static void ConsoleSent(void) {                 /* QUIT and RESTART: what was printed just before goes out first, as long as it moves */
    extern volatile int ConsoleTxBufHead, ConsoleTxBufTail; int at = ConsoleTxBufTail; uint64_t t = OsMicros();
    while((ConsoleTxBufHead != ConsoleTxBufTail || OsConsoleBusy()) && OsMicros() - t < 1000000) {
        if(at != ConsoleTxBufTail) { at = ConsoleTxBufTail; t = OsMicros(); }
        OsSleepMs(1);
    }
}
static void TcpShut(void) { if(Tcp != NET_NONE) { NetClose(Tcp, 0); Tcp = NET_NONE; } }
static void Wait(void) { CheckAbort(); WinRelax(); }

/* ---- SYSTEM command$ [, string$ | , integer%()]: what it prints goes to the console or into the variable, a long string if an array; with & at its end it is left to run ---- */
static void System(char *p) {
    char cmd[STRINGSIZE], dir[1200], *b, *to = NULL; int n, room = 0, len = 0, i; long long *count = NULL;
    getargs(&p, 3, ",");
    if(argc != 1 && argc != 3) error("Syntax");
    strcpy(cmd, getCstring(argv[0]));
    if(!*cmd) error("Syntax");
    if(FatWindowsPath(".", dir)) strcpy(dir, OsHomeDir());
    if(argc == 3) {
        to = findvar(argv[2], V_FIND | V_EMPTY_OK);
        struct s_vartbl *v = VREC(VarIndex);
        if(v->type & T_CONST) error("Cannot change a constant");
        if(v->type & T_INT) {
            if(!DimIsRealArray(v->dimtbl[0]) || !DimIsEnd(v->dimtbl[1])) error("Argument 2 must be a string or an integer array");
            count = (long long *)to; to += 8; room = (DimUpper(v->dimtbl[0]) - OptionBase) * 8;
        } else if(v->type & T_STR) { to = findvar(argv[2], V_FIND); room = VREC(VarIndex)->size; to++; }
        else error("Argument 2 must be a string or an integer array");
    }
    for(n = strlen(cmd); n && cmd[n - 1] == ' '; n--) {}
    if(cmd[n - 1] == '&' && argc == 1) {
        cmd[n - 1] = 0;
        OsRun *q = OsRunStart(cmd, dir, 0);
        if(!q) error("The command could not be started");
        OsRunEnd(q, 0);
        return;
    }
    b = GetTempMemory(4096);
    if((Running = OsRunStart(cmd, dir, to ? 1 : 2)) == NULL) error("The command could not be started");
    while((n = OsRunRead(Running, b, 4096)) >= 0) {
        if(!n) { Wait(); continue; }
        if(!to) { for(i = 0; i < n; i++) if(b[i] != '\r') { if(b[i] == '\n') MMPrintString("\r\n"); else MMputchar(b[i]); } CheckAbort(); continue; }
        for(i = 0; i < n; i++) if(b[i] != '\r') {            /* (each line's end is LF CR, as the 5.07 version left it) */
            if(len < room) to[len++] = b[i];
            if(b[i] == '\n' && len < room) to[len++] = '\r';
        }
    }
    OsRunEnd(Running, 0); Running = NULL;
    if(to) {
        while(len && (to[len - 1] == '\n' || to[len - 1] == '\r')) len--;
        if(count) *count = len; else to[-1] = len;
    } else if(MMCharPos > 1) MMPrintString("\r\n");
}

/* ---- the network by the old words: one connection, to a server ---- */
static uint32_t Address(char *name) {
    uint32_t ip; int k = NetName(name), r;
    if(k < 0) error("Not found");
    while((r = NetNameDone(k, &ip)) == 0) Wait();
    if(r < 0) error("Not found");
    return ip;
}
static void TcpCmd(char *p) {
    char *tp; int r, e, n;
    if((tp = checkstring(p, "CLIENT"))) {
        char name[STRINGSIZE]; uint32_t ip; int port;
        getargs(&tp, 3, ",");
        if(argc != 3) error("Syntax");
        if(Tcp != NET_NONE) error("Already open");
        strcpy(name, getCstring(argv[0])); port = getint(argv[2], 1, 65535);
        ip = Address(name);
        if((Tcp = NetTcpConnect(ip, port, &e)) == NET_NONE) error("Not connected");
        unsigned long long t = mSecTimer;
        while((r = NetTcpState(Tcp)) == 0 && mSecTimer - t < 20000) Wait();
        if(r != 1) { TcpShut(); error(r == NET_LOST ? "Connection refused" : "No answer"); }
    } else if((tp = checkstring(p, "SEND"))) {
        unsigned char *s = (unsigned char *)getstring(tp); char b[STRINGSIZE];
        if(Tcp == NET_NONE) error("Not open");
        n = *s; memcpy(b, s + 1, n);
        for(r = 0; r < n; r += e) if((e = NetSend(Tcp, b + r, n - r)) < 0) error("The connection is lost"); else if(!e) Wait();
    } else if((tp = checkstring(p, "RECEIVE"))) {
        char *s = findvar(tp, V_FIND);
        if(!(VREC(VarIndex)->type & T_STR) || VREC(VarIndex)->type & T_CONST) error("Invalid variable");
        if(Tcp == NET_NONE) error("Not open");
        while((r = NetRecv(Tcp, s + 1, VREC(VarIndex)->size)) == NET_WAIT) Wait();
        *s = r > 0 ? r : 0;                     /* (empty: the server has closed the connection) */
    } else if((tp = checkstring(p, "CLOSE"))) {
        if(Tcp == NET_NONE) error("Not open");
        TcpShut();
    } else error("Syntax");
}

/* ---- statements that MMBasic has no command or SUB for ---- */
int WinCommand(char *p) {
    static const char *const words[] = {"SYSTEM", "QUIT", "RESTART", "CONSOLE", "TCP", "TRON", "TROFF", "BACKLIGHT", NULL};
    char *t = SymExpandStatement(p), *a = NULL; int k;
    for(k = 0; words[k] && !(a = checkstring(t, (char *)words[k])); k++) {}
    if(!words[k]) return 0;
    Tidy();
    ThreadMainOnly();
    switch(k) {
    case 0: System(a); break;
    case 1: checkend(a); CloseAllFiles(); ConsoleSent(); OsExit(0); break;
    case 2: checkend(a); ConsoleSent(); _excep_code = RESTART_NOAUTORUN; SoftReset(); break;
    case 3: ConsoleWas = OptionConsole; OptionConsole = 1; cmdline = a; command_print(a); Tidy(); break;
    case 4: TcpCmd(a); break;
    case 5: case 6: checkend(a); cmdline = (char *)(k == 5 ? "ON\0\0" : "OFF\0\0"); cmd_trace(); break;
    }
    return 1;
}

/* ---- functions, at a name with a bracket that is no FUNCTION of the program's ---- */
static int Pad(void) { for(int n = 1; n <= HID_SLOTS; n++) if(USBGamepadState(n, NULL, NULL) >= 0) return n; return 0; }
int WinNameIs(const char *p, const char *end) {             /* 1 GETIP$, 2 COMPORT, 3 GAMEPAD */
    int n = end - p, c;
    if(issymbol(*p)) p = SymSpelling(p, &n);
    else if(n && (end[-1] == '$' || end[-1] == '%')) n--;
    c = *p & 0xDF;
    return c != 'G' && c != 'C' ? 0 : n == 5 && !strncasecmp(p, "GETIP", 5) ? 1 : n != 7 ? 0 : !strncasecmp(p, "COMPORT", 7) ? 2 : !strncasecmp(p, "GAMEPAD", 7) ? 3 : 0;
}
int WinFunction(int k, char *bracket, MMFLOAT *f, long long *i64, char **s, int *t) {
    static const char *const names[] = {"getip$()", "comport()", "gamepad()"}; char *a, *e; int n, len;
    if(findvar((char *)names[k - 1], V_FIND | V_EMPTY_OK | V_NOFIND_NULL | V_QUIET) != NULL) return 0;      /* (an array of the program's) */
    a = SymExpandStatement(bracket); e = getclosebracket(a); len = e - a - 1;
    char *arg = GetTempMemory(STRINGSIZE + 2);
    memcpy(arg, a + 1, len); arg[len] = 0;
    skipspace(arg);
    (void)f;
    *t = T_INT;
    if(k == 1) {
        uint32_t ip = Address(getCstring(arg));
        *s = GetTempStrMemory(); sprintf(*s, "%d.%d.%d.%d", (int)(ip & 255), (int)(ip >> 8 & 255), (int)(ip >> 16 & 255), (int)(ip >> 24)); CtoM(*s);
        *t = T_STR;
    } else if(k == 2) *i64 = OsComThere(getint(arg, 1, 255)) != 0;
    else {
        int v[6] = {128, 128, 128, 128, 0, 0}, b; static const char *const w[] = {"LX", "LY", "RX", "RY", "L", "R"};
        n = Pad(); b = n ? USBGamepadAxes(n, v) : 0;
        *i64 = 0;
        if(checkstring(arg, "B")) *i64 = b;
        else if(checkstring(arg, "T")) {
            extern int USBGamepadKind(int n);
            int y = n ? USBGamepadKind(n) : 0;
            *s = GetTempStrMemory();
            strcpy(*s, !y ? "" : y == GAMEPAD_XBOX || y == GAMEPAD_XINPUT ? "Xbox" : y == GAMEPAD_PS4 ? "PlayStation 4" : y == GAMEPAD_PS3 ? "PlayStation 3" : "Gamepad"); CtoM(*s);
            *t = T_STR;
        } else { for(k = 0; k < 6 && !checkstring(arg, (char *)w[k]); k++) {} if(k == 6) error("Syntax"); *i64 = v[k]; }
    }
    return 1;
}

/* ---- MODE -n is mode n on the whole screen, until a MODE n or the default mode; 21 is 1920 x 1000 and 22 is 480 x 320 (19 and 20 in the 5.07 version, which are other modes of the
   Colour Maximite's): each a mode of the CMM2's with a size of its own, as OPTION PICOMITE's are ---- */
static int FullByMode, Extra;
static void Whole(int on) { if(on != FullByMode) { FullByMode = on; OsWindowFull(on); } }
void WinModeDefault(void) { Whole(0); }
int WinModeAsked(char *p, char *depth, int max) {
    long long n = getinteger(p), m = n < 0 ? -n : n; int c = depth ? getinteger(depth) : 8;
    if(m != 21 && m != 22 && (m < 1 || m > max)) error("% is invalid (valid is % to %)", (int)n, 1, max);
    if(m == 21 && c != 8 && c != 16) error("Mode 21 has 8 and 16-bit colour only");
    if(m == 22 && (c == 1 || c == 4)) error("Mode 22 has 8, 12, 16 and 32-bit colour only");
    Whole(n < 0);
    return m;
}
int WinModeSize(int *mode, int *w, int *h, int *font) {
    int m = *mode < 0 ? -*mode : *mode;
    Extra = m == 21 || m == 22 ? m : 0;
    if(!Extra) return 0;
    *w = m == 21 ? 1920 : 480; *h = m == 21 ? 1000 : 320;
    if(!*font && m == 22) *font = (6 << 4) | 1;
    m = m == 21 ? 16 : 4;
    *mode = *mode < 0 ? -m : m;
    return 1;
}
int WinModeNow(void) { return Extra ? Extra : VideoMode; }

/* ---- words of commands that MMBasic has: 1, it was one of them ---- */
int WinGamepadCmd(char *p) {                    /* GAMEPAD ON [int [, mask]] | OFF | VIBRATE 0 to 100 | STOP: every pad there may be */
    char *tp, t[STRINGSIZE]; int n, v;
    if(checkstring(p, "OFF")) { for(n = 1; n <= HID_SLOTS; n++) { sprintf(t, "INTERRUPT DISABLE %d", n); cmdline = t; cmd_gamepad(); } return 1; }
    if((tp = checkstring(p, "ON"))) {
        if(!*tp || *tp == '\'') return 1;
        if(strlen(tp) > 200) error("Syntax");
        for(n = 1; n <= HID_SLOTS; n++) { sprintf(t, "INTERRUPT ENABLE %d,%s", n, tp); t[strlen(t) + 1] = 0; cmdline = t; cmd_gamepad(); }
        return 1;
    }
    if((tp = checkstring(p, "VIBRATE"))) v = getint(tp, 0, 100) * 255 / 100;
    else if(checkstring(p, "STOP")) v = 0;
    else return 0;
    if((n = Pad()) != 0) { extern int USBGamepadKind(int n); int y = USBGamepadKind(n); if(y == GAMEPAD_PS4 || y == GAMEPAD_XINPUT) { sprintf(t, "HAPTIC %d,%d,%d", n, v, v); cmdline = t; cmd_gamepad(); } }
    return 1;
}
int WinTurtleCmd(char *p, void *state) {     /* the lines and dots that do not move it */
    char *tp; TurtleState *u = state;
    if(checkstring(p, "DRAW TURTLE")) { u->visible = 1; draw_turtle_cursor(u); return 1; }
    if((tp = checkstring(p, "DRAW PIXEL")) || (tp = checkstring(p, "FILL PIXEL"))) {
        int c = checkstring(p, "DRAW PIXEL") ? u->pen_color : u->fill_color;
        getargs(&tp, 3, ",");
        if(argc != 3) error("Syntax");
        DrawPixel(getint(argv[0], 0, HRes), getint(argv[2], 0, VRes), c); return 1;
    }
    if((tp = checkstring(p, "DRAW LINE"))) {
        getargs(&tp, 7, ",");
        if(argc != 7) error("Syntax");
        DrawLine(getint(argv[0], 0, HRes), getint(argv[2], 0, VRes), getint(argv[4], 0, HRes), getint(argv[6], 0, VRes), -u->pen_width, u->pen_color); return 1;
    }
    if((tp = checkstring(p, "DRAW CIRCLE"))) {
        getargs(&tp, 5, ",");
        if(argc != 5) error("Syntax");
        DrawCircle(getint(argv[0], 0, HRes), getint(argv[2], 0, VRes), getint(argv[4], 0, HRes), 1, u->pen_color, -1, 1.0); return 1;
    }
    return 0;
}
int WinGuiCmd(char *p) {
    char *tp, t[60];
    if(!(tp = checkstring(p, "BEEP"))) return 0;
    sprintf(t, "TONE 650,650,%d", *tp && *tp != '\'' ? (int)getint(tp, 1, 1000000) : 500);
    cmdline = t; cmd_play();
    return 1;
}
int WinListCmd(char *p) {
    char *tp, port[20], name[STRINGSIZE], s[STRINGSIZE + 40];
    if((tp = checkstring(p, "FILE ALL"))) { char *t = GetTempStrMemory(); strcpy(t, "ALL "); strncat(t, tp, STRINGSIZE - 8); cmdline = t; return 0; }
    if(!(tp = checkstring(p, "COM PORTS"))) return 0;
    checkend(tp);
    for(int k = 0; OsComName(k, port, name); k++) { sprintf(s, "%-8s%s\r\n", port, name); MMPrintString(s); }
    return 1;
}
static const char *DefaultPath(void) { const char *d = WinSettingText("path"); return *d ? d : "A:/"; }
int WinInfo(char *p) {
    char *tp;
    if((tp = checkstring(p, "ENVVAR"))) { char n[STRINGSIZE], *b = GetTempStrMemory(); strcpy(n, getCstring(tp)); OsEnv(n, b, STRINGSIZE); sret = b; CtoM(sret); targ = T_STR; return 1; }
    if(checkstring(p, "DEFAULT PATH")) { sret = GetTempStrMemory(); strcpy(sret, DefaultPath()); CtoM(sret); targ = T_STR; return 1; }
    if(checkstring(p, "FONTCOUNT")) { iret = FontTable[gui_font >> 4][3]; targ = T_INT; return 1; }
    if(checkstring(p, "WIDTH")) { iret = HRes / gui_font_width; targ = T_INT; return 1; }
    if(checkstring(p, "FAST TIME")) { iret = OsCounter(); targ = T_INT; return 1; }
    return 0;
}
/* MATH(UPSAMPLE a!(), b!(), fin, fout): a!()'s samples, at the rate fin, made into fout's by a sinc of six terms: how many. (As the 5.07 version counted them) */
int WinMath(char *p) {
    char *tp; MMFLOAT *x, *y, *d[2], in, out; int n[2], j, i, count;
    if(!(tp = checkstring(p, "UPSAMPLE"))) return 0;
    getargs(&tp, 7, ",");
    if(argc != 7) error("Argument count");
    for(i = 0; i < 2; i++) {
        d[i] = (MMFLOAT *)findvar(argv[i * 2], V_FIND | V_EMPTY_OK | V_NOFIND_ERR);
        struct s_vartbl *v = VREC(VarIndex);
        if(!(v->type & T_NBR) || !DimIsRealArray(v->dimtbl[0]) || !DimIsEnd(v->dimtbl[1])) error("Argument % must be a floating point array", i + 1);
        n[i] = DimUpper(v->dimtbl[0]) - OptionBase + 1;
    }
    in = getnumber(argv[4]); out = getnumber(argv[6]);
    if(in <= 0) error("Invalid input frequency");
    if(out < in) error("Invalid output frequency");
    count = n[0] < 6 ? 0 : 1 + (int)((n[0] - 6) / (in / out));
    if(count > n[1]) error("Output array size");
    x = d[0]; y = GetTempMemory(count * sizeof(MMFLOAT) + 8);
#define SINC(a) ((a) == 0.0 ? 1.0 : sin(M_PI * (a)) / (M_PI * (a)))
    for(j = 0; j < count; j++) {
        MMFLOAT b = j * (in / out), a; i = (int)b; a = b - i;
        y[j] = x[i] * SINC(2 + a) + x[i + 1] * SINC(1 + a) + x[i + 2] * SINC(a) + x[i + 3] * SINC(1 - a) + x[i + 4] * SINC(2 - a) + x[i + 5] * SINC(3 - a);
    }
    memcpy(d[1], y, count * sizeof(MMFLOAT));
    fret = count; targ = T_NBR;
    return 1;
}

/* ---- PLAY CONVERT in$, out$: a MIDI file of several tracks (format 1) made into one of a single track (format 0) ---- */
typedef struct { uint32_t t, at, n; uint8_t status; } Ev;
static uint32_t Var(const uint8_t *b, uint32_t *p, uint32_t end) { uint32_t v = 0; while(*p < end) { uint8_t c = b[(*p)++]; v = v << 7 | (c & 127); if(!(c & 128)) break; } return v; }
static void PutVar(uint8_t **o, uint32_t v) { int k; for(k = 28; k && !(v >> k); k -= 7) {} for(; k; k -= 7) *(*o)++ = 128 | (v >> k & 127); *(*o)++ = v & 127; }
#define BE32(b) ((uint32_t)(b)[0] << 24 | (b)[1] << 16 | (b)[2] << 8 | (b)[3])
static void Convert(char *p) {
    char in[STRINGSIZE], outf[STRINGSIZE]; FIL *f = GetTempMemory(sizeof(FIL)); UINT got; uint8_t *b, *o, *o0; Ev *e; uint32_t size, at, n = 0, k, tracks;
    getargs(&p, 3, ",");
    if(argc != 3) error("Syntax");
    getfullfilepath(getCstring(argv[0]), in); getfullfilepath(getCstring(argv[2]), outf);
    if(f_open(f, in, FA_READ) != FR_OK) error("Cannot find $", in);
    size = f_size(f);
    if(size > 8 << 20) { f_close(f); error("$ is not a MIDI file", in); }
    b = GetTempMemory(size + 16);
    f_read(f, b, size, &got); f_close(f);
    if(got < 14 || memcmp(b, "MThd", 4)) error("$ is not a MIDI file", in);
    if(b[9] == 0) error("$ is MIDI format 0 already", in);
    if(b[9] != 1) error("$ is not MIDI format 1", in);
    for(int pass = 0; pass < 2; pass++) {       /* counted, then kept */
        e = pass ? GetTempMemory((n + 1) * sizeof(Ev)) : NULL;
        n = 0; tracks = b[10] << 8 | b[11]; at = 8 + BE32(b + 4);
        while(tracks && at + 8 <= got) {
            uint32_t len = BE32(b + at + 4), end = at + 8 + len, q = at + 8, t = 0; uint8_t st = 0;
            if(end > got || end < at) end = got;
            if(!memcmp(b + at, "MTrk", 4)) {
                tracks--;
                while(q < end) {
                    uint32_t from, m; uint8_t s;
                    t += Var(b, &q, end);
                    if(q >= end) break;
                    if(b[q] & 128) s = b[q++]; else s = st;
                    if(s < 128) error("$ is damaged", in);
                    from = q;
                    if(s == 0xFF) { uint8_t kind = b[q++]; m = Var(b, &q, end); q += m; if(kind == 0x2F) break; }
                    else if(s >= 0xF0) { m = Var(b, &q, end); q += m; }
                    else { st = s; q += (s & 0xE0) == 0xC0 ? 1 : 2; }
                    if(q > end || q < from) error("$ is damaged", in);
                    if(pass) e[n] = (Ev){t, from, q - from, s};
                    n++;
                }
            }
            at = end;
        }
    }
    {                                           /* in the order of their time, those of one time in the tracks' order */
        Ev *a = e, *c = GetTempMemory((n + 1) * sizeof(Ev)), *x;
        for(uint32_t w = 1; w < n; w *= 2) {
            for(uint32_t i = 0; i < n; i += 2 * w) {
                uint32_t l = i, r = i + w, le = r < n ? r : n, re = i + 2 * w < n ? i + 2 * w : n;
                for(k = i; k < re; k++) c[k] = l < le && (r >= re || a[l].t <= a[r].t) ? a[l++] : a[r++];
            }
            x = a; a = c; c = x;
        }
        e = a;
    }
    for(size = 0, k = 0; k < n; k++) size += e[k].n + 6;
    o0 = o = GetTempMemory(size + 40);
    memcpy(o, b, 14); BE32(o); o[4] = o[5] = o[6] = 0; o[7] = 6; o[9] = 0; o[10] = 0; o[11] = 1; memcpy(o + 14, "MTrk", 4); o += 22;
    uint32_t t = 0; uint8_t st = 0;
    for(k = 0; k < n; k++) {
        PutVar(&o, e[k].t - t); t = e[k].t;
        if(e[k].status != st || e[k].status >= 0xF0) *o++ = e[k].status;
        st = e[k].status >= 0xF0 ? 0 : e[k].status;
        memcpy(o, b + e[k].at, e[k].n); o += e[k].n;
    }
    memcpy(o, "\0\xFF\x2F\0", 4); o += 4;
    size = o - o0 - 22; o0[18] = size >> 24; o0[19] = size >> 16; o0[20] = size >> 8; o0[21] = size;
    if(f_open(f, outf, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) error("Cannot write $", outf);
    f_write(f, o0, o - o0, &got); f_close(f);
    if(got != (UINT)(o - o0)) error("Cannot write $", outf);
}
int WinPlayCmd(char *p) { char *tp = checkstring(p, "CONVERT"); if(!tp) return 0; Convert(tp); return 1; }

/* ---- the folder at the start, OPTION DEFAULT PATH: CHDIR DEFAULT, and CHDIR SEARCH to OPTION SEARCH PATH's ---- */
char *WinChdir(char *p) {
    char *tp, *t = GetTempStrMemory();
    if((tp = checkstring(p, "DEFAULT")) && (!*tp || *tp == '\'')) strcpy(t, DefaultPath());
    else if((tp = checkstring(p, "SEARCH")) && (!*tp || *tp == '\'')) { if(!Option.path[0]) error("No search path is set"); strcpy(t, (char *)Option.path); }
    else return NULL;
    return t;
}
static void Chdir(const char *d) { char t[STRINGSIZE + 8]; snprintf(t, sizeof(t) - 1, "\"%s\"", d); t[strlen(t) + 1] = 0; cmdline = t; cmd_chdir(); }
int WinPathOption(char *p) {
    char *tp, d[STRINGSIZE], was[STRINGSIZE];
    if((tp = checkstring(p, "DEFAULT PATH"))) {
        strcpy(d, getCstring(tp)); strcpy(was, filepath);
        if(*d) Chdir(d); else Chdir("A:/");     /* (an error if it is not there) */
        if(!*d || f_getcwd(d, sizeof(d)) != FR_OK || !strcmp(d, "A:/")) *d = 0;     /* (its name as Windows has it) */
        WinSettingTextPut("path", d);
        if(CurrentLinePtr) Chdir(was);          /* (in a program the folder stays) */
        return 1;
    }
    if((tp = checkstring(p, "DEFAULT FONT"))) {
        getargs(&tp, 3, ",");
        if(argc != 1 && argc != 3) error("Syntax");
        if(*argv[0] == '#') argv[0]++;
        int f = getint(argv[0], 1, FONT_BUILTIN_NBR);
        if(argc == 3) getint(argv[2], 1, 1);
        Option.ModeFont = f;
        SaveOptions(1);
        DefaultModeSet(0, 1);
        return 1;
    }
    return 0;
}

/* ---- the prompt: a program named when MMBasic was started is run, once, from its own folder ---- */
void WinAtPrompt(void) {
    static int __attribute__((section(".data"))) done = 0; const char *a, *w; char f[STRINGSIZE], d[STRINGSIZE + 8], *p;
    extern int TextChanged;
    Tidy(); TcpShut(); TextChanged = 0; WinPasteEnd();
    if(done || *EndLine) return;
    done = 1;
    if((w = OsStartFile(&a)) == NULL) {
        if(strcmp(DefaultPath(), "A:/") && FatFolder(DefaultPath())) Chdir(DefaultPath());
        return;
    }
    if(FatFromWindows(w, f, sizeof(f))) { MMPrintString("The file's name has letters that MMBasic does not have\r\n"); return; }
    if((p = strrchr(f, '/')) != NULL) { snprintf(d, sizeof(d), "%.*s", p == f + 2 ? 3 : (int)(p - f), f); Chdir(d); }
    if(strlen(f) + strlen(a) < STRINGSIZE - 10) sprintf(EndLine, "RUN \"%s\"%s%s", f, *a ? "," : "", a);
}
void WinCmdReset(void) { Tidy(); TcpShut(); }
