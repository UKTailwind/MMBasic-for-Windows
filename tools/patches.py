"""What tools/import.py copies from the CMM2, and the changes made on the way. Each change must fit exactly, so a change of
the CMM2's that it no longer fits is seen at once. Keep them few: what can be done in win/ is done there."""
import re

TREES = [("Src", ""), ("Inc", ""), ("FATFS", ""), ("Drivers", ""), ("Middlewares/Third_Party", "")]

# Not wanted: the start-up code, ST's own set-up, the card's and the FAT file system's drivers (win/fat.c), the parts that
# drive a radio, and tools for the board itself
NOT_SRC = """ff.c ffsystem.c syscalls.c system_stm32h7xx.c stm32h7xx_hal_msp.c mmc_stm32.c sdio_stm32.c PcSampler.c
MmbrunImage.c aeabi_fast.c assember.S MS7210.c""".split()
NET_OUT = re.compile(r"^Src/net/(bt/|cyw43|USBWiFi|uw_dispatch|unlzma)|^Inc/net/(cyw43_fw)")
THIRD = re.compile(r"^Middlewares/Third_Party/(libnsgif/|tinyusb/src/|lwip/src/|mbedtls/)")

THIRD_TOP = ("libnsgif", "tinyusb", "lwip", "mbedtls")

def skip_dir(rel):
    return rel.endswith(("/tests", "/test", "/programs", "/docs", "/doc", "/portable")) or \
        (rel.startswith("Middlewares/Third_Party/") and rel.count("/") == 2 and rel.rsplit("/", 1)[1] not in THIRD_TOP) or \
        (rel.startswith("Drivers/") and rel.endswith(("/Src", "/Source", "/DSP", "/Lib", "/NN", "/RTOS", "/RTOS2")))

def wanted(rel):
    f = rel.rsplit("/", 1)[-1]
    if rel.startswith("Src/") and (f in NOT_SRC or NET_OUT.match(rel)): return False
    if rel.startswith("Inc/") and NET_OUT.match(rel): return False
    if rel.startswith("Drivers/"):
        return f.endswith(".h") and ("/Include/" in rel or "HAL_Driver/Inc" in rel) and \
            (not f.startswith("stm32h7") or "HAL_Driver" in rel or f in ("stm32h7xx.h", "stm32h743xx.h", "system_stm32h7xx.h"))
    if rel.startswith("Middlewares/"): return bool(THIRD.match(rel)) and f.endswith((".c", ".h", ".inc"))
    return f.endswith((".c", ".h", ".cpp", ".ipp"))

USED = set()
# the tables whose size is a limit are as large as it can be (win/winlim.h); the limit itself is read
LIMITS = "MAXLOCALVARS MAXGLOBALVARS MAXSUBFUN MAXGOSUB MAXFORLOOPS MAXDOLOOPS MAXTEMPSTRINGS MAXOPENFILES MAX_STRUCT_TYPES MAX_STRUCT_MEMBERS".split()
WINLIM = dict(zip(LIMITS, "locals globals subs gosubs loops loops temps files types members".split()))
TABLE = re.compile(r"\[(%s)\b" % "|".join(LIMITS))
YEAR = "2027"                                                       # the last year of our own copyrights, never of other people's; also in LICENSE and tools/make_programs_zip.py
OURS = re.compile(r"^.*(?i:copyright)(?=.*(?:Geoff Graham|Peter Mather|Gerry Allardice|<COPYRIGHT HOLDERS>)).*$|^#define YEAR[123]\b.*$", re.M)
def years(s): return OURS.sub(lambda m: re.sub(r"\b((?:19|20)\d\d)(?:-20\d\d)?\b", lambda y: y[1] + "-" + YEAR, m[0]), s)
def tree(rel, s):
    if not rel.startswith(("Src/", "Inc/")) or not rel.endswith((".c", ".h", ".cpp")): return s
    return TABLE.sub(r"[TOP_\1", years(s))
def limit(name): return ("re", r"^(\s*#define\s+%s\s+)\d+\b" % name, r"\g<1>(WinLim.%s)" % WINLIM[name])
MSP = '__asm volatile("MRS %0, msp" : "=r"('                       # the stack pointer read: win/cpu.h's WinSP()

NO_PINS = "cmd_(?:i2c_3|DAC|ADC|can|slew|stepper|TMC22xx|JumpToBootloader)"
PI_PINS = "cmd_pin|fun_pin|cmd_setpin|cmd_pulse|cmd_port|fun_port|cmd_ir|cmd_bitbang|cmd_humid|cmd_ws2812|cmd_bitstream|cmd_i2c|cmd_i2c_2|cmd_onewire|cmd_pwm|cmd_spi|fun_spi|cmd_spi_2|fun_spi2|fun_distance|fun_pulsin|fun_nunchuck|fun_classic|fun_ds18b20|cmd_ds18b20"         # (these work where there is a Raspberry Pi's connector: win/pins.c)

