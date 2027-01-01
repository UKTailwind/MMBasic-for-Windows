"""What tools/apps.py changes in each of the CMM2's apps: the hardware they reach for themselves. name: {file: edits}, an edit as in patches.py."""
# (in C++ code for Linux a long is an int too (sdk/build.py): of two functions, one for each, one is left out)
def both(t): return ("sub", t, "#ifndef CMM2_LINUX\n" + t + "\n#endif\n")
PATCHES = {
    "nes": {"frank-nes/src/core_quicknes/data_reader.h": [both("\tconst char * read_avail( void* p, long* n );"), both("\tvoid set_size( long n )             { set_size( STATIC_CAST(uint64_t, n) ); }")],
            "frank-nes/src/core_quicknes/data_reader.cpp": [both("const char * Data_Reader::read_avail( void* p, long* n )\n{\n\tint i = STATIC_CAST(int, *n);\n\tconst char * err = read_avail( p, &i );\n\t*n = i;\n\treturn err;\n}")]},
    "scummvm": {"frank-quest/src/common/func.h": [both("GENERATE_TRIVIAL_HASH_FUNCTOR(long);"), both("GENERATE_TRIVIAL_HASH_FUNCTOR(unsigned long);")]},
    # its processor in C, which it has too, not its ARM code: the two tables that hold pointers are then twice as long
    # (a wait for the display's next frame: delay_us rests the PC's processor there, win/app_wait.h)
    "amiga": {"amiga_cmm2.c": [("sub", "while (flip_to >= 0 && !quit) { }", "while (flip_to >= 0 && !quit) cmm2->delay_us(100);", 2)]},
    "bbc": {"bbc_cmm2.c": [("sub", "if(g_frank_limit_speed) while(flip_to >= 0) { }", "if(g_frank_limit_speed) while(flip_to >= 0) cmm2->delay_us(100);"), ("sub", "if(g_frank_limit_speed) while(ready) { }", "if(g_frank_limit_speed) while(ready) cmm2->delay_us(100);"), ("sub", "if(npages == 2) while(flip_to >= 0) { }", "if(npages == 2) while(flip_to >= 0) cmm2->delay_us(100);")], "make.py": [("sub", "'THUMB_CPU_USE_ASM=1', 'CPU_ASM_INLINE_BREAKOUT', 'PI_ASM32=1']", "'THUMB_CPU_USE_ASM=0']"),
                        ("sub", "sources() + [pixels_o(), cpu_asm_o(gen_dir)]", "sources()"),
                        ("sub", "['--cflag=-w'", "['--cflag=-includeassert.h', '--cflag=-w'")],
            "frank-micro/src/bem/pico/video/display.c": [("sub", "#if PICO_ON_DEVICE || PI_ASM32", "#if (PICO_ON_DEVICE && !CMM2_WINDOWS) || PI_ASM32", 2)]},
    # the folder, not the archive beside it
    "browser": {"make.py": [("sub", "'freetype-*'))[0]", "'freetype-*[0-9]'))[0]")]},
    # it starts itself again after a change of machine: sdk/crt0.c does that here
    "spectrum": {"spectrum_cmm2.cpp": [("re", r"(?s)static uint32_t \*pristine;.*?keep_data_call\)\(void\) = keep_data;\n", 'extern "C" void cmm2win_keep(void); extern "C" __attribute__((noreturn)) void cmm2win_again(void);\n__attribute__((constructor)) static void keep_data(void) { cmm2win_keep(); }\n', 1),
                                       ("re", r"(?s)    const struct cmm2_services \*svc = cmm2;\n    cmm2img_start \*s = cmm2_start;\n.*?    svc->frame_hook\(NULL\);\n    svc->audio_stop\(\);\n    ff_close_all\(\);\n.*?for\(;;\) \{ \}\n",
                                        "    cmm2->frame_hook(NULL);\n    cmm2->audio_stop();\n    ff_close_all();\n    cmm2win_again();\n", 1)],
                 "pico-spec/src/Graphics/Graphics.h": [both("\tvoid print%s(%sint number, int base = 10, int minCharacters = 1)%s{\n\t\tprint%s(%s, base, minCharacters);\n\t}" % (ln, u, t, ln, c)) for ln, u, c, t in
                     (("", "", "long(number)", " "), ("ln", "", "long(number)", " "), ("", "unsigned ", "(unsigned long)(number)", " "), ("ln", "unsigned ", "(unsigned long)(number)", "\t"))],
                 "pico-spec/src/MemESP.cpp": [("sub", 'sizeof(mem_desc_int_t) == 12', 'sizeof(mem_desc_int_t) == 8 + sizeof(void *)')],
                 "pico-spec/src/Tape.cpp": [("sub", "        size_t size;\n        if (f_read(&tape, sch,", "        UINT size;\n        if (f_read(&tape, sch,")]},
    # (GCC for a 64-bit ARM stops at an argument whose type says aligned(1); that processor takes such an access as it is)
    "pc386": {"tiny386/fast/fast.h": [("sub", "#if defined(__mips__) || defined(I386_ALIGNED_ONLY)", "#if defined(__mips__) || defined(I386_ALIGNED_ONLY) && !defined(__aarch64__)")]},
    # its makers of Thumb code off, the general way to find the registers, the stack where it is, and @micropython.native taken as plain Python
    "micropython": {"ports/cmm2/Makefile": [("sub", "shared/runtime/gchelper_native.c", "shared/runtime/gchelper_generic.c")],
                    "ports/cmm2/mpconfigport.h": [("sub", "#define MICROPY_EMIT_THUMB                      (1)", "#define MICROPY_EMIT_THUMB                      (0)"),
                                                  ("sub", "#define MICROPY_EMIT_INLINE_THUMB               (1)", "#define MICROPY_EMIT_INLINE_THUMB               (0)"),
                                                  ("sub", "((void *)((uintptr_t)(p) | 1))", "(p)"),
                                                  ("sub", "#define MP_SSIZE_MAX                            (0x7fffffff)", "#define MP_SSIZE_MAX                            (0x7fffffffffffffffLL)")],
                    "ports/cmm2/main.c": [("sub", "(char *)cmm2_start->heap + cmm2_start->heap_size + CMM2_STACK_SIZE;\n    mp_cstack_init_with_top(stack_top, CMM2_STACK_SIZE);",
                                                  "(char *)__builtin_frame_address(0) + 64;\n    mp_cstack_init_with_top(stack_top, CMM2_STACK_SIZE * 3);")],
                    "py/compile.c": [("sub", "    if (attr == MP_QSTR_bytecode) {", "    if (attr == MP_QSTR_bytecode || attr == MP_QSTR_native) {")]},
    # a program's addresses are below 4 GB here, as on the CMM2
    # and a C program's cmm2_video has a 32-bit pointer
    "cc": {"fuzix/Applications/CC/cmm2/bcrun_svc.c": [("sub", "static void sv_video_mode(void) {", "static void sv_video_out(const cmm2_video *v, uint32_t *p)\n{\n\tp[0] = (uint32_t)(uintptr_t)v->fb;\n\tmemcpy(p + 1, &v->width, 20);\n}\nstatic void sv_video_mode(void) {"),
                                                       ("sub", "A = cmm2->video_mode(SI(0), SI(1), SP(2));", "cmm2_video v; A = cmm2->video_mode(SI(0), SI(1), &v); if (!A) sv_video_out(&v, SP(2));"),
                                                       ("sub", "A = cmm2->video_scaled(SI(0), SI(1), SI(2), SP(3));", "cmm2_video v; A = cmm2->video_scaled(SI(0), SI(1), SI(2), &v); if (!A) sv_video_out(&v, SP(3));")],
           "fuzix/Applications/mmb2c/mmb_runtime.c": [("sub", "#if defined(__GLIBC__)", "#if defined(__GLIBC__) && !CMM2_WINDOWS")],
           "fuzix/Applications/CC/bcrun.c": [("sub", "#if UINTPTR_MAX > 0xFFFFFFFFu\n/*\n *\tA VM address", "#if UINTPTR_MAX > 0xFFFFFFFFu && !defined(CMM2)\n/*\n *\tA VM address"),
                                               ("sub", "#if (defined(MM_PC3) || defined(CMM2)) && UINTPTR_MAX <= 0xFFFFFFFFu", "#if defined(MM_PC3) || defined(CMM2)")]},
    }
# a tree of its own in WSL, with what is needed of it; its make.py is tools/make_NAME.py
TREE = {"micropython": ("~/src/micropython", "py extmod shared drivers tools mpy-cross ports/cmm2 ports/rp2 lib/ulab lib/usqlite lib/mbedtls lib/mbedtls_errors lib/micropython-lib lib/littlefs lib/oofatfs lib/uzlib lib/re1.5 lib/libm lib/libm_dbl lib/crypto-algorithms")}
PLACE = {"radio": "../../PicoMite/PicoMite", "codecbench": "../../PicoMite/PicoMite"}                       # kept in the PicoMite's repository, for both
NEEDS = {"radio": ["codecbench", "curl", "vt100"], "ttf": ["browser"], "git": ["curl"], "plumb": ["quake"]}           # an app that builds with another's sources
MAKE = {"radio": ["cmm2", "tree=../.."], "nn": ["--cpu"], "plumb": ["cmm2"], "cc": ["cc", "bcrun", "mmbrun"]}                                  # make.py's arguments
OWN = {"sql": "sql.mod", "tts": "tts.mod", "ttf": "ttf.mod", "nn": "nn.mod", "git": "git.mod", "printer": "printer.app"}      # MMBasic's own modules: what the exe carries