PATCHES = {
    "Drivers/CMSIS/Include/core_cm7.h": [("re", r"^(__NO_RETURN __STATIC_INLINE void __NVIC_SystemReset\(void\)\n\{)", r"extern void OsReset(void);\n\1 OsReset();")],
    "Drivers/CMSIS/Device/ST/STM32H7xx/Include/stm32h743xx.h": [("re", r"^#define __(I|D)CACHE_PRESENT .*$", r"#define __\1CACHE_PRESENT 0U", 2)],
    "Src/ltdc.c": [("sub", "\tint reqfont = ModeReqFont; ", "\tint own = WinModeSize(&mode, &ModeReqW, &ModeReqH, &ModeReqFont);      // MODE 21 and 22: win/wincmd.c\n\tint reqfont = ModeReqFont; "),
        ("sub", "PicoActive = (w != 0);", "PicoActive = (w != 0) && !own;"), ("sub", "void __attribute__((section(\".bank2\"), noinline)) DefaultModeSet(int first, int force) {\n", "void __attribute__((section(\".bank2\"), noinline)) DefaultModeSet(int first, int force) {\n\tWinModeDefault();\n"),
        ("cut", "PLL3_Config"), ("sub", "/* PLL3_Config: the Windows layer's */", "HAL_StatusTypeDef PLL3_Config(RCC_PLL3InitTypeDef *pll3, uint32_t Divider);")],
    # this version has a number of its own (Peter, 30 Dec 2026): changed here only, and the exe's properties follow (win/mmbasic.rc)
    "Inc/Version.h": [("re", r'^#define VERSION\s+"[^"]*"', '#define VERSION         "8.00.00RC3"')],
    "Inc/Configuration.h": [limit(n) for n in LIMITS if n != "MAXOPENFILES"],
    "Inc/Hardware_Includes.h": [("re", r"^(\s*#define PROG_FLASH_SIZE) 0x80000", r"\1 (WinLim.progsize)")],
    # a level of calls in 16 bits, not 8: OPTION MEMORY LARGE lets them nest 1000 deep
    "Inc/MMBasic.h": [("sub", MSP + "stack));", "stack = WinSP();"),
        ("re", r"(    char type;[^\n]*\n)    char level;([^\n]*\n)(    unsigned char size;[^\n]*\n)    char dummy;\n", r"\1\3    unsigned short level;\2"),
        ("sub", "#define SLOTRECBASE (SRAMBASE + MAXLOCALVARS *", "#define SLOTRECBASE (SRAMBASE + TOP_MAXLOCALVARS *")],
    # what needs a board's pins: the words stay, and say so when they are run (win/wincmd.c)
    "Inc/allcommands.h": [("re", r"^(\s*\{\s*\"[^\"]+\",.*[\s,])(?:%s)(\s*,?\s*\})" % NO_PINS, r"\1WinNoHardware\2", 8),
        ("re", r"^(\s*\{\s*\"[^\"]+\",.*[\s,])(%s)(\s*,?\s*\})" % PI_PINS, r"\1Pin_\2\3", 27)],
    "Inc/Commands.h": [("re", r"^    char level;", "    unsigned short level;", 2)],
    "Inc/IOPorts.h": [("sub", "#define RAM(a)  (", "#define RAM(a)  (WinHeapHas(a) || ")],
    "Inc/Symbols.h": [("sub", "#define SYM_LEVELS 112 ", "#define SYM_LEVELS (TOP_MAXGOSUB + 16) ")],
    "Src/Symbols.c": [("sub", "_Static_assert(SYM_LEVELS > MAXGOSUB + 8", "_Static_assert(SYM_LEVELS > TOP_MAXGOSUB + 8")],
    "Src/MMBasic.c": [("sub", "    CFunctionFlash = CFunctionLibrary = NULL;\n", "    CFunctionFlash = CFunctionLibrary = NULL;\n    WinCSubNew();\n"),
        ("sub", "    CFuncInt1 = CFuncInt2 = CFuncInt3 = CFuncInt4 = CFuncmSec = 0;  // the program", "    WinCSubNew();\n    CFuncInt1 = CFuncInt2 = CFuncInt3 = CFuncInt4 = CFuncmSec = 0;  // the program"),
        ("sub", "void error(char *msg, ...) {\n    va_list ap;\n", "void error(char *msg, ...) {\n    va_list ap;\n    WinErrorFirst(msg);\n"),
        ("sub", "\t\t\t\t\telse\n\t\t\t\t\t\terror(\"Unknown command\");", "\t\t\t\t\telse if(!WinCommand(p))\n\t\t\t\t\t\terror(\"Unknown command\");"),   # win/wincmd.c
        ("sub", "\t\t\tif(i >= 0) {                                                // >= 0 means it is a user defined function\n",
            "\t\t\tint own = i < 0 && *tp == '(' ? WinNameIs(p, tp) : 0;\n\t\t\tif(own && WinFunction(own, tp, &f, &i64, &s, &t)) {\n\t\t\t} else if(i >= 0) {                                         // >= 0 means it is a user defined function\n", 2),
        ("sub", "int LocalLimit = MAXLOCALVARS;", "int LocalLimit;"), ("sub", MSP + "sp));", "sp = WinSP();")],
    "Src/Memory.c": [
        ("cut", "copy_ldm8", "memcpy", "memset", "memmove"),        # (the C library's own)
        ("sub", "/* copy_ldm8: the Windows layer's */", "#define copy_ldm8(d, s, k) memcpy(d, s, (size_t)(k) * 4)"),
        ("re", r"^volatile char StrTmpLocalIndex_main", "volatile unsigned short StrTmpLocalIndex_main"), ("sub", "volatile char *StrTmpLocalIndex =", "volatile unsigned short *StrTmpLocalIndex ="),
        ("sub", "int TempLimit = MAXTEMPSTRINGS;", "int TempLimit;"), ("sub", "unsigned int *SDmap=(unsigned int *)0x30000000;", "unsigned int *SDmap;"),       # (win/winlim.c)
        ("re", r"_Static_assert\(\(0xD1780000[^;]*;", ""), ("re", r"\((\w+Size|p - ProgMemory|\(p - ProgMemory\)) \* 100\)", r"((long long)\1 * 100)", 0),
    ],
    "Src/USBGamepad.c": [("sub", "void cmd_gamepad(void) {\n    char *tp;\n    int n;\n", "void cmd_gamepad(void) {\n    char *tp;\n    int n;\n    if(WinGamepadCmd(cmdline)) return;\n"),
        ("sub", "char *GamepadInterrupt(void) {", "int USBGamepadKind(int n) { return Pad[n].type; }\nchar *GamepadInterrupt(void) {")],
    "Src/turtle.c": [("sub", "    char *tp;\n    if ((tp = checkstring(cmdline, \"FORWARD\"))", "    char *tp;\n    if (WinTurtleCmd(cmdline, &turtle)) return;\n    if ((tp = checkstring(cmdline, \"FORWARD\"))")],
    "Src/Audio.c": [("sub", "        SoundPlay = PlayDuration;\n", "        extern volatile int ToneFade; ToneFade = PlayDuration / 4 < PWM_FREQ / 200 ? (int)(PlayDuration / 4) : (int)(PWM_FREQ / 200);\n        SoundPlay = PlayDuration;\n"), ("sub", "    if(audiofinished) audio_checks();                               // a TONE or TTS that ended since the last check\n    if(checkstring(cmdline, \"STOP\")) {",
        "    if(audiofinished) audio_checks();                               // a TONE or TTS that ended since the last check\n    if(WinPlayCmd(cmdline)) return;\n    if(checkstring(cmdline, \"STOP\")) {")],
    # a CSUB's code is run by win/arm.c, which win/csub.c calls; CallTable's length must be what that file has signatures for
    "Src/CFunctions.c": [
        ("sub", "    if((uint32_t)p > 0x10000000)error(\"Internal error\");", ""), ("sub", "    p = (unsigned int *)((unsigned int) p | 0x1);\n", ""),
        ("re", r"    ret = \(\(long long int \(\*\)\((?:void \*, ){15}void \*\)\) \(p \+ ii\)\)\s*\((?:arg\[\d+\], ){15}arg\[15\]\);", "    ret = WinCSub(CmdPtr, p, ii, arg);", 1),
        ("re", r"    typedef void func\(void\);\n    func\* f=\(func\*\)\(void \*\)(CFunc\w+);\n    f\(\);", r"    WinCSubInt(\1);", 5),
        ("sub", "// used by CallCFunction() below", "_Static_assert(sizeof(CallTable) / sizeof(CallTable[0]) == CSUB_OLD_SLOTS, \"win/csub.c needs the new entries' signatures\");\n\n// used by CallCFunction() below")],
    "Src/MATHS.c": [("sub", "\tint dims[MAXDIM] = {0};\n\tskipspace(ep);\n\tif (mytoupper(*ep) == 'P')", "\tint dims[MAXDIM] = {0};\n\tskipspace(ep);\n\tif (WinMath(ep)) return;\n\tif (mytoupper(*ep) == 'P')")],
    "Src/Thread.c": [
        ("sub", "    volatile char *tmplevel;", "    volatile unsigned short *tmplevel;"), ("sub", "sizeof(struct s_hash) + bindings + ntemp + calllen", "sizeof(struct s_hash) + bindings + 2 * ntemp + calllen"),
        ("sub", "t->tmplevel = (volatile char *)(q + bindings);", "t->tmplevel = (volatile unsigned short *)(q + bindings);"), ("sub", "t->call = (char *)t->tmplevel + ntemp;", "t->call = (char *)(t->tmplevel + ntemp);"),
        ("cut", "ThreadSwap"),                                      # win/cpu.S
        ("sub", "/* ThreadSwap: the Windows layer's */", "extern void ThreadSwap(uint32_t **from, uint32_t *to);"),
        ("sub", MSP + "sp));\n    return (sp >> 17) == (0x20000000 >> 17);", "sp = WinSP();\n    return WinOnMainStack(sp);"),
        # a thread's stack is Windows' own memory, larger than asked: 64-bit frames are, and Windows' calls run on it
        ("sub", "stack = (OnChipFree() >= StackSize + 96 * 1024) ? GetInternalMemoryNull(StackSize) : NULL;\n"
                "    if(stack == NULL) stack = GetMemoryNull(StackSize);",
                "StackSize = WinStackSize(StackSize);\n    stack = WinStackAlloc(StackSize);"),
        ("sub", "if(stack != NULL) FreeMemory(stack);", "if(stack != NULL) WinStackFree(stack);"),
        ("sub", "FreeMemory(Thr[i]->stack);", "WinStackFree(Thr[i]->stack);", 2),
        ("sub", "sp = (uint32_t *)(((uint32_t)stack + StackSize) & ~7u) - 25;\n    memset(sp, 0, 24 * sizeof(uint32_t));\n"
                "    sp[24] = (uint32_t)ThreadMain;", "sp = WinStackMake(stack, StackSize, ThreadMain);"),
    ],
    # programs and modules are 64-bit images (sdk/, win/app.c), their code out of the area, as the CMM2's in-place runtime's is: xip's way
    "Src/Loader.c": [
        ("re", r"_Static_assert\(CMM2XIP_RAM == [^;]*;", ""),
        ("re", r"([\w\]\[\.]+(?:->sfr)?)->BSRR = ([^;]+);", r"WinPins(\1, \2);", 0),
        ("cut", "LoaderCall", "ld_leave", "LoaderModCall"),
        ("sub", "/* LoaderCall: the Windows layer's */", "extern int LoaderCall(void *entry, cmm2img_start *start, uint32_t psp);"),
        ("sub", "/* ld_leave: the Windows layer's */", "extern void ld_leave(int code);"),
        ("sub", "/* LoaderModCall: the Windows layer's */", "extern void LoaderModCall(void);"),
        ("sub", '#include "LoaderNet.h"', '#include "LoaderNet.h"\n#include "app.h"'),
        ("sub", "!(__get_CONTROL() & CONTROL_SPSEL_Msk)", "!WinInApp()"),
        ("sub", "sp >= __get_PSP()", "sp >= WinSP()"),
        ("sub", "static void *ldmodfn __attribute__((used));", "void *ldmodfn __attribute__((used));"),
        ("sub", "static uint32_t ldmodsp __attribute__((used));", "uint32_t ldmodsp __attribute__((used));"),
        ("re", r"(?s)    \} else \{\n        n = FindFreeFileNbr\(\);\n        if\(!BasicFileOpen\(fname, n, FA_READ\)\) return 1;.*?The program file is damaged\"\); \}\n    \}",
               "    } else {\n        memset(&h, 0, sizeof(h));\n        fname = WinAppName(fname);\n        xip = WinAppLoad(fname, &h);\n    }", 1),
        ("sub", "h.stack_size = xip->stack_size;", "h.stack_size = WinAppStack(xip->stack_size);"),
        ("re", r"\(uint32_t\)xip\b(?!-)", "xip->data_start", 3),
        ("sub", "xip ? CMM2XIP_FLASH_SIZE : h.image_size", "xip->data_load - xip->data_start"),
        ("sub", "    ld_giveback(oldmin);\n    ConsoleRxBufTail = ConsoleRxBufHead;", "    ld_giveback(oldmin);\n    WinAppDone();\n    ConsoleRxBufTail = ConsoleRxBufHead;"),
        # a program puts the mouse somewhere: Windows' pointer too (win/input.c)
        ("sub", "    mousestruct[c].ax = x < 0 ? 0 : x >= HRes ? HRes - 1 : x;\n    mousestruct[c].ay = y < 0 ? 0 : y >= VRes ? VRes - 1 : y;\n", "    WinMouseTo(c, x < 0 ? 0 : x >= HRes ? HRes - 1 : x, y < 0 ? 0 : y >= VRes ? VRes - 1 : y);\n"),
        ("sub", "    m[0] = mousestruct[c].ax;\n", "    WinAppMouse = 1;\n    m[0] = mousestruct[c].ax;\n"),
        # a program that only waits gives the PC its time back (win/app_wait.h)
        ("sub", 'static const struct cmm2_services ldsvc = {', '#include "app_wait.h"\nstatic const struct cmm2_services ldsvc = {'),
        ("sub", '    while(MicrosNow() < end) {}\n}\n// the date and time as DATE$', '    while(MicrosNow() < end) if(MicrosNow() + 1500 < end) WinRelax();\n}\n// the date and time as DATE$'),
        ("sub", '    while(!pagesetdone && MicrosNow() < end) {}', '    while(!pagesetdone && MicrosNow() < end) WinRelax();'),
        *[("sub", a, b) for a, b in (
            ('con_putc = ld_putc', 'con_putc = w_putc'), ('con_puts = ld_puts', 'con_puts = w_puts'), ('con_getc = ld_getc', 'con_getc = w_getc'),
            ('.micros = MicrosNow', '.micros = w_micros'), ('.delay_us = ld_delay', '.delay_us = w_delay'), ('.file_read = ld_read', '.file_read = w_read'), ('.file_write = ld_write', '.file_write = w_write'),
            ('.file_seek = ld_seek', '.file_seek = w_seek'), ('.poll = ld_poll', '.poll = w_poll'), ('.opl_write = ld_oplwrite', '.opl_write = w_oplwrite'),
            ('.keys_held = ld_keys', '.keys_held = w_keys'), ('.music_playing = OPLStreamPlaying', '.music_playing = w_musicplaying'), ('.mouse = ld_mouse', '.mouse = w_mouse'),
            ('.break_take = ld_breaktake', '.break_take = w_breaktake'), ('.pin_write = ld_pinwrite', '.pin_write = w_pinwrite'), ('.com_write = ld_comwrite', '.com_write = w_comwrite'),
            ('.com_read = ld_comread', '.com_read = w_comread'), ('.com_avail = ld_comavail', '.com_avail = w_comavail'), ('.keys_raw = ld_keysraw', '.keys_raw = w_keysraw'),
            ('.gfx_pixel = ld_gpixel', '.gfx_pixel = w_gpixel'), ('.sound_state = ld_soundstate', '.sound_state = w_soundstate'), ('.basic_exec = ld_exec', '.basic_exec = w_exec'),
            ('.gamepad = USBGamepadState', '.gamepad = w_gamepad'), ('.com_connected = ld_comconnected', '.com_connected = w_comconnected'), ('.gamepad_axes = USBGamepadAxes', '.gamepad_axes = w_gamepadaxes'),
            ('.net_poll = LoaderNetPoll', '.net_poll = w_netpoll'), ('.sock_send = LoaderSockSend', '.sock_send = w_socksend'), ('.sock_recv = LoaderSockRecv', '.sock_recv = w_sockrecv'),
            ('.sock_state = LoaderSockState', '.sock_state = w_sockstate'), ('.touch = ld_touch', '.touch = w_touch'), ('.clock_utc = ld_clockutc', '.clock_utc = w_clockutc'),
        )],
        # the DMA2D's copies: made at once, a row at a time
        ("sub", "    a = s & ~31u;     ", "    for(a = 0; a < h; a++) memmove((char *)dst + a * dp, (const char *)src + a * sp, w);\n    return 0;\n    a = s & ~31u;     "),
        ("cut", "LoaderModuleLoad"),
        ("sub", "/* LoaderModuleLoad: the Windows layer's */", '#include "app_mod.h"'),
        ("sub", "if(m->heap) FreeMemory(m->heap);\n    if(m->block) FreeMemory(m->block);", "WinModFree(slot);"),
        # the C programs' runtime: a program of its own beside the compiler (it is GPL 3), not a part of the exe
        ("sub", 'ld_app("mmbrun", (const cmm2xip_header *)MmbrunImage, args, bc);', 'ld_need(LD_CC_DIR "mmbrun.app");\n    ld_app(LD_CC_DIR "mmbrun.app", NULL, args, bc);'),
        # which file is missing: "Could not find the file" would be taken for the C program's
        ("sub", "static void ld_compile(char *src, char *bc, char *options) {\n    char args[STRINGSIZE * 3];\n",
                "static int64_t ld_ftime(char *name);\nstatic void ld_need(char *f) { if(ld_ftime(f) < 0) error(\"C programs need $\", f); }\n"
                "static void ld_compile(char *src, char *bc, char *options) {\n    char args[STRINGSIZE * 3];\n    ld_need(LD_CC_DIR \"cc.app\");\n"),
    ],
    "Src/Draw.c": [
        ("sub", "static int cursorhidden = 0;", "int cursorhidden = 0;"),       # (asked by win/input.c)
        ("sub", "hltdc.Instance->CPSR & 0xFFFF", "WinScanline()"),
        # PIXEL FILL's recursion, on a stack of its own
        ("cut", "FloodFillHeapStack"),
        ("sub", "/* FloodFillHeapStack: the Windows layer's */", "static void __attribute__((noinline)) FloodFillHeapStack(int x, int y) {"
                " uint32_t w = stackwarn; stackwarn = 0; WinCall2On(floodFillScanline, x, y, WinFloodStack()); stackwarn = w; }"),
    ],
    "Src/Commands.c": [("sub", "    if((p = checkstring(cmdline, \"ALL\"))) {\n", "    if(WinListCmd(cmdline)) return;\n    if((p = checkstring(cmdline, \"ALL\"))) {\n"), ("re", r"^int (ForLimit|DoLimit|GosubLimit) = MAX\w+;", r"int \1;", 3), ("sub", "if((uint32_t)MMErrMsg - 0x08000000u < 0x00200000u)", "if(WinIsConst(MMErrMsg))"),
                       ("sub", "(char *)((int)c + ", "(char *)((uint32_t)c + ", 2)],     # (an int's sign would go into the top half)
    # the serial ports: COMn is the PC's COMn, all by the way of the USB serial devices (win/com.c)
    "Inc/Serial.h": [("sub", "#define CDC_FIRST_COM 4", "#define CDC_FIRST_COM 1"), ("sub", "#define CDC_PORTS     4", "#define CDC_PORTS     255\n\textern int ComNumber(const char *s);\n\textern const char *WinComSetup(int idx);\n\textern void WinComClose(int idx);"),
                     ("sub", "#define BT_COM 8", "#define BT_COM 1000")],      # (a Bluetooth serial device has a COM port of Windows' own)
    "Inc/SerialFileIO.h": [limit("MAXOPENFILES"), ("sub", "#define MAXCOMPORTS 8 ", "#define MAXCOMPORTS 255 ")],
    "Src/Serial.c": [
        ("re", r"if\(comnbr == ([123])\)", r"if(comnbr == -\1)", 15),
        ("re", r"spec\[3\] == '([123])'", r"spec[3] == -\1", 3),
        ("sub", "spec[3] >= '0' + CDC_FIRST_COM && spec[3] < '0' + CDC_FIRST_COM + CDC_PORTS", "ComNumber(spec)"),
        ("sub", "int comnbr = spec[3] - '0', idx", "int comnbr = ComNumber(spec), idx"),
        ("sub", "spec[3] == '0' + BT_COM", "spec[3] == 1"),
        ("sub", "error(\"No USB serial device for COM%\", ComShown(comnbr));", "error(\"COM% $\", comnbr, WinComNone(comnbr));"),
        ("sub", "static const char *CdcLineSetup(int idx, xfer_result_t *res) {\n", "static const char *CdcLineSetup(int idx, xfer_result_t *res) {\n\tconst char *why = WinComSetup(idx);\n\t*res = XFER_RESULT_SUCCESS;\n\tif(1) return why;\n"),
        ("re", r"strcpy\(m, \"COM\"\);\n\s*IntToStr\(m \+ strlen\(m\), ComShown\(comnbr\), 10\);\n\s*strcat\(m, \": the USB device did not accept \"\);\n[^\n]*\n[^\n]*\n", "strcpy(m, refused);\n"),
        ("re", r"if\(tuh_cdc_mounted\(idx\)\) \{\n\s*tuh_cdc_rx_enable\(idx, false\);[^}]*\}", "WinComClose(idx);"),
    ],
    "Src/XModem.c": [("sub", "getint(argv[2],1,3)", "getint(argv[2],1,MAXCOMPORTS)"), ("sub", "if(commport==1 && com1 !=true)error(\"COM1 not open\");", "if(!CdcCom[commport - 1].open) error(\"COM% not open\", commport);"),
                     ("sub", "if(commport==2 && com2 !=true)error(\"COM2 not open\");", ""), ("sub", "if(commport==3 && com3 !=true)error(\"COM3 not open\");", "")],
    # Windows' pointer is the mouse (win/input.c)
    "Src/USBMouse.c": [
        ("sub", "// a report from the mouse in HID slot 'slot'", "void WinMouseAt(int x, int y, int wheel, int buttons) {\n    volatile struct s_nunstruct *m = &mousestruct[USBMOUSE_CHANNEL];\n    RemX = RemY = 0.0f;\n    MouseInput(x - m->ax, y - m->ay, wheel, buttons, 1.0f);\n}\n\n// a report from the mouse in HID slot 'slot'"),
        ("sub", "        mousestruct[c].ax = getint(argv[2], 0, HRes - 1);\n        mousestruct[c].ay = getint(argv[4], 0, VRes - 1);\n", "        int sx = getint(argv[2], 0, HRes - 1), sy = getint(argv[4], 0, VRes - 1);\n        WinMouseTo(c, sx, sy);\n"),
    ],
    "Src/GUI.c": [("sub", "void cmd_gui(void) {\n    int r;\n    char *p;\n", "void cmd_gui(void) {\n    int r;\n    char *p;\n    if(WinGuiCmd(cmdline)) return;\n"), ("sub", "mousestruct[m].ax = xcursor + xoffcursor; mousestruct[m].ay = ycursor + yoffcursor;", "WinMouseTo(m, xcursor + xoffcursor, ycursor + yoffcursor);")],
    "Src/USBXInput.c": [("sub", "void XInputRumble(int slot, uint8_t left, uint8_t right) {\n", "void XInputRumble(int slot, uint8_t left, uint8_t right) {\n    if(1) { WinPadRumble(HID[slot].Device_address, left, right); return; }\n")],
    # one byte is read into it: the other three were whatever the stack held (FAULTS.md, 1)
    "Src/TileMap.c": [("sub", "extern volatile char **StrTmp, *StrTmpLocalIndex;", "extern volatile char **StrTmp; extern volatile unsigned short *StrTmpLocalIndex;")],                              # (wider here: Memory.c)
    "Src/SerialFileIO.c": [
        ("sub", "fname[3] >= '1' && fname[3] <= '0' + MAXCOMPORTS && fname[4] == ':'", "ComNumber(fname)"), ("sub", "FileTable[fnbr].com = fname[3] - '0';", "FileTable[fnbr].com = ComNumber(fname);", 2),
        ("sub", "GPSchannel=fname[3] - '0';", "GPSchannel=ComNumber(fname);")],
    # the loops that wait let the processor go
    "Src/MM_Misc.c": [("sub", "\t\textern const void * const CallTableP[], * const CallTablePS[];   // OPTION PICOMITE", "\t\t                                                                // OPTION PICOMITE"),
        ("sub", "(int64_t)(uint32_t)(PicoFlavour() != PICO_NONE ? CallTablePS : CallTableP);", "WinCallTable(PicoFlavour() != PICO_NONE);"), ("sub", "strcpy(sret, \"CMM2\"); ", "strcpy(sret, \"MMBasic for Windows\"); "),
        ("sub", "PicoActive ? PicoModeNow : VideoMode", "PicoActive ? PicoModeNow : WinModeNow()", 2), ("sub", "\t\tfret = VideoMode+(VideoColour==1?", "\t\tfret = WinModeNow()+(VideoColour==1?"),
        ("sub", "\tif(WebInfo(ep)) return; ", "\tif(WinInfo(ep)) return;\n\tif(WebInfo(ep)) return; "), ("sub", "\tif(WebOption(cmdline)) return; ", "\tif(WinOption(cmdline)) return;\n\tif(WebOption(cmdline)) return; "),
        ("sub", "\ttp=checkstring(ep, \"OPTION\");\n\tif(tp){\n\t\tif(", "\ttp=checkstring(ep, \"OPTION\");\n\tif(tp){\n\t\tif(WinOptionInfo(tp, sret)) {\n\t\t} else if("),
        ("sub", "if(drv == 'C' && !usb_msc_is_mounted())", "if(!WinDriveThere(drv))"), ("sub", "f_getfree(filepath[0] == 'C' ? \"C:\" : \"A:\", ", "f_getfree(filepath, ", 2), ("sub", "*(char *)((hi << 16) + lo)", "*(char *)(uint32_t)((hi << 16) + lo)", 2), 
        ("sub", "        while(GetuSec() < PauseUntil) {\n            CheckAbort();\n", "        while(GetuSec() < PauseUntil) {\n            CheckAbort();\n            if(!ThreadCount && GetuSec() + 1500 < PauseUntil) WinRelax();\n"),
        # AUTOSAVE: text pasted goes in as from a terminal (WinPasteTo, win/input.c); it waited in a busy loop
        ("sub", "        while((c = MMInkey()) != 0x1a && c != F1 && c!=F2 && c!=F6 ){", "        while((WinPasteTo = 2, c = MMInkey()) != 0x1a && c != F1 && c!=F2 && c!=F6 ){"),
        ("sub", "        \tif (c == -1)\n        \t{\n", "        \tif (c == -1)\n        \t{\n        \t  WinRelax();\n"),
        ("sub", "        if(VideoMode!=changemode)setmode(changemode,DEFCOLOUR,0,0);\n        if(gui_font!=changefont)SetFont(changefont);\n        ShowCursor(false);\n        if(prevc", "        WinPasteTo = 0;\n        if(VideoMode!=changemode)setmode(changemode,DEFCOLOUR,0,0);\n        if(gui_font!=changefont)SetFont(changefont);\n        ShowCursor(false);\n        if(prevc"),
        ("sub", "while(GetuSec() < t) CheckAbort();", "while(GetuSec() < t) { CheckAbort(); if(GetuSec() + 1500 < t) WinRelax(); }"),
    ],
    # OPTION COMPILE is taken and ignored (Peter, 1 January 2027): the compiler's stream holds 32-bit addresses. One saved as on, by RC1 or RC2, is off too
    "Src/MiscSTM32.c": [("sub", "    if(Option.Compile == RB_ON || Option.Compile == RB_SHADOW) PO2Str(\"COMPILE\"", "    if(0) PO2Str(\"COMPILE\""),
        ("sub", "        if(G1Hardware && m != RB_OFF && RBStreamSize == 0) {", "        return;                                                     // (ignored: there is no compiler here)\n        if(G1Hardware && m != RB_OFF && RBStreamSize == 0) {"),
        ("sub", "void cmd_device(void){\n\tchar *tp;\n", "void cmd_device(void){\n\tchar *tp;\n\tif(!checkstring(cmdline, \"MOUSE\") && !checkstring(cmdline, \"GAMEPAD\") && !WinPinsThere()) WinNoHardware();\n"),
        ("sub", "void cmd_Controller(void){\n\tchar *tp;\n", "void cmd_Controller(void){\n\tchar *tp;\n\tif(!checkstring(cmdline, \"MOUSE\") && !WinPinsThere()) WinNoHardware();\n"),
        ("sub", "    mode = getint(argv[0], 1, MAX_MODES);\n", "    mode = WinModeAsked(argv[0], argc > 1 && *argv[2] ? argv[2] : NULL, MAX_MODES);\n"),
        ("sub", "            Option.mode=19;\n            Option.editfont=1;\n        } else error(\"Invalid mode\");", "            Option.mode=19;\n            Option.editfont=1;\n        } else if(checkstring(tp, \"21\")) {\n            Option.mode=21;\n            Option.editfont=3;\n        } else if(checkstring(tp, \"22\")) {\n            Option.mode=22;\n            Option.editfont=7;\n        } else error(\"Invalid mode\");"),
        ("sub", "{18, \"1024x600\"}, {19, \"720x400\"}};", "{18, \"1024x600\"}, {19, \"720x400\"}, {21, \"1920x1000\"}, {22, \"480x320\"}};"),
        ("sub", "\tif(VideoMode==1) \tPO2Str(\"VGA mode 800x600\"", "\tif(WinModeNow() > 20) PO2Str(WinModeNow() == 21 ? \"VGA mode 1920x1000\" : \"VGA mode 480x320\",DepthName(),3);\n    else if(VideoMode==1) \tPO2Str(\"VGA mode 800x600\""),
        ("sub", "    if(strlen((char *)Option.path))PO2Str(\"SEARCH PATH\"", "    WinOptionList();\n    if(strlen((char *)Option.path))PO2Str(\"SEARCH PATH\"")],
    "Src/Editor.c": [("sub", "            if (statuscount++ == 5000)", "            if (statuscount++ == 100)                     // (a pass is a millisecond here)"),
        # the editor's clipboard and Windows' are one: what is copied goes to both, and the newer of the two is pasted
        ("sub", "static int EdClipLen;\n", "static int EdClipLen;\nstatic uint32_t EdClipSeq;                              // Windows' clipboard when EdClip was last the newer\n"),
        ("sub", "    EdClip[len] = 0;\n    EdClipLen = len;\n", "    EdClip[len] = 0;\n    EdClipLen = len;\n    EdClipSeq = OsClipSeq();\n"),
        ("sub", "/* after a change that may have moved the cursor anywhere,", "// Windows' text taken, if it is the newer; line ends as the editor has them\nstatic void EdClipIn(void)\n{\n    const char *t;\n    int n = WinClipIn(&EdClipSeq, &t), k = 0;\n    if (n && EdSetClip((char *)t, n))\n    {\n        for (int i = 0; i < n; i++)\n            if (t[i] != '\\r')\n                EdClip[k++] = t[i];\n            else if (t[i + 1] != '\\n')\n                EdClip[k++] = '\\n';\n        EdClip[EdClipLen = k] = 0;\n    }\n}\n\n/* after a change that may have moved the cursor anywhere,"),
        ("sub", "    EdClipLen = 0;\n    EdCacheReset();", "    EdClipLen = 0;\n    EdClipSeq = OsClipSeq() - 1;                        // (Windows' is there to paste)\n    EdCacheReset();"),
        ("re", r"(            case SHIFT_F5:\n            case F8:\n)((?:[^\n]*\n){0,8}?)(                if \(EdClipLen == 0\))", r"\1\2                EdClipIn();\n\3"),
        ("sub", "            case CTRLKEY('V'):\n            case F5:\n", "            case CTRLKEY('V'):\n            case F5:\n                EdClipIn();\n"),
        ("sub", "                    SCursor(curx, cury);\n                    continue;\n                }\n            }\n            if (c == F5 || c == CTRLKEY('Y') || c == F10)", "                    SCursor(curx, cury);\n                    continue;\n                }\n                EdClipSeq = OsClipPut(EdClip, EdClipLen);\n            }\n            if (c == F5 || c == CTRLKEY('Y') || c == F10)"),
        ("sub", "        statuscount = 0;\n        do\n        {\n            ShowCursor(true);\n", "        statuscount = 0;\n        WinPasteTo = 3;\n        do\n        {\n            ShowCursor(true);\n"),
        ("sub", "        } while (c == -1);\n        ShowCursor(false);\n        UiPointer(0);\n        EdKeyNow = c;\n", "        } while (c == -1);\n        WinPasteTo = 0;\n        ShowCursor(false);\n        UiPointer(0);\n        EdKeyNow = c;\n"),
        ("sub", "        unsigned char ch = EdGetKey();\n        if (ch == '\\n')                                 // (CMM2: Enter is '\\n', EdInkey)", "        WinPasteTo = 4;\n        unsigned char ch = EdGetKey();\n        WinPasteTo = 0;\n        if (ch == '\\n')                                 // (CMM2: Enter is '\\n', EdInkey)"),
        ("sub", "#define EDIT_BUFFER_BYTES (1024 * 1024)", "#define EDIT_BUFFER_BYTES (WinLim.edit)"), ("sub", "EdDrive(name) == 'C' ? !usb_msc_is_mounted() : !MDD_SDSPI_CardDetectState()", "!WinDriveThere(EdDrive(name))"), ("sub", "FErrorMsg[EdDrive(name) == 'C' ? 21 : 20]", "FErrorMsg[21]"), ("sub", "    int c = MMInkey();\n    if (c == -1)\n        return -1;", "    int c = MMInkey();\n    if (c == -1)\n        return WinRelax(), -1;")],
    # FM: every drive of the PC (the CMM2 has A: and C:). FM's number of a drive is 1 for A:, 2 for C: as there, and the letter itself for the others
    "Inc/FileManager_cmm2.h": [
        ("sub", "static int FatFSFileSystem = 1;\n", "static int FatFSFileSystem = 1;\n#define FM_LETTER(fs)       ((fs) > 2 ? (char)(fs) : (fs) == 2 ? 'C' : 'A')\n#define FM_DRIVE(letter)    ((letter) == 'C' ? 2 : (letter) > 'C' ? (letter) : 1)\n"),
        ("sub", "    if(fs == 2 && !usb_msc_is_mounted()) return 0;\n    if(fs != 1 && fs != 2) return 0;\n", "    if(!WinDriveThere(FM_LETTER(fs))) return 0;\n"),
        ("sub", "filepath[0] = (fs == 2) ? 'C' : 'A';", "filepath[0] = FM_LETTER(fs);")],
    "Src/FileManager.c": [
        ("sub", "        routinechecks();\n        c = MMInkey();\n        if (c == ESC)", "        routinechecks();\n        c = MMInkey();\n        if (c == -1) WinRelax();\n        if (c == ESC)"),
        ("re", r"    return filesystem == 2 \? 'C' : 'A';[^\n]*", "    return FM_LETTER(filesystem);"),
        ("sub", "    if (filesystem == 2)\n        return 1;\n    return 0;\n", "    if (filesystem == 2 || (filesystem > 'C' && filesystem <= 'Z'))\n        return 1;\n    return 0;\n"),
        ("re", r"A/C:Dr(?:ive|v)(?=  S:Sort  F3:List(?:  SPACE:Mark(?:  /:Type-select)?)?\")", "V:Drive", 3),
        ("sub", "FM_HELP_ROW(\"A C\", \"Change drive\"", "FM_HELP_ROW(\"V  A  C\", \"Change drive\""),
        # V: the drives that are there, one chosen by its letter or a click on it; C and A as on the CMM2
        ("sub", "static int fm_confirm_action(const char *prompt)\n", """static int fm_pick_drive(void)
{
    char line[80] = "Drive?";
    int c, d, n = 6, col;
    for (d = 'A'; d <= 'Z'; d++)
        if (d != 'B' && WinDriveThere(d))
            n += sprintf(line + n, " %c", d);
    fm_draw_field(0, Option.Height - 1, Option.Width, line, FM_ANSI_STATUS, YELLOW, BLACK);
    fm_mouse_reset();
    while (1)
    {
        int clicked;
        routinechecks();
        c = MMInkey();
        if (c == ESC)
        {
            clicked = fm_terminal_mouse();
            if (!clicked)
                return 0;
        }
        else
            clicked = c == -1 && fm_mouse_poll();
        if (clicked)
        {
            col = fm_mouse_col;
            if (fm_mouse_kind != FM_MOUSE_LEFT || fm_mouse_row != Option.Height - 1 || col < 7 || col >= n || line[col] == ' ')
                continue;
            c = line[col];
        }
        if (c == -1)
        {
            WinRelax();
            continue;
        }
        c = mytoupper(c);
        if (c == 'B')
            c = 'A';
        if (c >= 'A' && c <= 'Z' && WinDriveThere(c))
            return c;
    }
}

static int fm_confirm_action(const char *prompt)
"""),
        ("sub", "        case 'A':\n        case 'B':\n        case 'C':\n        {\n            int newfs = c == 'C' ? 2 : 1;", """        case 'V':
        case 'A':
        case 'B':
        case 'C':
        {
            if (c == 'V')
            {
                c = fm_pick_drive();
                if (!c)
                {
                    fm_draw_field(0, Option.Height - 1, Option.Width, status, FM_ANSI_STATUS, YELLOW, BLACK);
                    break;
                }
            }
            int newfs = FM_DRIVE(c);"""),
        # G: a path with a drive's letter goes to that drive
        ("sub", "    if (!fm_resolve_path(panel->path, input, target, sizeof(target)))\n", "    int fs = panel->filesystem, drv = mytoupper(input[0]), other = input[1] == ':' && drv >= 'A' && drv <= 'Z';\n    if (other)\n        fs = FM_DRIVE(drv);\n    if (!fm_resolve_path(other ? \"/\" : panel->path, other ? input + 2 : input, target, sizeof(target)))\n"),
        ("sub", "    if (!fm_path_exists_dir(panel->filesystem, target))\n", "    if (!fm_path_exists_dir(fs, target))\n"),
        ("sub", "    strncpy(panel->path, target, FF_MAX_LFN - 1);\n", "    panel->filesystem = fs;\n    strncpy(panel->path, target, FF_MAX_LFN - 1);\n"),
        # A: is a folder on C: or another drive: nothing is copied onto itself or into itself by its other name, and both panels show what changed
        ("sub", "    int may = fm_may_write(dstfs, dstfile, status, statuslen);\n", "    if (WinSame(srcfile, dstfile))\n    {\n        snprintf(status, statuslen, \"Source and destination are the same\");\n        return 0;\n    }\n    int may = fm_may_write(dstfs, dstfile, status, statuslen);\n"),
        ("sub", "        if (src->filesystem == dst->filesystem && fm_path_contains_icase(srcpath, dstpath))\n", "        char from[FM_PATH_MAX + 2], to[FM_PATH_MAX + 2];\n        snprintf(from, sizeof(from), \"%c:%s\", fm_drive_letter(src->filesystem), srcpath);\n        snprintf(to, sizeof(to), \"%c:%s\", fm_drive_letter(dst->filesystem), dstpath);\n        if (WinInside(from, to))\n"),
        ("sub", "    if (other->filesystem == cur->filesystem &&\n        fm_stricmp(other->path, cur->path) == 0)\n", "    char a[FF_MAX_LFN + 3], b[FF_MAX_LFN + 3];\n    snprintf(a, sizeof(a), \"%c:%s\", fm_drive_letter(cur->filesystem), cur->path);\n    snprintf(b, sizeof(b), \"%c:%s\", fm_drive_letter(other->filesystem), other->path);\n    if (WinSame(a, b))\n")],
    "Src/Timers.c": [("re", r"([\w\]\[\.]+(?:->sfr)?)->BSRR = ([^;]+);", r"WinPins(\1, \2);", 0)],
    "Src/USBKeyboard.c": [("sub", "static bool USBenabled = false;", "bool USBenabled = false;"), ("re", r"([\w\]\[\.]+(?:->sfr)?)->BSRR = ([^;]+);", r"WinPins(\1, \2);", 0)],
    "Src/I2C.c": [("re", r"(static int i2c_transfer\([^\n]*\{\n\tI2C_TypeDef \*r = h->Instance;\n)", r"\1\tif(1) return WinI2c(h, held, addr8, buf, n, rd, hold, timeout);\n")],
    "Src/Rgb121.c": [("sub", "LTDC_Layer1->CLUTWR = ((uint32_t)k << 24) | (CLUT[k] & 0xFFFFFF);", "WinClut(k, CLUT[k]);", 2)],     # a write to the controller's table
    "Src/KeyboardMap.c": [                                          # the letters of Windows' own keyboard layout
        ("sub", "keyCode == USB_HID_KEYBOARD_KEYPAD_KEYPAD_NUM_LOCK_AND_CLEAR)\n\t\treturn 0;\n",
                "keyCode == USB_HID_KEYBOARD_KEYPAD_KEYPAD_NUM_LOCK_AND_CLEAR)\n\t\treturn 0;\n\t{ int w = WinKeyChar(keyCode, modifier); if(w >= 0) return w; }\n"),
        ("sub", "uint8_t c = APP_MapKeyToUsage(key, modifier);", "uint8_t c = WinKeyPress(key, modifier);"),
        # a switch's bounce is not for here, and letters typed by another program, or sent by a remote desktop, can come this close together
        ("sub", "if (data == lastdata && HAL_GetTick() - lasttime < 25)", "if (0 && data == lastdata && HAL_GetTick() - lasttime < 25)"),
    ],
    "Src/External.c": [("sub", "CountInterrupt=(char *)option;", "CountInterrupt=(char *)(uint32_t)option;"), 
        # an output's level can be read back
        ("re", r"([\w\]\[\.]+(?:->sfr)?)->BSRR = ([^;]+);", r"WinPins(\1, \2);", 0),("sub", "uint32_t c = DWT->CYCCNT;", "uint32_t c = WinCycles();"), ("sub", "RxCycLast = DWT->CYCCNT;", "RxCycLast = WinCycles();"),
        # BITSTREAM sets its timer going by a macro that writes the register, which win/hal.c does not see: it waited for ever
        ("re", r"__HAL_TIM_ENABLE\(&htim17\);", "HAL_TIM_Base_Start(&htim17);", 0),
        # open-collector: the pull-up, which the CMM2 sets in the chip's register
        ("re", r"\t\tint b = 2 \* __builtin_ctz\(PinDef\[pin\]\.bitnbr\);[^\n]*\n\t\tMODIFY_REG\(PinDef\[pin\]\.sfr->PUPDR, 3u << b, GPIO_PULLUP << b\);[^\n]*\n",
         "\t\tWinPinPull(PinDef[pin].sfr, PinDef[pin].bitnbr, 1);          // the pull-up alone: PinSetBit's CNPUSET makes the pin an input\n", 1)],
    "Src/stepper_cmm2.c": [("sub", "DWT->CYCCNT", "WinCycles()", 2)],
    "Src/main.c": [("sub", "  RBMode = (Option.Compile <= RB_SHADOW && RB_STREAM_SIZE) ? Option.Compile : RB_OFF;", "  RBMode = RB_OFF; /* (there is no compiler here) */"),
        ("sub", "void CheckAbort(void) {\n", "void CheckAbort(void) {\n\tWinCSubCheck();\n"), ("sub", "SDMemory=GetMemory(512*1024);", "SDMemory=GetMemory(PROG_FLASH_SIZE);"), ("sub", "mymemset(SDMemory,0xFF,512*1024);", "mymemset(SDMemory,0xFF,PROG_FLASH_SIZE);"), ("sub", "(toupper(*p) == 'A' || toupper(*p) == 'B' || toupper(*p) == 'C')", "isalpha(*p)"), 
        ("re", r"^int OPTSIZE main\(void\)", "int FirmwareMain(void)"),
        ("sub", "      OSK_OnPromptIdle(); ", "      WinAtPrompt();\n      OSK_OnPromptIdle(); "),
        # the marks a firmware's first start leaves in its own flash: in the flash kept in a file, not in the program
        ("re", r"^const int64_t initoptions\[4\].*$", "#define initoptions ((const int64_t *)0x080FFFE0)"),
        # a first start's questions: Windows has the time, and knows the keyboard
        ("sub", "if(asktime || (optionsreset && keptkb < 0)) firstinit(asktime, optionsreset && keptkb < 0);", "(void)asktime; if(optionsreset) WinFirstStart();"),
        ("sub", "thread's own, Thread.c)\n\t\t    } while(c == -1);", "thread's own, Thread.c)\n\t\t       if(c == -1) WinRelax();\n\t\t    } while(c == -1);"),
        ("sub", "\t\t    loopback:\n\t\t    do {\n", "\t\t    loopback:\n\t\t    WinPasteTo = 1;                                          // (a line is being typed: Ctrl+V pastes)\n\t\t    do {\n"),
        ("sub", "if(c == -1) WinRelax();\n\t\t    } while(c == -1);\n", "if(c == -1) WinRelax();\n\t\t    } while(c == -1);\n\t\t    WinPasteTo = 0;\n"),
        ("cut", "uSec"),
    ],
    "Src/stm32h7xx_it.c": [                                         # a fault comes to CrashRestart from win/os.c
        # a PLAY TONE that reaches its end fades over its last 5 ms, as StopAudio's sounds do: it stopped at full level, a click (FAULTS.md, 8)
        ("sub", "volatile int AudioFade, AudioFadeN;\n", "volatile int AudioFade, AudioFadeN;\nvolatile int ToneFade;\n"),
        ("sub", "        \tSoundPlay--;\n", "        \tSoundPlay--;\n        \tif(SoundPlay < (uint64_t)ToneFade) { int f = (int)((SoundPlay << 15) / ToneFade); if(f < g) g = f; }\n"),
        ("cut", "HardFault_Handler"),
        ("sub", "else if(++Crash.boots >= 3) while(1);", "else if(++Crash.boots >= 3) { extern void WinCrashLoop(void); WinCrashLoop(); }"),
        ("re", r"^void (MemManage|BusFault|UsageFault)_Handler\(void\) __attribute__\(\(alias.*$", "", 3),
    ],
    "Src/GPS.c": [("sub", "struct _reent *reent = _REENT;", "static struct tm tmbuf;"), ("sub", "  _REENT_CHECK_TM(reent);\n", ""),
                  ("sub", "(struct tm *)_REENT_TM(reent)", "&tmbuf")],
    "Src/FileIO.c": [("sub", "if(strcasecmp(dir, todir) == 0) error(\"Source and", "if(strcasecmp(dir, todir) == 0 || WinSame(dir, todir)) error(\"Source and"), ("sub", "if(strcasecmp(a, b) == 0) error(\"Source and destination are the same\");\n\tCopyOneFile", "if(strcasecmp(a, b) == 0 || WinSame(a, b)) error(\"Source and destination are the same\");\n\tCopyOneFile"),
        ("sub", '"The logical drive number is invalid"', '"Drive not present"'), ("sub", "    p = strupr(getFstring(cmdline));  // get the directory name and convert to a standard C string\n    for(i=0;i<strlen(p);i++)if(p[i]=='\\\\')p[i]='/';  //allow backslash for the DOS oldies\n    if(strcmp(p,\".\")==0)return;",
            "    if((p = WinChdir(cmdline)) == NULL) p = strupr(getFstring(cmdline));  // get the directory name and convert to a standard C string\n    for(i=0;i<strlen(p);i++)if(p[i]=='\\\\')p[i]='/';  //allow backslash for the DOS oldies\n    if(strcmp(p,\".\")==0)return;"),
        ("sub", "ImageLayout((unsigned char *)img, 512 * 1024, NULL)", "ImageLayout((unsigned char *)img, PROG_FLASH_SIZE, NULL)"),
        # A: is the folder; any other letter is the PC's own drive (the CMM2 has only C:, its USB drive)
        ("sub", "if(drive != 'C' && (disk_status(0)", "if(drive == 'A' && (disk_status(0)"),
        ("sub", "if(d != 'A' && d != 'C') error", "if(d < 'A' || d > 'Z') error", 2),
        ("sub", "static char DrivePaths[2][FF_MAX_LFN] = { \"A:/\", \"C:/\" };", "static char DrivePaths[26][FF_MAX_LFN];\nstatic char *DriveOwn(char d) { char *p = DrivePaths[d - 'A']; if(!*p) { p[0] = d; p[1] = ':'; p[2] = '/'; p[3] = 0; } return p; }"),
        ("re", r"DrivePaths\[d == 'C'\]", "DriveOwn(d)", 2), ("re", r"DrivePaths\[old\[0\] == 'C'\]", "DriveOwn(old[0])"), ("re", r"DrivePaths\[oldfilepath\[0\] == 'C'\]", "DriveOwn(oldfilepath[0])"),
        ("sub", "if(d == 'C' && !usb_msc_is_mounted())", "if(!WinDriveThere(d))"), ("sub", "if(drv == 'C' && !usb_msc_is_mounted())", "if(!WinDriveThere(drv))"),
        ("sub", "f_chdrive(filepath[0] == 'C' ? \"C:\" : \"A:\");", "f_chdrive(filepath);"),
        ("sub", "    if(!usb_msc_is_mounted()) { ErrorThrow(21); return false; }\n", "    if(!WinDriveThere(filepath[0])) { ErrorThrow(21); return false; }\n    if(1) { f_chdrive(filepath); return 1; }\n"),
        ("sub", "if(filepath[0] == 'C') return InitUSBDrive();", "if(filepath[0] != 'A') return InitUSBDrive();"),
        ("sub", "    if(!usb_msc_is_mounted()) return 0;\n", "    if(1) return WinDriveThere('C');\n"),
        ("re", r'"USB drive not present"( +// 21)', r'"Drive not present"\1'),
        ("sub", "_Static_assert(FF_MAX_LFN == 128, \"the messages below give 127 characters\");", "_Static_assert(FF_MAX_LFN == 256, \"the messages below give 255 characters\");"),
        ("sub", "\"Filename > 127 characters\" : \"Pathname > 127 characters\"", "\"Filename > 255 characters\" : \"Pathname > 255 characters\""),
        ("sub", "(char *)address, size, &nbr);", "(char *)(uint32_t)address, size, &nbr);", 2), ("sub", "#include <unistd.h>\n", ""), ("sub", "#include <sys/stat.h>\n", "#include \"winunistd.h\"\n")],
    "Drivers/STM32H7xx_HAL_Driver/Inc/stm32h7xx_hal_tim.h": [
        ("re", r"^#define __HAL_TIM_SET_COUNTER.*$", "#define __HAL_TIM_SET_COUNTER(h, v) WinTimerSet((void *)(h)->Instance, v)"),
        ("re", r"^#define __HAL_TIM_GET_COUNTER.*$", "#define __HAL_TIM_GET_COUNTER(h) WinTimerGet((void *)(h)->Instance)"),
    ],
    "Src/USBDrive.c": [("sub", "return msc_mounted;\n}\n\n/*---", "return WinDriveThere('C');\n}\n\n/*---")],
    "FATFS/ffconf.h": [("re", r"#define FF_MAX_LFN\t\t128", "#define FF_MAX_LFN\t\t256"), ("re", r"#define FF_LFN_BUF\t\t127", "#define FF_LFN_BUF\t\t255")],
    "Inc/net/NetBlock.h": [("sub", "#define NET_BLOCK_SIZE 0x20000 ", "#define NET_BLOCK_SIZE 0x400000 ")],
    "Inc/net/lwipopts_examples_common.h": [("sub", "#define MEM_ALIGNMENT 4", "#define MEM_ALIGNMENT 8"), ("re", r"#define TCP_SND_BUF .*", "#define TCP_SND_BUF (40 * TCP_MSS)")],
    "Inc/net/lwipopts.h": [("sub", "#define TCP_WND (16 * TCP_MSS)", "#define TCP_WND (44 * TCP_MSS)")],
    "Inc/Flash.h": [("re", r"^#define EDIT_BUFFER_SIZE 512\*1024", "#define EDIT_BUFFER_SIZE (WinLim.load)"),
        # the network is Windows' own: always there for the WEB commands, and so is the PC's Bluetooth, but not for these
        ("sub", "#define RadioWifiOn() (!(Option.Radio & RADIO_WIFI_OFF))", "#define RadioWifiOn() 1"), ("sub", "#define RadioBtOn() (!(Option.Radio & RADIO_BT_OFF))", "#define RadioBtOn() 0")],
    "Src/flash.c": [("sub", "void ResetAllOptions(void) {\n", "void ResetAllOptions(void) {\n    WinOptionReset();\n"), ("re", r"^(\tOption\.Radio = RADIO_WIFI_OFF \| RADIO_BT_OFF;)", r"\tOption.disabletftp = 1;        // (Windows: a server only if it is asked for)\n\1")],
    "Src/net/WebMite_cmm2.c": [("sub", '#include "cyw43_fw_cmm2.h"', "extern void cyw43_fw_release(void);"), 
        # the block is lwip.c's own memory, not MMBasic's; the start is the PC's network looked at, with no radio
        ("cut", "WebBlockSet", "WebBlockInHeap", "BtBlockInHeap", "WebStart", "WebLend", "WebGiveBack", "BtService"),
        ("end", """
void WebBlockSet(void) { WebNameSet(); }
int WebBlockInHeap(void **addr, int *size) { (void)addr; (void)size; return 0; }
int BtBlockInHeap(void **addr, int *size) { (void)addr; (void)size; return 0; }
void WebStart(void) {
    NetClockSet(ClockUTC());
    if(cyw43_arch_init()) return;
    startupcomplete = 1;
    WebConnectBoot();
}
void WebLend(void) {}
void WebGiveBack(void) {}
void BtService(void) {}
"""),
        ("sub", "    if (ThreadCount) ThreadPoll();\n", "    extern void WinNetRest(void);\n    if (ThreadCount) ThreadPoll();\n    else WinNetRest();\n"),
        ("sub", "    if (tp) {\n        uint8_t radio = 0;\n", "    if (tp) {\n        uint8_t radio = 0;\n        if(PicoFlavour() != PICO_NONE) return 1;\n        error(\"Windows has charge of the radio\");\n"),
        ("sub", "            if (*p && *p != '\\'') idle = getint((unsigned char *)p, 0, 250);\n", "            if (*p && *p != '\\'') idle = getint((unsigned char *)p, 0, 250);\n            if(PicoFlavour() != PICO_NONE) return 1;\n"),
        ("sub", "RadioBtOn() ? \"Bluetooth not available\" : \"Bluetooth is off (OPTION RADIO)\"", "\"Choose the speaker in Windows' sound settings\""),
        # OPTION WIFI: taken, so that a program that gives it runs, but the network is Windows'; the password is not kept
        ("sub", "        setwifi((unsigned char *)tp);\n", "        setwifi((unsigned char *)tp);\n        memset(Option.PASSWORD, 0, sizeof(Option.PASSWORD));\n"),
        ("sub", "    if (radio != (RADIO_BT_OFF |", "    if (0 && radio != (RADIO_BT_OFF |"),
        ("sub", "if (Option.disabletftp == 1) PO2Str(\"TFTP\", \"OFF\", 1);", "if (!Option.disabletftp) PO2Str(\"TFTP\", \"ON\", 1);")],
    "Src/net/picomite/WiFi.c": [
        # joined as soon as the PC has an address, whatever OPTION WIFI says, and said at the prompt only if there are servers
        ("sub", "        if (*Option.SSID)\n        {\n            if (*Option.ipaddress)", "        if (1)\n        {\n            if (*Option.ipaddress)"),
        ("sub", "wj_connect(!CurrentLinePtr && !LoaderActive);", "wj_connect(0);"),
        ("re", r"if \(say\)\n +MMPrintString\(Option\.hostname\);", ";"), ("sub", "MMPrintString(\" connecting to WiFi...\\r\\n\");", ";"),
        ("sub", "        bool notice = !CurrentLinePtr && !LoaderActive && !wj.waited;", "        bool notice = !CurrentLinePtr && !LoaderActive && !wj.waited && (Option.TCP_PORT || Option.UDP_PORT || Option.Telnet || !Option.disabletftp);"),
        ("sub", "\"\\r\\nWiFi connected %s\\r\\n\"", "\"\\r\\nConnected %s\\r\\n\""),
        ("sub", "if (notice)\n                    MMPrintString(\"\\r\\nWiFi not connected yet: still trying\\r\\n> \");", ";")],
    "Inc/Memory.h": [("re", r"^#define FUNEND\s.*$", "#define FUNEND (FUNBASE + 36 * 513)"), ("re", r"^#define SRAMEND\s.*$", "#define SRAMEND 0x38070000"),
                     ("re", r"^#define SDRAMBASE\s.*$", "#define SDRAMBASE (WinLim.heap)"), ("re", r"^#define SDRAMEND\s.*$", "#define SDRAMEND (WinLim.heapend)"),
                     ("re", r"^#define SDRAMEXEC\s.*$", "#define SDRAMEXEC (WinLim.heapexec)"), ("re", r"^#define PROGRAM_RAM\s.*$", "#define PROGRAM_RAM (WinLim.prog)"),
                     ("re", r"^#define SDMAP_SIZE\s.*$", "#define SDMAP_SIZE (WinLim.mapsize)"), ("sub", "*StrTmpLocalIndex, StrTmpLocalIndex_main[];", "dummy_StrTmp;\nextern volatile unsigned short *StrTmpLocalIndex, StrTmpLocalIndex_main[];"),
                     ("re", r"#define LOADER_BASE(\s+)0xD1800000", r"#define LOADER_BASE\g<1>0x60000000", 1),       # (below 2 GB, and room for 64-bit pointers)
                     ("re", r"#define LOADER_SIZE(\s+)0x800000\b", r"#define LOADER_SIZE\g<1>0x8000000", 1)],
    # the radio pumped from inside a program that is busy: Windows' network needs none
    "Src/net/LoaderNet.c": [("cut", "SWPMI1_IRQHandler", "LoaderNetPumpEntry"),
        ("sub", "/* SWPMI1_IRQHandler: the Windows layer's */", "void SWPMI1_IRQHandler(void) {}"), ("sub", "/* LoaderNetPumpEntry: the Windows layer's */", "void LoaderNetPumpEntry(void) {}")],
}

# the pins: win/pins.c (a Raspberry Pi's connector, with Linux)
for f, l in {
    'Src/External.c': [
        # a 5 V distance sensor is behind a level converter, and 20 us do not get through one (40 do)
        ('sub', 'PinSetBit(trig, LATSET); uSec(20); PinSetBit(trig, LATCLR); ', 'PinSetBit(trig, LATSET); uSec(trig == echo ? 20 : 200); PinSetBit(trig, LATCLR); '),
        # a DHT's answer: in a quiet moment. That can take 0.1 s to come, and the line stays high until then: a DHT22 that is held low for more
        # than some 20 ms does not answer
        ('sub', '    ExtCfg(pin, EXT_OC_OUT, 0);\n    if(argc==7){\n', '    PinSetBit(pin, LATSET);\n    ExtCfg(pin, EXT_OC_OUT, 0);\n    if(argc==7){\n'),
        ('sub', '    // pulse the pin low for 1mS\n', '    WinExact(1); WinExact(2);\n    // pulse the pin low for 1mS\n'),
        ('sub', '    uSec(1000+scale*18000);\n', '    uSec(1000+scale*18000);\n    WinExact(2);\n'),
        ('sub', '    uSec(5);\n    // wait for the DHT22 to pull', '    if(WinPinsThere()) { if(WinDht(pin, &r)) goto have_bits; goto error_exit; }\n    uSec(5);\n    // wait for the DHT22 to pull'),
        ('sub', '    // we have all 40 bits\n', 'have_bits:\n    // we have all 40 bits\n'),
        ('re', r'(normal_exit:\n)(    ExtCfg\(pin, EXT_NOT_CONFIG, 0\);\n    PinSetBit\(pin, LATCLR\);\n\})', r'\1    WinExact(0);\n\2'),
        # the other commands whose times are in microseconds: real-time where the user may (WinExact: 3 at once, 4 at once and it may last)
        ('sub', '        PinSetBit(pin, LATINV);                    // starting edge of the pulse\n        uSec(x * 1000 + y);\n        PinSetBit(pin, LATINV);                    // finishing edge\n', '        WinExact(x ? 4 : 3);\n        PinSetBit(pin, LATINV);                    // starting edge of the pulse\n        uSec(x * 1000 + y);\n        PinSetBit(pin, LATINV);                    // finishing edge\n        WinExact(0);\n'),
        ('sub', '    writeusclock(0);\n    if(polarity) {\n', '    WinExact(4);\n    writeusclock(0);\n    if(polarity) {\n'),
        ('re', r'if\(readusclock\(\) > (t[12])\) return;', r'if(readusclock() > \1) { WinExact(0); return; }', 0),
        ('sub', '    t1 = readusclock();\n    iret = t1;\n', '    t1 = readusclock();\n    WinExact(0);\n    iret = t1;\n'),
        ('sub', '    PinSetBit(trig, LATSET); uSec(trig', '    WinExact(4);\n    PinSetBit(trig, LATSET); uSec(trig'),
        ('re', r'\{ fret = -2; return; ?\}', '{ WinExact(0); fret = -2; return; }', 2),
        ('sub', '            fret = -1;\n            return;\n', '            WinExact(0);\n            fret = -1;\n            return;\n'),
        ('sub', '    techo=ReadCoreTimer();\n', '    techo=ReadCoreTimer();\n    WinExact(0);\n'),
        ('re', r'__disable_irq\(\);(\n\s*MX_TIM17_Init\()', r'__disable_irq(); WinExact(1);\1', 0),
        ('re', r'(HAL_TIM_Base_Stop\(&htim17\);\n\s*)__enable_irq\(\);', r'\1WinExact(0); __enable_irq();', 0),
        ('sub', '        IRSendSignal(pin, 186);\n', '        WinExact(1);\n        IRSendSignal(pin, 186);\n'),
        ('sub', '            cmd >>= 1;\n        }\n    } else {\n', '            cmd >>= 1;\n        }\n        WinExact(0);\n    } else {\n'),
        ('sub', '\tserialtx(1ULL << PinGP(pin), (unsigned char *)s, baud);\n', '\tWinExact(1);\n\tserialtx(1ULL << PinGP(pin), (unsigned char *)s, baud);\n\tWinExact(0);\n'),
        ('sub', '\t__disable_irq();\n\tRxCycLast = WinCycles();\n', '\t__disable_irq(); WinExact(4);\n\tRxCycLast = WinCycles();\n'),
        ('sub', 'done:\n\t__enable_irq();\n', 'done:\n\tWinExact(0); __enable_irq();\n'),
        ('sub', 'void ExtCfg(int pin, int cfg, int option) {\n\tuint32_t edge = GPIO_MODE_IT_RISING, pull = GPIO_PULLDOWN;      // a counting input\'s, unless SETPIN CIN says\n\tint i;\n\n    if(IsInvalidPin(pin)) error("Invalid pin");\n', 'void ExtCfg(int pin, int cfg, int option) {\n\tuint32_t edge = GPIO_MODE_IT_RISING, pull = GPIO_PULLDOWN;      // a counting input\'s, unless SETPIN CIN says\n\tint i;\n\n    if(WinPinsThere() && cfg == EXT_NOT_CONFIG && IsInvalidPin(pin)) return;\n    if(IsInvalidPin(pin)) error("Invalid pin");\n'),
        ('sub', 'void initExtIO(void) {\n\tint i;\n', 'void initExtIO(void) {\n\tint i;\n\tWinPinsGo();\n'),
        ('re', '(PinDef\\[(\\w+)\\]\\.sfr)->ODR \\^= (PinDef\\[\\2\\]\\.bitnbr);', 'WinPinsNot(\\1, \\3);', 0),
        ('re', 'PinDef\\[pin\\]\\.sfr->IDR & PinDef\\[pin\\]\\.bitnbr', 'WinPinsIn(PinDef[pin].sfr, PinDef[pin].bitnbr)', 0),
        ('sub', 'GPPortReg[i]->ODR : GPPortReg[i]->IDR;', 'GPPortReg[i]->ODR : WinPinsIn(GPPortReg[i], 0xFFFF);'),
        ('sub', '    PinSetBit(pin, CNPUCLR);  PinSetBit(pin, CNPDCLR);\n', '    if(!WinPinsThere()) { PinSetBit(pin, CNPUCLR);  PinSetBit(pin, CNPDCLR); }\n'),
        ('sub', '\tcase TRISSET:\n\t\tGPIO_InitDef.Pull = GPIO_NOPULL; //set as input with no pullup or down\n\t\tGPIO_InitDef.Pin = PinDef[pin].bitnbr;\n\t\tGPIO_InitDef.Mode = GPIO_MODE_INPUT;\n\t\tGPIO_InitDef.Speed = GPIO_SPEED_FREQ_VERY_HIGH;\n\t\tHAL_GPIO_Init(PinDef[pin].sfr, &GPIO_InitDef);\n\tcase TRISCLR:\n', '\tcase TRISSET:\n\t\tGPIO_InitDef.Pull = GPIO_PULLUP;                              // (as it ends on the CMM2, by way of the next two cases)\n\t\tGPIO_InitDef.Pin = PinDef[pin].bitnbr;\n\t\tGPIO_InitDef.Mode = GPIO_MODE_INPUT;\n\t\tGPIO_InitDef.Speed = GPIO_SPEED_FREQ_VERY_HIGH;\n\t\tHAL_GPIO_Init(PinDef[pin].sfr, &GPIO_InitDef);\n\t\treturn;\n\tcase TRISCLR:\n'),
        ('sub', 'void IRSendSignal(int pin, int half_cycles) {\n', 'void IRSendSignal(int pin, int half_cycles) {\n    if(WinPinsThere()) { WinIrPulses(pin, half_cycles); return; }\n'),
        ('sub', '    \tp-=(nbr*colours);\n', '    \tp-=(nbr*colours);\n    \tif(WinWs2812(pin, (uint8_t *)p, nbr*colours, T1H, T1L, T0H)) return;\n'),
    ],
    'Src/MM_Misc.c': [
        ('sub', 'v = ExtInp(inttbl[i].pin);', 'v = WinPinNow(inttbl[i].pin);'),
    ],
    'Src/main.c': [
        ('sub', 'PinDef = (struct s_PinDef *)PinDef40;', 'PinDef = WinPinDef(PinDef40);'),
    ],
    'Src/I2C.c': [
        ('sub', 'static void i2c_release(I2C_HandleTypeDef *h, int *held) {\n', 'static void i2c_release(I2C_HandleTypeDef *h, int *held) {\n\tif(1) { WinI2cRelease(h, held); return; }\n'),
        ('re', '    PinSetBit\\((P_I2C\\d?_SDA), TRISSET\\);\\n    if\\(PinRead\\(\\1\\) == 0\\) \\{', '    if(!WinPinsThere()) PinSetBit(\\1, TRISSET);\\n    if(!WinPinsThere() && PinRead(\\1) == 0) {', 0),
    ],
    'Src/SPI.c': [
        ('sub', 'static uint32_t SpiPrescaler(int speed) {\n', 'static uint32_t SpiPrescaler(int speed) {\n    WinSpiHz = speed;\n'),
        ('re', '        while\\(nbr--\\) \\{\\n\\s*mybuff\\.aTxBuffer=\\*d\\+\\+;\\n\\s*HAL_SPI_Transmit\\((&hspi\\d), mybuff\\.cTxBuffer,1, 5000\\);\\n\\s*\\}\\n', '        (void)mybuff; WinSpiMany(\\1, d, nbr, 0);\\n', 0),
        ('re', '        for\\(i = 0; i < nbr; i\\+\\+\\) \\{\\n\\s*mybuff\\.aRxBuffer=0;\\n\\s*HAL_SPI_TransmitReceive\\((&hspi\\d), mybuff\\.cRxBuffer, mybuff\\.cRxBuffer, 1, 5000\\);[^\\n]*\\n\\s*rbuf\\[i\\] = mybuff\\.aRxBuffer;\\n\\s*\\}\\n', '        (void)mybuff; (void)i; WinSpiMany(\\1, rbuf, nbr, 1);\\n', 0),
    ],
    'Src/Loader.c': [
        ('sub', 'return (PinDef[pin].sfr->IDR & PinDef[pin].bitnbr) != 0;', 'return WinPinsIn(PinDef[pin].sfr, PinDef[pin].bitnbr) != 0;'),
        ('sub', '        if(mode == CMM2_PIN_OD && pull != CMM2_PULL_NONE) {', '        if(mode == CMM2_PIN_OD) WinPinPull(PinDef[pin].sfr, PinDef[pin].bitnbr, pull == CMM2_PULL_UP ? 1 : pull == CMM2_PULL_DOWN ? 2 : 0);\n        if(mode == CMM2_PIN_OD && pull != CMM2_PULL_NONE) {'),
    ],
    'Src/Onewire.c': [
        # Linux comes between: the timed parts in a quiet moment, the Pi's own pull-up besides the resistor, and a temperature only if its check byte is right
        ('re', r'PinSetBit\(pin, ODCSET\);', 'WinWire(pin);', 0), ('re', r'ExtCfg\(pin, EXT_NOT_CONFIG, 0\);(\s*// set pin to unconfigured)', r'WinWireFree(pin);\1', 0),
        ('sub', '\tPinSetBit(pin, LATCLR);\t\t\t\t\t\t\t\t\t\t\t// drive pin low\n\tuSec(481);', '\tWinExact(1); WinExact(2);\n\tPinSetBit(pin, LATCLR);\t\t\t\t\t\t\t\t\t\t\t// drive pin low\n\tuSec(481);'),
        ('re', r'(uSec\(481\);[^\n]*\n\t)(PinSetBit\(pin, TRISSET\);)', r'\1if(!WinPinsThere()) \2'),
        ('re', r'(uSec\(411\);[^\n]*\n)', r'\1\tWinExact(0);\n'),
        ('re', r'(    __disable_irq\(\);)(\n\tfor \(loop)', r'\1 WinExact(1); WinExact(2);\2', 2), ('sub', '    __enable_irq();\n', '    WinExact(0); __enable_irq();\n', 2),
        ('sub', 'long long int *ds18b20Timers;\n', '''long long int *ds18b20Timers;
static MMFLOAT WinTemp(int pin) {                                   // a Raspberry Pi's: all nine bytes, and again if the ninth does not agree
    unsigned char b[9], crc; int i, k, any;
    if(!ow_readBit(pin) && !ow_readBit(pin)) return 1000.0;         // the conversion is not over
    for(k = 0; k < 10; k++) {
        if(!ow_reset(pin)) continue;
        ow_writeByte(pin, 0xcc); ow_writeByte(pin, 0xBE);
        for(i = any = crc = 0; i < 9; i++) { any |= b[i] = ow_readByte(pin); crc ^= b[i]; for(int n = 0; n < 8; n++) crc = crc & 1 ? crc >> 1 ^ 0x8C : crc >> 1; }
        if(any && crc == 0) return (MMFLOAT)((short)(((unsigned short)b[1] << 8) | b[0])) / 16.0;
    }
    return 1000.0;
}
'''),
        ('sub', '\tif(!ow_readBit(pin)) {\n\t\tfret = 1000.0;', '\tif(WinPinsThere()) fret = WinTemp(pin);\n\telse if(!ow_readBit(pin)) {\n\t\tfret = 1000.0;'),
        ('sub', '        uSec(10);\n\t\tPinSetBit(pin, LATSET);\t', '        uSec(WinPinsThere() ? 4 : 10);                              // (Linux adds 5 us: under the 15 that a 1 may take)\n\t\tPinSetBit(pin, LATSET);\t'),
        ('re', '(int ow_readBit\\(int pin\\) \\{\\n\\tint result;\\n)', "\\1\tif(WinPinsThere()) {                                            // (Linux takes longer to change a pin's direction: open drain throughout)\n\t\tWinWire(pin);\n\t\tWinWireAt(0); PinSetBit(pin, LATCLR);                       // (read within the 15 us that a sensor promises, but not at once: the line rises slowly)\n\t\tPinSetBit(pin, LATSET);\n\t\tWinWireAt(11);\n\t\tresult = PinRead(pin);\n\t\tWinWireAt(70);\n\t\treturn result;\n\t}\n"),
    ],
}.items(): PATCHES.setdefault(f, []).extend(l)
