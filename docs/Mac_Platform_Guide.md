# Adding macOS to MMBasic for Windows and Linux

This document is for somebody who has an MMBasic for the Mac and wants it to become a platform of this repository, beside Windows, Linux on a PC and Linux on a Raspberry Pi. It is written so that an AI with the repository checked out can do the work from it, and so that a person can read it.

- It describes commit **bc662b4** (`bc662b4a87c4f313c06519dbed6e64f3823bbeec`, tag `v8.00.00RC2`) of `https://github.com/UKTailwind/MMBasic-for-Windows`. All names and line numbers are from there.
- **Since then 8.00.00RC3 has come** (tag `v8.00.00RC3`), with the Raspberry Pi's pins. Start from the newest `main`: the names here are still right, and the line numbers have moved a little. Two things are new among the touch points. `lin/os_pins.c` is the Pi's connector: on a PC without one `OsPins()` gives 0, and a Mac does the same. `OsSame(a, b)` in `os_file.c` tells whether two paths are the same file, for `COPY` and the file manager.
- What it says about Windows and Linux was read from that source, or tried with it.
- **Nothing in it was tried on a Mac.** What it says about macOS comes from the published documents and source listed in [section 18](#18-sources-for-what-is-said-about-macos), or is a proposal. Where the documents do not settle something, it says **TRY**, and what each result means.

## Contents

[Summary](#summary) ·
[1 Before you start](#1-before-you-start) ·
[2 How the program is made](#2-how-the-program-is-made) ·
[3 Addresses below 4 GB](#3-the-hardest-problem-addresses-below-4-gb) ·
[4 Folders](#4-folders-what-to-reuse-and-what-to-write) ·
[5 Touch points](#5-the-platform-touch-points) ·
[6 What a Mac has not](#6-what-linux-has-and-a-mac-has-not) ·
[7 Clock, faults, reset](#7-the-clock-the-faults-and-the-reset) ·
[8 The build](#8-the-build) ·
[9 Order of work](#9-the-order-of-work-with-a-test-for-each-step) ·
[10 Tests](#10-the-tests) ·
[11 Modules and apps](#11-built-in-modules-and-apps) ·
[12 Native arm64](#12-native-arm64) ·
[13 An existing Mac version](#13-bringing-over-an-existing-mac-version) ·
[14 Git and the pull request](#14-git-and-the-pull-request) ·
[15 Signing](#15-signing-and-notarising) ·
[16 About to change](#16-what-is-about-to-change-here) ·
[17 Not known](#17-what-is-not-known) ·
[18 Sources](#18-sources-for-what-is-said-about-macos) ·
[Appendix A](#appendix-a-macos_nonec) ·
[Appendix B](#appendix-b-two-probes)

## Summary

**What there is.** One source makes all versions. `core/` is the Colour Maximite 2's firmware, patched by a script. `win/` is the layer that makes a PC look like that board. Only a small part of the layer calls the operating system: `win/os*` on Windows, `lin/` on Linux (about 2,700 lines, 2 % of the whole). **A Mac version is a third such part, a build script, eleven changed lines in the shared files, and a few marked places in `lin/`.** The interpreter, the editor, the drawing and the file commands are not touched.

**What the Mac version has to be.** An operating system layer under this source, not another interpreter beside it. Your own version's Mac code can be used. Its copy of the interpreter cannot ([section 13](#13-bringing-over-an-existing-mac-version)).

**The hardest problem.** The source keeps memory addresses in 32-bit numbers, and much of the memory must be at fixed addresses between 0x08000000 and 0xE0100000. macOS does not let an ordinary arm64 program have anything below 4 GB. An x86_64 program may. So:

1. Make an **x86_64** version first. It runs on Intel Macs, and on Apple silicon through Rosetta. The source needs no change for it, and it proves the whole Mac layer. But Apple keeps Rosetta as a general tool only up to macOS 27, so this is a step and not the end.
2. Make **native arm64** a second pull request. [Section 12](#12-native-arm64) has a way that needs no permission of Apple's. Nobody has built it yet.

**The next hardest**, in this order: the reset, which puts about 10 MB of variables back as they were and is done on Linux with GNU's linker and `objcopy`, which a Mac has not; the 1 ms clock, the faults and the waits; the loadable apps, which are ELF files that are written to memory and then run.

**The order of work.**

| Step (section 9) | | You know it is right when |
|---|---|---|
| 0 | Build and test the Linux version, run the two probes, ask the owner the questions of section 1 | `275 files, 0 failed`; the probes say `0 wrong` and `right`; you have answers |
| 1 | The eleven lines; one function of `core/` moved for clang | with the eleven lines the Windows and Linux programs are the same bytes as before |
| 2 | Console only: no window, sound, network or modules | the conformance suite: 59 of 60 modules right, all but `ttf` |
| 3 to 8 | Running programs; window; keyboard and clipboard; sound and pads; serial ports; network | the test that section 9 names for each |
| 9 | The six built-in modules | `ttf` right too: 60 of 60 |
| 10 | What a user reads; then the pull request | the list in section 14 |
| later | Each its own pull request: native arm64; the loadable apps; a signed download | |

Step 2 is not a guess. On Linux a program was built from this commit with only the files that step 2 has, and [Appendix A](#appendix-a-macos_nonec) in place of all the rest. It passed 59 of the 60 modules.

## 1 Before you start

Open an issue on the repository before the work, and ask. These are the owner's to decide, and some of them decide what you write:

1. Is a first pull request with an x86_64 program only welcome, with arm64 to follow?
2. Which is the oldest macOS to support? (The simplest wait needs 14.4. The last macOS for Intel Macs is 26.)
3. May a few files in `lin/` get `#ifdef __APPLE__` places, or should `mac/` have copies of them? (Section 4 recommends the first.)
4. Which numbers should serial ports have, and which Option key is AltGr? (Section 9 has proposals.)
5. Who will test the Mac version at each release, and who signs the download?
6. May the modules' object files for the Mac be in the repository, as Linux's are in `lin/own-x86_64`?

This document promises nothing: whether and when a pull request is taken is the owner's decision.

**Licence.** Read `LICENSE`. In short: the copyright notices stay in the source and go with the program; the names of the copyright holders are not used to recommend it; the program is called MMBasic and shows the original copyright message on the console as it starts (you may add a line of your own); advertising names the developers in the words of condition 5. The start message comes from `core/`, so it is right by itself. The libraries in `core/` have licences of their own, gathered in `data/licences.txt` by `tools/licences.py`. If you add a library, add its licence there. Say in the pull request that your files may be distributed under `LICENSE`. Do not bring in code that you may not give away on those terms (GPL code, for one).

## 2 How the program is made

| Folder or file | What it is | May you change it? |
|---|---|---|
| `core/` | the CMM2's source at its commit 6db5846, written by `tools/import.py` with the changes in `tools/patches.py` | **never by hand**: the next import loses it |
| `Inc/` | headers for the apps, also written by `tools/import.py` | never by hand |
| `tools/patches.py` | what is changed in `core/`, edit by edit | yes: this is how `core/` is changed |
| `win/os*.c`, `win/os*.cpp`, `win/cpu.S` | what calls Windows | no |
| `win/os_pins.c` | empty pin functions, with nothing of Windows in them | no; a Mac compiles it as it is |
| `win/`, all else | the layer that all systems share | as little as possible: the eleven lines of section 5.4 |
| `win/sys/` | headers in place of a system's or a library's (`windows.h`, `winsock2.h`, `setjmp.h` ...) | no |
| `win/builtin.h`, `win/ownfiles.h` | written by the build, the same by `build.py` and `build_linux.py` | your build must write the same text |
| `lin/` | what calls Linux | small `__APPLE__` places (section 4) |
| `own/*.o`, `lin/own-x86_64/*.o` | the six built-in modules for Windows and Linux | no |
| `data/` | voices, fonts, certificates and licences that go into the program | no |
| `build.py`, `build_linux.py`, `win_sources.py` | the builds, and the list of `core/` files they share | use the list as it is |
| `tools/sdk/` | what the loadable apps are built with | later, for apps |
| `test/` | the tests | small corrections where one stops on a Mac |

### Who runs when

| | Thread | What it may do |
|---|---|---|
| **W** | the program's first thread. It has the window and everything of SDL | wait for events |
| **I** | the interpreter: all of `core/` runs here, on a stack at 0x21000000 | call the system, but never wait long |
| **T** | the tick: an "interrupt" each millisecond. On Linux it is a signal handler **in thread I**, with the interpreter stopped; on Windows a thread that stops thread I | very little. **No heap, no files, no `printf`, no lock that thread I may hold, no SDL, no Cocoa, no waiting** |
| | helpers: sound, serial ports, names, pings, the console | anything, but nothing of `core/` |

`WinTick()` in `win/hal.c` is what T runs: pins, timers, sound, the frame, keys and mouse, the console. `__disable_irq()` in the source only counts `WinPrimask` up; a tick that comes then sets `WinTickDue`, and `__enable_irq()` runs it (`win/cpu.h`).

Table column "Thread" in section 5 says who calls a function. Many mistakes in a new layer are a T function that waits or allocates, and they show as a rare hang.

### If `core/` has to change

`tools/import.py` needs the CMM2's source beside this repository. It is public, so you can run it:

```
git clone -b v8-dev https://github.com/UKTailwind/CMM2V1.5
git -C CMM2V1.5 checkout 6db5846
cd MMBasic-for-Windows
python3 tools/import.py
git status --short core        # nothing: core/ is made again as it was
```

(On a disk that tells capitals from small letters, `core/Inc/FileIO.h` comes back as `fileIO.h`. Leave that out of your commits.)

Then add an entry to `PATCHES` in `tools/patches.py` under the file's name, run the import again, and commit `tools/patches.py` and the changed file in `core/` together. The kinds of entry:

| Entry | Does |
|---|---|
| `("sub", old, new)` or `("sub", old, new, count)` | exact text, which must be there so many times (1 if not said) |
| `("re", pattern, new)` or with a count | a regular expression; count 0: any number but none |
| `("cut", "function", ...)` | takes functions out; the layer has its own |
| `("end", text)` | adds to the end |

The import stops, with the file and the edit, if an entry does not fit. A change that is right for the real CMM2 too belongs in that repository instead.

**One such change is needed.** `cmd_stepper()` in `core/Src/stepper.c` has a function inside it, `stepper_parse_gcode_command()` (lines 5210 to 5907). GCC allows that and clang does not. This entry puts it in front of `cmd_stepper()`. It was tried: both the Windows and the Linux version build with it.

```python
    # clang has no functions inside functions: this one comes out of cmd_stepper, and before it
    "Src/stepper.c": [("re", r"(?s)(void cmd_stepper\(void\)\n.*?)(    void stepper_parse_gcode_command\(char \*tp\)\n.*?\n    \}\n)", r"\2\n\1")],
```

GCC's own checks found no other such function, and no start value that holds a 32-bit address (clang would refuse that too).

## 3 The hardest problem: addresses below 4 GB

### What the source needs

- Pointers are kept in `uint32_t` everywhere in `core/`: an address goes into a 32-bit number in 293 places and comes back out of one in 526, not counting constants. The top half is lost on the way, so **every** address that `core/` sees must be below 4 GB: its variables, its constants, its functions, its heap and its stack.
- Much of it is at fixed addresses, those of the real chip:

| Address | Size | What | Notes |
|---|---|---|---|
| 0x08000000 | 2 MB | the flash | a file, `MAP_SHARED`, so that options and saved programs are kept |
| 0x10000000 | about 25 MB now | the program itself: code, constants, variables | linked there |
| 0x14000000 to 0x1F000000 | 176 MB | loadable modules (0x14000000) and apps (0x18000000) | kept free; code is run there |
| 0x1FF10000 | 64 KB | the chip's number and calibration | |
| 0x20000000 | 128 KB | DTCM | |
| 0x21000000 | 4 MB | the interpreter's stack | |
| 0x24000000 | 512 KB | AXI SRAM | |
| 0x30000000 | 320 KB | D2 RAM | |
| 0x38000000 | 512 KB | D3 RAM | |
| 0x38800000 | 64 KB | backup RAM | a file, as the flash |
| 0x40000000 | 256 KB | registers | fresh at each reset |
| 0x48000000 | 256 KB | registers | fresh at each reset |
| 0x50000000 | 48 MB and 64 KB | registers | fresh at each reset |
| 0x58000000 | 256 KB | registers | fresh at each reset |
| 0x5C000000 | 64 KB | registers | fresh at each reset |
| 0x60000000 | 128 MB | an app's heap and stack | |
| 0x68000000 to 0x80000000 | 384 MB | `OsAlloc()` | |
| 0x80000000 to 0xC2200000 | 1,058 MB | `OPTION MEMORY LARGE` | kept free, made usable when asked for |
| 0xD0000000 | 32 MB | SDRAM: the video pages | |
| 0xE0000000 | 1 MB | the processor's own registers | fresh at each reset |

`Map[]` in `lin/os.c` and the constants in `win/os.h` and `Inc/cmm2win.h` are where this is written. All start at a multiple of 64 KB, so 16 KB pages are no obstacle.

### What macOS allows

- **arm64.** The kernel does not start an arm64 program unless the lower 4 GB are an unusable "page zero", and the program must be position independent. Apple's engineers have said that a smaller page zero cannot be supported there.
- **x86_64.** A program may make its page zero small (`-pagezero_size 0x1000`), may be linked at a fixed address (`-no_pie`, `-image_base`), and may then map memory below 4 GB. Wine does this today. The linker warns that these options are deprecated.
- **Rosetta** runs x86_64 programs on Apple silicon. Apple says that it stays as a general tool through macOS 27, and after that only for some older games. macOS 26 is the last for Intel Macs.
- **An exception** became known in 2026: an entitlement, `com.apple.developer.cross-architecture-support`, lets an arm64 program map memory below 4 GB. What is known of it, from Apple's forum and from people who work on Wine ([section 18](#18-sources-for-what-is-said-about-macos)):
  - It needs macOS and Xcode 26.4 or later and a provisioning profile in an app bundle. Apple's engineer says that it is for paid teams only and not documented yet. There is a second one whose name ends in `-unmanaged`. A Wine developer says that it is for free accounts; Apple's engineer sees no way to get it. Look again when you begin: this is changing.
  - With it, memory at chosen addresses below 4 GB was had on real Macs, with Apple's sample and `-pagezero_size 0x4000`.
  - **Nobody reports that the program itself can lie there**, and one source says that it cannot. This source needs its variables, constants and functions there too, not only its heap.

### The ways, and a recommendation

| | Way | Source | Runs on | Against it |
|---|---|---|---|---|
| A | x86_64, small page zero | unchanged | Intel Macs; Apple silicon with Rosetta, up to macOS 27 | ends with Rosetta |
| B | arm64 with the entitlement | unchanged | Apple silicon | only a paid team can build a program that runs; new, undocumented; the program itself must lie low too, which nobody has reported (TRY first) |
| C | arm64 with a 4 GB "window" high up, and a build step that adds its base to each address | `core/` unchanged, a new build step | Apple silicon, for everybody | not built by anybody yet; apps need more work |
| D | a Linux program in a virtual machine or a container | unchanged | both | not a Mac version: no Mac window, files or serial ports |

**Recommended: A for the first pull request, then C for the second.** A needs nothing new and proves all the Mac code: clock, files, window, keyboard, sound, network. C then changes only the memory map, the build and the assembler. Take B only if somebody with a paid team accepts that no other person can build the program. [Section 12](#12-native-arm64) describes C.

### Try this first

On the first day, before anything else, build and run `probe_low.c` from [Appendix B](#appendix-b-two-probes):

```
clang -arch x86_64 -O2 probe_low.c -o probe_low -Wl,-no_pie,-segalign,0x1000,-pagezero_size,0x1000,-image_base,0x10000000,-no_huge,-no_fixup_chains,-segaddr,MMB_LOW,0x1000,-segaddr,MMB_HIGH,0x14000000
./probe_low
```

(Leave out `-no_huge` if the linker does not know it. It came with Xcode 15.3.)

| Result | What it means |
|---|---|
| `0 wrong`, and all three addresses in the first line but `malloc`'s below 4 GB | way A works: go on |
| the linker refuses the segments' order or size | link without the two segments; at the start of `main()` ask `mach_vm_region()` what is taken below 4 GB, and map the rest at once with `PROT_NONE`. The segments are there so that no library's memory comes to lie there first |
| killed at the start | look at the crash report's reason. Try `-pagezero_size,0x4000` with `-segalign,0x4000`, which is an arm64 Mac's page |
| one address fails | that one is taken: `vmmap` on the running program shows by what |
| `code:` fails | memory that was written may not be made runnable: no loadable apps without `MAP_JIT`; all else still works |

Run it on an Intel Mac and on Apple silicon if you can get at both. Write both results into the pull request.

## 4 Folders: what to reuse and what to write

**Recommended:** a new folder `mac/` and a new `build_mac.py` in the root. `lin/` stays where it is, and the Mac build compiles several of its files **in place**. Neither `build.py` nor `build_linux.py` is changed: `build.py` takes `win/*`, and `build_linux.py` takes `lin/*` and the files of `win/` whose names do not begin with `os`, so neither sees `mac/`.

| File | On a Mac |
|---|---|
| `win/*.c` without `win/os*` | shared, as on Linux |
| `win/os_pins.c` | as it is |
| `lin/sys/io.h`, `lin/libc.c`, `lin/icon64.argb`, `lin/mmbasic.png`, `lin/keys.h` | as they are |
| `lin/os_con.c`, `lin/os_run.c`, `lin/os_snd.c` | as they are, with `mac/compat.h` in front |
| `lin/os_file.c` | as it is but for `Mounts()` (`/Volumes`), `OsRename()` (`renameat2`), and the extended attributes' two more arguments |
| `lin/os_net.c` | as it is but for `Route()`, `Dns()`, the MAC address in `NetGetHere()`, the ping's header and `ScanThread()` |
| `lin/os_win.c` | as it is but for X11's part (`SDL_syswm.h`, `OddKey()`, `SDL_SYSWMEVENT`), and the `optimize` attribute on `MixRows()` |
| `lin/os_pad.c` | as it is but for `platform:Linux` in the text for an unknown pad: SDL's name for a Mac is `Mac OS X` |
| `lin/os.c` | **own**, `mac/os.c`: begin with a copy, and keep its order and names, so that later corrections can be carried over |
| `lin/cpu_x86_64.S`, `lin/x86_64.h` | **own**, `mac/cpu_x86_64.S`, `mac/x86_64.h`: the same code in the Mac's spelling (section 8) |
| `lin/os_com.c` | **own**, `mac/os_com.c`: the rings and threads as there, the port itself as macOS has it |
| `lin/os_keys.c` | **own**, `mac/os_keys.c`: the logic as there, the layout from macOS |
| `lin/os_clip.c` | **own**, `mac/os_clip.m`: only `OsXOpen()` (empty) and `OsClipPicture()`; the PNG writer can be taken over |
| `lin/os_pins.c`, `lin/os_menu.c`, `lin/old.c` | not used. `OsMenu()` returns 0, `OsPinsEnd()` does nothing |

`mac/compat.h` is put in front of the `lin/` files with `-include`. It defines `LIN_H`, so that `lin/lin.h` is passed over, and gives what that file gives, with the Mac's `PC()` and `SP()`. It also gives:

- `accept4()`, `pipe2()`, `SOCK_CLOEXEC` and `SOCK_NONBLOCK` by small functions with `fcntl()`;
- `MSG_NOSIGNAL` as 0, with `SO_NOSIGPIPE` set on each socket (the program ignores `SIGPIPE` in any case);
- `strchrnul()`, which macOS has only from 15.4;
- `st_atim` and `st_mtim` as `st_atimespec` and `st_mtimespec`; `ENOMEDIUM` as a number that never comes.

**Where a `lin/` file needs a different line**, put `#ifdef __APPLE__` there, in a small commit of its own that changes nothing for Linux. `__APPLE__` is never defined on Linux, so the Linux program stays the same byte for byte, and that can be checked (section 14).

**Other ways**, if the owner prefers them: copies of all files in `mac/` (simple now, but each later correction has to be made twice); or a third folder for what both share, such as `posix/` (cleaner, but it moves files that are being worked on, so it is better done later and by the owner).

## 5 The platform touch points

### 5.1 How to read the tables

These are all 168 functions in `win/os.h`, `win/os_net.h` and `lin/lin.h`, listed by a script from the headers and both versions. The threads are those of section 2. "As Linux" means that the code in `lin/` can be used with at most the changes of section 4.

Three rules hold for all:

- No handle or pointer of the system goes into `core/`. What the layer gives to `core/` is below 4 GB (`OsAlloc()`, or the program's own variables) or is copied.
- Paths are UTF-8, with `/`. `win/fat.c` makes them from MMBasic's names and its code page 437.
- Errors of files are `OSE_...`, of the network `NET_...`. `errno` does not leave the layer.

### 5.2 The functions

#### Memory, start, reset, messages

Windows: `win/os.c`. Linux: `lin/os.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsAlloc` | I, W | `size` bytes below 2 GB, rounded up to 64 KB, zeroed, readable and writable. `NULL` if there is no room | 152 | 181 | own: from a table of what is taken, because `MAP_FIXED` does not refuse (section 6) |
| `OsFree` | I | gives back a block of `OsAlloc`. `NULL` is allowed | 187 | 193 | own: put the reserve back, do not only unmap |
| `OsGuard` | I | 1: the first whole page at or above the address may not be touched; 0: it may | 361 | 265 | as Linux. It already takes the page size from the system, 4 KB or 16 KB |
| `OsLowClear` | I | clears the 128 KB that stand in for address 0, if there are any | 413 | 418 | as Linux |
| `OsLargeMemory` | I | `OPTION MEMORY LARGE`: makes three parts inside 0x80000000 to 0xC2200000 usable and zeroed, or with `na` 0 none. 1 or 0 | 110 | 151 | as Linux, with the reserve |
| `OsSettings` | I | the settings file, open for reading or writing, or `NULL` | 124 | 119 | as Linux; the folder is `~/Library/Application Support/MMBasic` |
| `OsResource` | any | a file that is inside the program: its address and size, or `NULL`. 1 the icon's pixels, 2 the PNG icon, 100 and up the files in `win/ownfiles.h` | 356 | 341 | as Linux, from `data.S` |
| `OsLibLoad` | I | loads an app or module at its own fixed place; `*at` its entry, `*base` and `*size` where it is. `NULL`, and a line in the log, if it cannot | 170 | 227 | return `NULL` at first (section 11) |
| `OsLibFree` | I | takes it out again | 186 | 264 | nothing at first |
| `OsReset` | I, T | the chip's reset. Does not return. In a handler: noted, and done as the handler ends | 265 | 361 | own (section 7) |
| `OsResetAsk` | W | the reset key was pressed | 278 | 372 | as Linux |
| `OsResetWaits` | W | 1 while a reset that was asked for has not happened | 279 | 373 | as Linux |
| `OsExit` | any | the end, with the terminal put right | 63 | 92 | as Linux |
| `OsFatal` | any | a message, in a window if there is one, and the end with code 3 | 57 | 84 | as Linux |
| `OsLog` | any, T | a line to the `-log` file. One `write()`, no stdio | 50 | 75 | as Linux |
| `OsOptionText` | any | the text after `-name`, `""` if there is none, `NULL` if the option was not given | 68 | 94 | as Linux, and leave out a `-psn_...` that an old Finder adds |
| `OsThrowTest` | I | a test of Windows' exceptions | 548 | 468 | empty, as on Linux |
| `OsMachine` | I | three numbers (k = 0 to 2) that stay the same on this computer | `os_net.c` 301 | 165 | own: `gethostuuid()` in place of `/etc/machine-id` |
| `OsDllStart` | - | Windows only | `os_dll.c` 9 | - | not needed |

#### Time, threads and waiting

Windows: `win/os.c`. Linux: `lin/os.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsMicros` | any, T | microseconds since the program started. Never goes back | 189 | 269 | `clock_gettime_nsec_np(CLOCK_UPTIME_RAW)` |
| `OsCounter` | any, T | a fast counter | `os_run.c` 114 | 276 | the same clock, in nanoseconds |
| `OsCounterRate` | any | how much it counts in a second | `os_run.c` 115 | 277 | 1,000,000,000 |
| `OsTimeUTC` | I, T | microseconds since 1970 | 195 | 274 | as Linux |
| `OsZoneOffset` | I, T | seconds to add for local time at that moment | 201 | 275 | as Linux |
| `OsSleepMs` | any but T | waits so long. The tick's signal must not cut it short | 213 | 278 | `mach_wait_until()` or `nanosleep()` in a loop: there is no `clock_nanosleep()` |
| `OsTickWait` | I | waits until the next tick has been done; at once if there was one since the last call | 211 | 294 | `nanosleep()` of 2 ms, which the signal ends |
| `OsYield` | I | lets another thread run | 214 | 285 | as Linux |
| `OsRandom` | any | `n` random bytes | 215 | 286 | `arc4random_buf()` |
| `OsKeyboardLanguage` | I | Windows' number for the keyboard's country, used at the first start: 0x409 US, 0x809 UK, 0x407 German, 0x40C French, 0x410 Italian, 0x40A Spanish, 0x813 Belgian | 209 | 309 | from the keyboard layout's name, or from the language |
| `OsThread` | lin/ | starts a thread that takes no signals but its own faults | - | 308 | as Linux |
| `OsThreadOf` | lin/ | the same, to be waited for | - | 300 | as Linux |
| `OsWaitFor` | lin/ | waits until `*n` is no longer `was`, at most `ms` (-1: for ever). 0: not in time | - | 288 | `os_sync_wait_on_address_with_timeout()` (macOS 14.4), or a pipe |
| `OsWake` | lin/, T | adds 1 to `*n` and wakes who waits. Is called in a handler | - | 292 | `os_sync_wake_by_address_all()`, or `write()` to a pipe |
| `OsTickWake` | lin/ | ends an `OsTickWait` early | 212 | 299 | may be empty: the next tick ends the wait |

#### Console port and terminal

Windows: `win/os_con.c`. Linux: `lin/os_con.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsConsoleStart` | W | starts the console: `-port n` on 127.0.0.1 only, `-console` on the terminal in raw mode | 90 | 97 | as Linux |
| `OsConsoleGet` | T | a byte, or -1 | 27 | 32 | as Linux |
| `OsConsoleBusy` | I | 1 while something printed has not gone out | 46 | 53 | as Linux |
| `OsConsolePut` | T | sends a byte. With no room it is lost, never waited for | 37 | 45 | as Linux |
| `OsConsoleRestore` | any | the terminal as it was | - | 96 | as Linux |
| `OsConsoleFlush` | T | what was put goes out now. Declared in `win/hal.c` 187, not in `win/os.h` | 44 | 52 | as Linux |
| `OsConsoleHas` | T | 1 if this byte is waiting (the break key); what comes before it is dropped. Declared in `win/hal.c` 188 | 33 | 40 | as Linux |

#### Window and picture

Windows: `win/os_win.cpp`. Linux: `lin/os_win.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsWindowOpen` | W | opens the window, before MMBasic starts. If it cannot, `OsWindowThere()` stays 0 | 735 | 609 | as Linux (SDL) |
| `OsWindowRun` | W | the window's loop. Does not return. Calls `OsTitleTick()` each second | 767 | 633 | as Linux |
| `OsWindowThere` | T, I | 1 if there is a window | 336 | 341 | as Linux |
| `OsFrameBegin` | T | 1: copy `bytes` bytes to `f->raw` and call `OsFrameEnd()`. 0: the last one is still being made, or there is no window. Never waits | 28 | 39 | as Linux |
| `OsFrameEnd` | T | the frame is there: size, kind (`OSK_...`) and colour table are in `f` | 35 | 50 | as Linux |
| `OsWindowPicture` | T, I | the picture's size in square pixels has changed | 333 | 338 | as Linux |
| `OsWindowFull` | I | full screen on or off | 334 | 339 | as Linux |
| `OsWindowIsFull` | I | is it full screen | 335 | 340 | as Linux |
| `OsWindowActive` | T, I | 1 if the window has the keyboard, or if there is no window | 341 | 342 | as Linux |
| `OsWindowPointer` | T | shows or hides the mouse's pointer over the picture | 342 | 343 | as Linux |
| `OsWindowTitle` | W | the title, UTF-8 | 343 | 344 | as Linux |
| `OsWindowMessage` | any | a message in a small window | - | 345 | with SDL only from the main thread, or while the main thread runs its loop |
| `OsPointerTo` | I | moves the pointer to pixel x, y of a picture w by h | 340 | 337 | as Linux |
| `OsPointerBy` | I | moves it by so many pixels | 339 | 336 | as Linux |
| `OsMouseHint` | W | what the title says about the mouse, or `NULL` | 556 | 453 | as Linux |

#### Keyboard, mouse, paste, clipboard

Windows: `win/os_win.cpp`. Linux: `lin/os_win.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsInputGet` | T | the next event, or 0. `OSI_KEYS`: the keys held, as USB usage numbers, six at most, with the modifiers in USB's order and the locks. `OSI_MOUSE`: x and y from 0 to 1 across the picture, wheel, buttons. `OSI_BREAK`, `OSI_PASTE` | 357 | 353 | as Linux, with a decision on Cmd |
| `OsKeyLetter` | T | which letter a key gives on this computer's layout: how many (0 to 2) are in `two[]`, as Unicode, 0xFFFD for one that MMBasic has not; -1 if the key is no letter key. Keeps dead keys from one call to the next | 513 | `os_keys.c` 97 | own: the table from `UCKeyTranslate()`, made in thread W; the rest of `lin/os_keys.c` as it is |
| `OsPasteGet` | T | the next letter of a paste, or -1 | 401 | 400 | as Linux |
| `OsPasting` | T | what kind of paste goes on (`PASTE_...`), or -1 | 410 | 409 | as Linux |
| `OsPasteStop` | T, I | ends it | 411 | 410 | as Linux |
| `OsClipSeq` | I | a number that changes with what is on the clipboard, 0 without a window | 456 | 395 | as Linux |
| `OsClipPut` | I | puts text there, returns the new number. May wait for thread W, 3 s at most | 457 | 396 | as Linux |
| `OsClipGet` | I | the text there and its length, or `NULL`. It stays until the next call | 458 | 397 | as Linux |

#### Sound

Windows: `win/os_snd.cpp`. Linux: `lin/os_snd.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsSoundOpen` | W | opens the device in a thread of its own. 44,100 frames a second, 16 bits, stereo, one `uint32_t` a frame | 93 | 56 | as Linux (SDL) |
| `OsSoundKeepOpen` | W | gets ready for `-wav` | 117 | 83 | as Linux |
| `OsSoundQueued` | T | how many frames wait to be played. With no device, or `-mute`, the clock takes them at the same speed | 24 | 18 | as Linux |
| `OsSoundPut` | T | adds `n` frames | 35 | 29 | as Linux |
| `OsSoundKeep` | T | keeps them for the `-wav` file | 114 | 80 | as Linux |

#### Gamepads

Windows: `win/os_pad.cpp`. Linux: `lin/os_pad.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsPadGet` | T | the next event or 0: a pad came, went, or a report of 20 bytes as an Xbox 360 pad sends it (045E:028E). Four pads, numbers 1 to 4 | 26 | 10 | as Linux (SDL) |
| `OsPadSend` | I | a raw report to a pad, 1 if sent | 119 | 63 | 0, as Linux |
| `OsPadRumble` | I | the two motors, 0 to 255, 0 to end | 127 | 64 | as Linux |
| `OsPadStart` | - | Windows only | 131 | - | not needed |
| `OsPadChange` | - | Windows only | 99 | - | not needed |
| `OsPadInput` | - | Windows only | 100 | - | not needed |

#### Serial ports

Windows: `win/os_com.c`. Linux: `lin/os_com.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsComThere` | I | 1 if `COMn` is there now | 25 | 63 | own: `/dev/cu.*` |
| `OsComName` | I | the k-th port: `"COM21"` and a text such as `"/dev/ttyACM0  Pico"`. 0 at the end | `os_run.c` 96 | 74 | own; the device's name from IOKit, or only the path |
| `OsComOpen` | I | opens it. `parity` 0 none, 1 odd, 2 even; `stop` 1 or 2; any speed. Returns `OSCOM_OK`, `_NONE`, `_BUSY`, `_REFUSED` (settings not taken), `_DENIED`. DTR and RTS on. Opening an open one closes it first | 94 | 149 | own: `termios`, `IOSSIOSPEED` |
| `OsComClose` | I | closes it, and does not wait for what is still to be sent | 83 | 137 | own |
| `OsComOpened` | I | 1 if it is open | 124 | 175 | as Linux |
| `OsComAlive` | I | 1 if it is open and has not been unplugged | 125 | 176 | as Linux |
| `OsComRead` | I | takes up to `max` bytes, does not wait | 126 | 177 | as Linux |
| `OsComWrite` | I | how many bytes were taken, does not wait | 137 | 188 | as Linux |
| `OsComWaiting` | I | bytes still to be sent. 0 only when the last one is on the wire | 136 | 187 | as Linux, with `tcdrain()` |
| `OsComBreak` | I | the break condition on or off | 148 | 199 | `TIOCSBRK`, `TIOCCBRK` |

#### Files, folders and drives

Windows: `win/os_file.c`. Linux: `lin/os_file.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsFileOpen` | I | a handle, or -1 and `*err`. `mode` is `OSF_...`. Names without regard to capitals. Never a folder; a read-only file not for writing | 30 | 81 | as Linux |
| `OsFileClose` | I | what its name says | 46 | 96 | as Linux |
| `OsFileRead` | I | `n` bytes from place `at`. How many were read (fewer at the end), or -1 | 47 | 97 | as Linux |
| `OsFileWrite` | I | the same for writing | 51 | 102 | as Linux |
| `OsFileSeek` | I | sets the place that `OsFileTruncate` uses; the place or -1 | 52 | 107 | as Linux |
| `OsFileSize` | I | bytes, or -1 | 53 | 108 | as Linux |
| `OsFileTruncate` | I | cuts the file at the place that was set. 0 or `OSE_...` | 54 | 109 | as Linux |
| `OsFileFlush` | I | what was written is on the disk | 55 | 110 | `fsync()`, or `fcntl(F_FULLFSYNC)`, which Apple has for "really on the disk" |
| `OsFileStat` | I | name as the disk has it, size, attributes, local date and time. 0 or `OSE_...` | 70 | 121 | as Linux |
| `OsDirOpen` | I | a folder's list, or `NULL` and `*err`. Read at once, in the order of the names, without `.` and `..` | 83 | 134 | as Linux |
| `OsDirNext` | I | the next entry, 0 at the end | 111 | 153 | as Linux |
| `OsDirClose` | I | what its name says | 82 | 132 | as Linux |
| `OsMkdir` | I | 0 or `OSE_...`; `OSE_EXISTS` if it is there | 118 | 164 | as Linux |
| `OsRemove` | I | a file, or an empty folder. Refuses a read-only one | 119 | 165 | as Linux |
| `OsRename` | I | never over another file; to another disk by a copy; only the capitals may change | 124 | 186 | `renamex_np(..., RENAME_EXCL)` in place of `renameat2` |
| `OsChmod` | I | 1 read-only, 2 hidden, 4 system, 32 archive. `mask` says which to change | 125 | 204 | as Linux; `getxattr()` and its like have two more arguments |
| `OsUtime` | I | sets the file's local date and time | 132 | 216 | as Linux |
| `OsDriveThere` | I | 1 if drive `letter` is there | 165 | 288 | as Linux |
| `OsDiskFree` | I | bytes free and in all | 142 | 223 | as Linux |
| `OsHomeDir` | I, W | the folder that is drive A: (`-home`, or `Documents/MMBasic`), made if need be | 148 | 246 | as Linux |
| `OsDriveRoot` | I | the folder behind a letter: `""` for C:, `NULL` if there is no such drive | - | 282 | as Linux, with `/Volumes` |
| `OsRealName` | I | a name as the disk has it, -1 if its folder is not there | - | 67 | as Linux |
| `OsDriveOf` | I | which drive a path is on, and the rest of it | - | 289 | as Linux |

#### Other programs, environment, start file

Windows: `win/os_run.c`. Linux: `lin/os_run.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsRunStart` | I | runs a command by `/bin/sh -c` in `folder`. `capture` 0: nothing of it is read; 1: what it prints; 2: its errors too. `NULL` if it cannot | 11 | 20 | as Linux |
| `OsRunRead` | I | bytes it printed, 0 none yet, -1 it has ended | 32 | 47 | as Linux |
| `OsRunEnd` | I | its exit code. `stop`: kill it and all that it started | 42 | 62 | as Linux |
| `OsEnv` | I | an environment variable. 1 or 0 | 106 | 71 | as Linux |
| `OsStartFile` | I | the program named on the command line, its whole path, and what follows it; `NULL`: none | 118 | 80 | as Linux; a new option that takes a value goes into its list `valued` |

#### Pins, I2C, SPI

Windows: `win/os_pins.c`. Linux: `lin/os_pins.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `OsPins` | I | 0: there are no pins. Nothing below is called then | 4 | 40 | `win/os_pins.c` as it is |
| `OsPinSet` | I | a line's direction and pull | 5 | 140 | `win/os_pins.c` as it is |
| `OsPinPut` | I | sets a line | 6 | 145 | `win/os_pins.c` as it is |
| `OsPinGet` | I | reads it | 7 | 146 | `win/os_pins.c` as it is |
| `OsPinLevel` | I | as last seen to change | 8 | 147 | `win/os_pins.c` as it is |
| `OsPinEdge` | I | the next change (thread T) | 9 | 181 | `win/os_pins.c` as it is |
| `OsPwmCan` | I | can it make this period | 10 | 280 | `win/os_pins.c` as it is |
| `OsPwm` | I | makes it | 11 | 289 | `win/os_pins.c` as it is |
| `OsPulses` | I | a row of short pulses | 12 | 297 | `win/os_pins.c` as it is |
| `OsI2cOpen` | I | I2C | 13 | 345 | `win/os_pins.c` as it is |
| `OsI2cClose` | I | what its name says | 14 | 346 | `win/os_pins.c` as it is |
| `OsI2cXfer` | I | what its name says | 15 | 347 | `win/os_pins.c` as it is |
| `OsSpiOpen` | I | SPI | 16 | 377 | `win/os_pins.c` as it is |
| `OsSpiClose` | I | what its name says | 17 | 384 | `win/os_pins.c` as it is |
| `OsSpiXfer` | I | what its name says | 18 | 389 | `win/os_pins.c` as it is |
| `OsTemperature` | I | the computer's temperature, 0: not known | 19 | 397 | `win/os_pins.c` as it is |
| `OsPinsEnd` | any | every pin an input again, as MMBasic ends. `lin/os.c` calls it | - | 398 | an empty one in `mac/` |
| `OsPinSerial` | I | the Pi's own serial port, for `lin/os_com.c` | - | 58 | not needed |

#### Network, ping, names, Wi-Fi

Windows: `win/os_net.c`. Linux: `lin/os_net.c`. The numbers are lines; another file is named.

| Function | Thread | What it must do | Windows | Linux | On a Mac |
|---|---|---|---|---|---|
| `NetInit` | W | once, at the start | 51 | 73 | as Linux |
| `NetReset` | I | a reset: all that is under way is forgotten, its late answers too | 292 | 275 | as Linux |
| `NetTcpConnect` | I | begins to connect. A socket, or `NET_NONE` and `*err` | 74 | 89 | as Linux |
| `NetTcpState` | I | 1 connected, 0 not yet, `NET_LOST`, `NET_TIMEOUT` | 81 | 95 | as Linux |
| `NetTcpListen` | I | listens on all addresses. `*err` is `NET_INUSE`, `NET_DENIED` or `NET_FAIL` | 89 | 102 | as Linux; ports below 1024 to be tried |
| `NetTcpAccept` | I | the next caller, or `NET_NONE` | 97 | 109 | as Linux; no `accept4()` |
| `NetSend` | I | bytes taken (0: none now), or `NET_LOST` | 105 | 116 | as Linux; `SO_NOSIGPIPE` in place of `MSG_NOSIGNAL` |
| `NetRecv` | I | bytes, 0 the other end has closed, `NET_WAIT`, `NET_LOST` | 109 | 117 | as Linux |
| `NetEnd` | I | nothing more will be sent | 113 | 118 | as Linux |
| `NetClose` | I | closes; `reset` 1: at once, with a reset | 114 | 119 | as Linux |
| `NetUdp` | I | a UDP socket on a port (0: any) | 125 | 127 | as Linux |
| `NetPort` | I | the port a socket has | 119 | 124 | as Linux |
| `NetSendTo` | I | sends one packet; bytes or an error | 135 | 134 | as Linux |
| `NetRecvFrom` | I | one packet, or `NET_WAIT` | 139 | 138 | as Linux |
| `NetName` | I | begins to look up a name, in a thread. Its number 0 to 7, or -1 | 162 | 160 | as Linux |
| `NetNameDone` | I | 0 not yet, 1 found, -1 not found | 171 | 169 | as Linux |
| `NetPing` | I | begins a ping, in a thread. Its number, or -1 | 196 | 206 | the same kind of socket; the answer's form to be tried |
| `NetPingDone` | I | 0 not yet, bytes, -1 no answer | 206 | 216 | as Linux |
| `NetGetHere` | I | this computer's address, mask, gateway, name server and MAC | 48 | 72 | `getifaddrs()` with `AF_LINK`; the gateway from `SystemConfiguration` |
| `NetScan` | I | begins to look for Wi-Fi networks. -1: no Wi-Fi | 265 | 256 | `CoreWLAN`, in a thread; -1 at first |
| `NetScanGet` | I | 1 a network, 0 none yet, -1 no more, -2 the system refuses, -3 the Wi-Fi is off. `sec`: 1 any password, 2 WPA, 4 WPA2 or WPA3; `rssi` in dBm | 282 | 266 | the same |
| `NetRandom` | I | a random number | 290 | 274 | as Linux |

#### What the shared files give to the layer

Do not write these; call them. They are in the headers, or are declared where `lin/os.c` uses them.

| Function | Where | For |
|---|---|---|
| `WinMain2()` | `win/hal.c` 363 | the firmware's `main()`; run it on the interpreter's stack |
| `WinTick(ms)` | `win/hal.c` 323 | a tick, so many milliseconds after the last |
| `WinResetState()`, `WinRegisters()` | `win/hal.c` 364, 377 | the layer's own state, and the registers, as a reset leaves them |
| `WinResetWhy()` | `win/hal.c` 337 | says that the reset key was the reason |
| `WinCrash(pc, lr, addr)` | `win/hal.c` 338 | after a fault: starts MMBasic again with a message |
| `WinAppRuns(sp, isr)`, `WinAppGuard()` | `win/app.c` 30, 31 | is an app running; the page under its stack |
| `WinCSubFault()`, `WinCSubFaulted()` | `win/csub.c` | a fault in a CSUB becomes a BASIC error |
| `WinPinEdges()` | `win/pins.c` 153 | pins: a Mac never calls it |
| `WinTimerOn()` | `win/hal.c` 84 | used by `win/sound.c` |
| `WinMouseIs()` | `win/input.c` 83 | where the program's pointer is |
| `OsTitleTick()`, `OsCloseQuestion()` | `win/input.c` 124, 123 | each second from thread W; what to ask before the window closes |
| `WinSettingText()`, `WinSettingTextPut()` | `win/winlim.c` 48, 54 | small settings kept by name, such as the window's place |
| `WinToUtf8()`, `WinFromUtf8()`, `WinFromUtf8N()` | `win/fat.c` 51 to 53 | code page 437 to UTF-8 and back |
| `WinPasteTo` | `win/input.c` 41 | a variable: who takes the keys now (`PASTE_...`) |

### 5.3 Names that are in no header

The linker asks for these too. They come from `lin/cpu_x86_64.S`, `lin/os.c`, `lin/libc.c`, `win/stubs.S` and the linker's script.

| Name | What it is | On a Mac |
|---|---|---|
| `WinSetjmp`, `WinLongjmp` | the source's own `setjmp`, with the stack's limit | the same code |
| `ThreadSwap` | from one BASIC thread's stack to another's. `WinStackMake()` in `win/hal.c` lays out the first frame: keep both alike | the same code |
| `WinCallAny` | calls a function with 12 whole numbers and 8 floats, for CSUBs | x86_64: the same. arm64: section 12 |
| `WinCall2On`, `WinRunOn`, `LoaderModCall` | run a function on another stack | the same code |
| `WinStackLimit` | the lowest address of the stack in use | the same |
| `_ebss`, `_estack` | 0x21000000 and 0x21400000 as symbols | `.set`, or labels in a zero-filled segment (section 8) |
| `WinPrimask`, `WinBasepri`, `WinInISR`, `WinTickDue` | variables of `lin/os.c` | the same |
| `WinTickNow()` | sends thread I its tick's signal | `pthread_kill()` |
| `WinIsConst(p)` | is this inside the program and read-only? For error messages | from the image's segments |
| `OsMicrosOf()` | for `lin/os_pins.c` only | not needed |
| `strupr`, `host_snprintf` | `lin/libc.c` | the same |
| `OwnData` | the table of built-in files, in the build's `data.S` | the same table |
| `head_git`, `m_git_text` and so on, for six modules | the built-in modules, named by `win/builtin.h` | empty at first (Appendix A) |
| about 200 names in `win/stubs.S` | functions of the chip that do nothing: all are one "return 0" | the same, each with a `_` in front |
| `_enet`, `_sinetdata` and five more in `win/stubs.S`; `_sd2bss`, `_ed2bss` | ends of the firmware's sections, all empty or cleared at the start | labels; `_sd2bss` and `_ed2bss` at one address |

Your build should print the undefined names with the files that want them, as `link()` in `build_linux.py` does. That list is the work that is left.

### 5.4 Tests for the system in shared C files

Eleven lines in seven shared files ask for `__linux__` and mean "not Windows". A Mac wants the same answer in all of them.

| Line | What it chooses |
|---|---|
| `win/app.c` 85 | an app is an ELF file with the machine's number, and the texts for a wrong one |
| `win/cpu.h` 29 | a tick that came while interrupts were off runs as they go on again |
| `win/csub.c` 21, 288 | whole numbers and floats have registers of their own in a call; where the stack's limit is |
| `win/fat.c` 124, 132, 143 | drives C: and D: to Y: by `OsDriveRoot()`; a file's own name whatever its capitals |
| `win/hal.c` 296, 300 | the first frame of a BASIC thread's stack, x86_64 and arm64 |
| `win/os.h` 169 | declares `OsDriveRoot()`, `OsRealName()`, `OsDriveOf()` and the code page's functions |
| `win/pre.h` 31 | `WinStackLimit` is a variable |

Make them `defined(__linux__) || defined(__APPLE__)`. This does it, with a Mac's `sed` or Linux's:

```
sed -i.bak -E -e 's/^#ifdef __linux__/#if defined(__linux__) || defined(__APPLE__)/' \
  -e 's/^#if defined\(__linux__\) && /#if (defined(__linux__) || defined(__APPLE__)) \&\& /' \
  -e 's/^#elif defined\(__linux__\)/#elif defined(__linux__) || defined(__APPLE__)/' \
  win/app.c win/cpu.h win/csub.c win/fat.c win/hal.c win/os.h win/pre.h
rm win/*.bak
git diff --stat        # 7 files changed, 11 insertions(+), 11 deletions(-)
```

It was tried: the Windows and the Linux program come out the same, byte for byte, without their debug lines.

**Do not define `__linux__` on a Mac** to save this. Libraries in `core/` ask for it too: `core/Inc/dr_flac.h`, for one, then wants `<endian.h>`.

Tests that need no change: those for `__x86_64__` and `__aarch64__` in `win/arm.c`, `win/cpu.h`, `win/csub.c`, `win/pre.h`, `win/stubs.S` (Apple's clang defines both names), and the libraries' own for `__APPLE__`. `tools/sdk/crt0.c` and `tools/sdk/libc.c` ask for `__ELF__`, and `tools/sdk/libc.c` 669 for `__linux__`: they matter only for modules and apps.

### 5.5 Texts that name the system

`shared()` in `build_linux.py` turns the word `Windows` into `Linux` inside the strings of the shared files, between the preprocessor and the compiler. Let yours make it `macOS`. Look at these by eye, as they need more than a word:

- `win/app.c` 91 to 110: which system an app is for. 95 names Linux itself.
- `win/com.c` 16 and `win/pins.c` 362: a Raspberry Pi's, never seen on a Mac.
- `win/hal.c` 352: names the folder `%LOCALAPPDATA%\MMBasic`. Linux has this wrong too in bc662b4; its correction comes (section 16), and yours needs the Mac's folder there.
- `win/lwip.c` 365: where the system refuses a Wi-Fi scan; on a Mac that is Privacy & Security, Location Services.

`MM.INFO(PLATFORM)` and the first line at the start come from such strings, so they follow by themselves. Programs may look at them: ask the owner whether the name should be `macOS`.

### 5.6 Scripts

In Python the question is always `os.name == "nt"`, so a Mac goes Linux's way. That is right nearly everywhere: `tools/job.py`, `tools/conport.py`, `test/ct.py`, `test/keep.py`, `test/edit.py`, `test/gold.py`, `test/net.py`. To be changed or known:

| File | What a Mac meets |
|---|---|
| `tools/sdk/build.py` 70, `tools/sdk/arm.py` 246 | a header whose path begins with `/usr/` is the system's. On a Mac it is in the SDK's folder |
| `tools/apps.py`, `tools/sdk/build.py` | need `rsync`, GNU `ld`, `objcopy`, `nm`, `readelf`: for modules and apps |
| `test/csub.py`, `test/arm.py` | need `arm-none-eabi-gcc`, and `qemu-arm`, which runs only on Linux |
| `test/xwin.py`, `test/oddkeys.py`, `test/xclip.c`, `tools/xshot.py` | X11's |
| `test/window.py`, `test/mouse.py`, `test/paste.py`, `tools/shot.py` | Windows' |
| `b.sh`, `bl.sh`, `al.sh`, `lt.sh`, `xs.sh`, `build.cmd` | for Windows with WSL. Do not use them; section 10 says what to set instead |

## 6 What Linux has and a Mac has not

Each line was looked up in the Linux files. What is not in the table does not matter: `epoll` and `timerfd` are not used, 16 KB pages are already allowed for, `SIGPIPE` is ignored, and `fopen()` with `e` in its mode is known to macOS.

| In the Linux version | Where | On a Mac |
|---|---|---|
| `personality()` and starting itself again, so that libraries do not lie at random places | `lin/os.c` `main()` | nothing like it. The two empty segments of `probe_low.c` keep the addresses |
| `MAP_FIXED_NOREPLACE` | `Place()` in `lin/os.c` | there is only `MAP_FIXED`, which takes away what is there. Keep a table of your own of what is given out, and use `MAP_FIXED` only inside the kept range. Give back with `mmap(PROT_NONE, MAP_FIXED)`, never with `munmap()` |
| `madvise(MADV_DONTNEED)` makes pages zero | `ResetNow()` | it does not promise that. Map the registers' ranges afresh with `MAP_FIXED` |
| `timer_create()` with `SIGEV_THREAD_ID` | `Interpreter()` | a thread of your own that waits and then calls `pthread_kill()` (section 7) |
| `tgkill()`, `gettid()` | `WinTickNow()`, `Fault()` | `pthread_kill()`; compare `pthread_self()` |
| `futex` | `OsWaitFor()`, `OsWake()` | `os_sync_wait_on_address_with_timeout()` and `os_sync_wake_by_address_all()`, from macOS 14.4. For older ones a pipe: `write()` may be called in a handler |
| `clock_nanosleep()` | `OsSleepMs()` | `mach_wait_until()`, which takes a moment, not a length |
| `getrandom()` | `OsRandom()` | `arc4random_buf()` |
| `process_vm_readv()`, to look at memory that may not be there | `Peek()` | `mach_vm_read_overwrite()` on `mach_task_self()` |
| `dl_iterate_phdr()` | `Parts()`, for `WinIsConst()` and `IsCode()` | walk the load commands of `_dyld_get_image_header(0)` |
| `/proc/self/exe` | `main()` | `_NSGetExecutablePath()`, if it is needed at all |
| `/etc/machine-id` | `MachineHash()` | `gethostuuid()` |
| `sem_init()` | `main()`, for `Ender()` | not there for unnamed semaphores. A pipe or a dispatch semaphore |
| `eventfd()` | `lin/os_com.c` | a pipe |
| `poll()` on a serial port | `lin/os_com.c` | Apple's manual says that `poll()` does not work with devices. Use `select()` |
| `termios2`, `BOTHER`: any speed | `lin/os_com.c` | `tcsetattr()` with a usual speed, then `ioctl(IOSSIOSPEED)` for the real one |
| `TCSBRK` with 1 | `lin/os_com.c` | `tcdrain()` |
| `/sys/class/tty` | `OsComThere()`, `OsComName()` | the names in `/dev`, or IOKit |
| `renameat2()` | `OsRename()` | `renamex_np()` with `RENAME_EXCL` |
| `/media`, `/run/media` | `Mounts()` | `/Volumes`. The start disk is there as a symbolic link: leave links out |
| `/proc/net/route` | `Route()` | the routing `sysctl`, or `SystemConfiguration` |
| `/run/systemd/resolve/resolv.conf` | `Dns()` | `/etc/resolv.conf`, or `SystemConfiguration` |
| `AF_PACKET` | `NetGetHere()` | `AF_LINK` and `struct sockaddr_dl` |
| `nmcli` | `ScanThread()` | `CoreWLAN` |
| X11 and `libxkbcommon` | `lin/os_keys.c`, `lin/os_clip.c` | `UCKeyTranslate()`, `NSPasteboard` |
| `.desktop` file, `-install` | `lin/os_menu.c` | not needed: an app bundle |
| `~/.local/share/mmbasic` | `KeepPath()` | `~/Library/Application Support/MMBasic` |
| names with capitals or without | `Real()` in `lin/os_file.c` | a usual Mac disk does not tell them apart, but some do. Keep `Real()`. `readdir()` may give letters with accents in two parts: MMBasic's code page has them in one (TRY with `é`) |

**On arm64 only:** memory cannot be writable and runnable at once, except with `MAP_JIT`. `LowMemory()` in `lin/aarch64.h` uses such a page, for apps that read address 0. Leave it out until the apps come.

## 7 The clock, the faults and the reset

These three are the heart of `mac/os.c`. `probe_tick.c` in [Appendix B](#appendix-b-two-probes) has the first two in 70 lines, written for Linux and for a Mac. Run it on the first day too:

```
clang -arch x86_64 -O2 probe_tick.c -o probe_tick && ./probe_tick
```

On Linux it says:

```
fault: signal 11 (SIGSEGV is 11, SIGBUS 7), address right, code 2
5 s of work: 4999 ticks of 5000, the latest 0.444 ms late, 0 more than 1 ms, 0 more than 5 ms
going on elsewhere, on another stack: right
```

| On a Mac | Means |
|---|---|
| the signal is `SIGBUS` | expected: a page that may not be touched gives `SIGBUS` there and `SIGSEGV` only where nothing is mapped. `Fault()` asks `sig == SIGSEGV` in two places: let it take both |
| many ticks late by more than 1 ms | give the clock's thread `THREAD_TIME_CONSTRAINT_POLICY`, as Apple's TN2169 describes |
| it stops before "going on elsewhere" | a handler may not change where the thread goes on. Then follow Windows' way, `win/os.c`: a second thread stops the interpreter's with `thread_suspend()`, changes its registers with `thread_set_state()`, and runs the handlers itself |

### The clock

- A thread of its own waits with `mach_wait_until()` for each whole millisecond and then sends thread I `SIGUSR1`. Count from the last planned moment, not from now, so that no time is lost.
- All other threads block that signal. `OsThreadOf()` does it on Linux.
- The handler runs on a stack of its own (`sigaltstack()`, 1 MB from `OsAlloc()`), with `SA_ONSTACK` and `SA_RESTART`. Keep `OnTick()` as it is: it makes up for ticks that were late, at most 200 ms at once.
- When the window is hidden macOS slows a program's timers (App Nap). Call `NSProcessInfo`'s `beginActivityWithOptions:reason:` at the start, or a program that plays music stops as soon as the window is covered.

### A fault

`Fault()` in `lin/os.c` does these in order. Keep the order.

1. An app's use of address 0 (leave out at first).
2. The page under a stack: "a stack is full".
3. A whole number divided by zero: an Intel processor stops, and `Divide()` gives the ARM's answer. Under Rosetta too (TRY: `PRINT 1\0` must be a BASIC error, and apps that divide by zero go on).
4. A wild address in a CSUB: a BASIC error.
5. All else: registers and calls go to the log, and MMBasic starts again and says so.

The handler never jumps out. It changes the program counter and the stack pointer in the `ucontext` and returns. On a Mac these are `uc_mcontext->__ss.__rip` and `.__rsp`, or `.__pc` and `.__sp`. Whether it was a write: `uc_mcontext->__es.__err` bit 1 on x86_64, `__es.__esr` bit 6 on arm64. Include `<sys/ucontext.h>` or `<signal.h>`: `<ucontext.h>` stops with an error there.

### The reset

`CPU RESTART`, `OPTION RESET` and the reset key start the firmware again **in the same process**. `ResetNow()`:

1. goes to a spare stack;
2. calls `WinResetState()`;
3. puts the firmware's variables back: those with a start value from a copy made in `CoreSections()`, all others to 0;
4. makes the registers' memory fresh, and calls `WinRegisters()`;
5. starts `WinMain2()` on the interpreter's stack.

For step 3 the variables of `core/` must lie together and apart from those of `win/`, `mac/` and the libraries, which must **not** go back. On Linux `objcopy` renames the sections of each `core/` object (`.data` to `cdata`, `.bss` to `cbss`) and the linker's script puts marks around them. Section 8 has the Mac's way.

## 8 The build

### `build_mac.py`, step by step from `build_linux.py`

Begin with a copy of `build_linux.py`. What each part becomes:

| Part of `build_linux.py` | On a Mac |
|---|---|
| `B`, the folder for objects | `~/mmbm-build/` and the hash of the source folder, as there. Never in the repository |
| `ARCH` | `-arch x86_64 -march=x86-64-v2` or `-arch arm64`; `-mmacosx-version-min=`; keep `-funsigned-char -fno-strict-aliasing -fwrapv -fcommon -g1 -ffp-contract=off -fno-stack-protector -fvisibility=hidden`. Leave out `-fno-pie -fno-pic` |
| `INC`, `DEF` | the same. `_GNU_SOURCE` does no harm |
| `WARN` | the same, and `-Wno-incompatible-function-pointer-types`, which newer clangs have as an error of its own. Keep the three `-Werror=`: they show what goes wrong in 64 bits |
| `-fcx-fortran-rules` for `core/Src/MATHS.c` | newer clangs know it. If yours does not, leave it out and compare the suite's module for complex numbers |
| `jobs()` | the same lists; for the last group `win/stubs.S`, the files of section 4 and `mac/` |
| `-include` | `mac/compat.h` for the files from `lin/` |
| `spellings()` | harmless on a usual Mac disk, needed on one that tells capitals apart. Keep it |
| `generated()` | `win/builtin.h` and `win/ownfiles.h` with **exactly** the same text. `data.S` in the Mac's spelling |
| `shared()`, `token()` | the same, with `macOS` for `Linux`; and the three changes below |
| `renamed()` | as token changes, below |
| `script()` | not possible: below |
| `link()` | below. Keep the list of undefined names |
| `OLD`, `lin/old.c`, `-static-libgcc`, `-static-libstdc++` | not needed: `-mmacosx-version-min` does this |
| the glibc version | not needed |

A `long` has 64 bits on a Mac too, so `shared()` is as necessary as on Linux. It leaves lines alone that come from a path that begins with `/` and is not the repository's. The SDK's path does too, so that works as it is.

### Changes to the text of the shared files, in `shared()`

1. **Section names.** `__attribute__((section("...")))` is used about 130 times with ELF names (`.extra`, `.bank2`, `.my_section`, `.d2bss`, `.itcm` and others). Mach-O wants `segment,section`. Drop these attributes: they say where things lie on the chip.
2. **`__attribute__((optimize(...)))`** is GCC's (`core/Src/ltdc.c` 145, `core/Src/Memory.c` 812 and 893, `core/Inc/Configuration.h` 86). Drop it. The two in `core/Src/Memory.c` stop GCC from making a copy loop into a call of `memcpy`: compile that file with `-fno-builtin`.
3. **Names that the system has too.** The shared files have their own `error`, `gmtime`, `gmtime_r`, `mmap` and `re_match`. Linux's build finds them with `nm` and renames them to `mm_error` and so on in all shared objects. Without that, `mac/`'s call of `mmap()` would call a variable, **and the linker would not say so**. Change the five names as tokens, where `timegm` is changed already. To find out whether macOS has more of them, compare the names that your objects define (`nm`) with those in the SDK's `usr/lib/libSystem.tbd`.

### The variables that a reset puts back

Two ways, TRY them in this order:

1. Put a line at the top of each `core/` file's text, after the preprocessor: `#pragma clang section bss="__DATA,__cbss" data="__DATA,__cdata"`. Clang's manual says that it works for Mach-O.
2. Link all `core/` objects into one with `ld -r`, with `-rename_section __DATA __data __DATA __cdata`, and the same for `__bss` and `__common` to `__cbss`.

Then, at the start of the program, `getsectiondata()` gives each section's address and size. Things to look at:

- With `-fcommon`, variables without a start value may come into `__DATA,__common`. `core/` needs `-fcommon`, as it defines some variables in several files. Nothing else may have such variables: `win/`, `mac/` and `lin/` are compiled with `-fno-common`. Then `__common` belongs to `core/` too (and to a static library's: look at the link map).
- Nothing of `core/` may be left in `__data` and `__bss`. Look with `-Wl,-map,mm.map`.
- C++ files of `core/` (`core/Src/ymfm`) count too.

**Test:** `CPU RESTART` 50 times in a row, with a program that fills arrays and opens files in between. A variable that was forgotten shows as a second start that behaves differently from the first.

### Assembler

- C names get a `_` in front: `_WinSetjmp`. `__asm__("name")` labels in C need it too.
- x86_64: no absolute 32-bit addresses. `movq WinStackLimit, %rax` in `lin/cpu_x86_64.S` becomes `movq _WinStackLimit(%rip), %rax`; so do `ldmodsp` and `*ldmodfn`.
- arm64: `:lo12:name` becomes `name@PAGEOFF`, and `adrp x, name` becomes `adrp x, name@PAGE`. `lin/cpu_aarch64.S` does not use `x18`, which Apple keeps for itself.
- `.note.GNU-stack` goes; `.section .rodata` becomes `.const`. Addresses in `data.S` belong in `__DATA,__const`.
- `.set _ebss, 0x21000000` gives an absolute symbol, whose C name needs a second `_`. If the linker refuses to reach it, make both labels inside the zero-filled segment that begins at 0x14000000, at the right distance.

Make the Mac's `stubs` from `win/stubs.S` by a script in the build, so that a new name there comes by itself.

### The link

For way A of section 3, the options of `probe_low.c`, the two empty segments in `mac/os.c`, and the frameworks: what `sdl2-config --static-libs` prints, and `Carbon`, `AppKit`, `CoreWLAN`, `SystemConfiguration` and `IOKit` as the parts come.

**SDL2.** Linux's release has 2.32.10 inside the program (`tools/sdl_linux.sh` has its place and checksum). Take the same version. A package manager on Apple silicon gives arm64 libraries, which an x86_64 program cannot use, so build it yourself:

```
cmake -S SDL2-2.32.10 -B sdl-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=x86_64 -DCMAKE_INSTALL_PREFIX=$HOME/mmbm-sdl -DSDL_STATIC=ON -DSDL_SHARED=OFF -DSDL_TEST=OFF
cmake --build sdl-build -j 8 && cmake --install sdl-build
MMB_SDL=$HOME/mmbm-sdl python3 build_mac.py -j 8
```

`MMB_SDL` is what `build_linux.py` uses for the same. SDL's source is not in this repository, and should not come into it.

**One program for both processors** (`lipo`) is possible once both exist. They have different memory maps and link options, so build each by itself and join them last.

## 9 The order of work, with a test for each step

Each step ends with something that runs. Commit at each.

**Step 0. Linux first.** In a Linux machine, a virtual machine or a container with x86_64 (from 2022 on), build and test the repository as it is. You then know what "right" looks like, and have a program to compare with.

```
sudo apt install gcc g++ python3 libsdl2-dev
git clone https://github.com/UKTailwind/MMBasic-for-Windows
cd MMBasic-for-Windows
python3 build_linux.py -j 8       # 275 files, 0 failed
./mmbasic -console                # PRINT 2+2, then QUIT
```

A fresh public clone builds like this with nothing missing, in about 20 seconds with 8 jobs.

**Step 1. The eleven lines** (section 5.4), and the patch for `core/Src/stepper.c` (section 2).
*Test:* Windows and Linux build; the eleven lines leave both programs the same.

**Step 2. Console only.** `build_mac.py`; `mac/os.c`, `mac/cpu_x86_64.S`, `mac/x86_64.h`, `mac/compat.h`; `mac/os_none.c` from Appendix A; from `lin/`: `os_con.c`, `os_file.c`, `libc.c`; `win/os_pins.c`. Do it in this order, as each part can be tested before the next:

| Part | Test |
|---|---|
| all of `core/` and `win/` compiles | `N files, 0 failed`; then the list of undefined names is only what `mac/` has yet to give |
| the memory map | `-log` shows no address that failed |
| the start, without the tick | the start message appears with `-console` |
| the tick | `TIMER` runs: `t = TIMER : PAUSE 1000 : PRINT TIMER - t` gives about 1000 |
| files | `SAVE`, `FILES`, `LOAD`; a name in other capitals is found |
| the reset | `CPU RESTART`, 50 times |
| faults | `./mmbasic -console -testfault i`: after 3 s MMBasic says "Restarted after a crash at ..." and gives a prompt again |
| all | `test/keep.py`, `test/limits.py`, `test/threadend.py`: 0 wrong each. `test/ct.py --tier core,cap`: 59 of 60 modules, `ttf` stops with "Not a module" |

**Step 3. Other programs:** `lin/os_run.c`. *Test:* `SYSTEM "ls /"`; `test/wcmd.py`.

**Step 4. The window:** `lin/os_win.c`, with the keyboard's table still a US one. *Test:* the picture in each `MODE`; drag it to another size; full screen with Alt+Enter; a program that draws and plays all the time while the window is moved. On a Retina screen decide whether the picture uses all of its dots (`SDL_WINDOW_ALLOW_HIGHDPI`); the mouse's place is then in other units than the picture's. SDL may be used only in the first thread. `OsFrameEnd()` leaves the frame and wakes a helper thread, which wakes SDL: keep that.

**Step 5. Keyboard and clipboard:** `mac/os_keys.c`, `mac/os_clip.m`.

- SDL's numbers for keys are USB's, as the source wants them.
- The layout comes from `TISCopyCurrentKeyboardLayoutInputSource()` and `UCKeyTranslate()`. Make a table for each key with and without Shift and AltGr in the first thread, and make it again when the layout is changed. `OsKeyLetter()` runs in the tick and only looks into the table.
- Proposal: the left Option key is Alt, the right one AltGr. MMBasic uses Alt, and European layouts need AltGr for `@ [ ] { } \ |`.
- Proposal: Cmd+C, Cmd+V and Cmd+Q as Mac users expect them, beside Ctrl+Shift+C and Ctrl+V. Ctrl+C must stay MMBasic's break key. Ctrl+Alt+R is the reset key, Ctrl+Alt frees the mouse.
- F1 to F12 may need the Fn key. Say so in the guide.

*Test:* type each key with Shift and AltGr on the layouts you can choose, with this program; dead keys; paste 200 lines at the prompt, in `AUTOSAVE` and in the editor; `test/edit.py` (goes by the console port).

```
DO
  a$ = INKEY$
  IF a$ <> "" THEN PRINT ASC(a$)
LOOP
```

**Step 6. Sound and gamepads:** `lin/os_snd.c`, `lin/os_pad.c`. *Test:* `PLAY TONE 440, 440, 2000`; an MP3, a FLAC and a MOD file while the window is moved; `-wav file` and look at the file; unplug the headphones in the middle; a pad with `test/programs.lst`'s games, its rumble, and pulled out while it is used.

**Step 7. Serial ports:** `mac/os_com.c`. Proposal for the numbers, as near to Linux's as a Mac allows:

| Number | Device | What |
|---|---|---|
| COM4 and up | `/dev/cu.usbserial*`, `/dev/cu.wchusbserial*`, `/dev/cu.SLAB_USBtoUART*` | USB adapters |
| COM21 and up | `/dev/cu.usbmodem*` | what is a serial port itself (a Pico, an Arduino) |
| COM81 and up | other `/dev/cu.*` | Bluetooth and others |

A Mac's names have no small numbers in them, so the n-th in the order of the names gets the n-th number. A port that is open keeps its number. Use `/dev/cu.`, not `/dev/tty.`: opening the second waits for a carrier.
*Test:* `test/com.py` with pseudo terminals (`-compipe`), then two adapters connected to one another at 9600, 115200 and 921600; unplug one while it sends.

**Step 8. Network:** `lin/os_net.c`. *Test:* `test/net.py` (web server, UDP, MQTT, telnet, TFTP; ports 23 and 69 are below 1024: TRY without `sudo`); `WEB PING`; `MM.INFO(IP ADDRESS)`. The ping uses `SOCK_DGRAM` with `IPPROTO_ICMP`, as Apple's own `ping` does. The answer may begin with the IP header, and may be another ping's: check its number. A Wi-Fi scan may need the user's leave for Location: if it is refused return -2.

**Step 9. The six modules** (section 11). *Test:* `test/ct.py --tier core,cap`: 60 of 60; `test/apps.py` cannot run yet.

**Step 10. What a user sees:** the name of the system in the guide, `mac/README.md` with how to build it, a section in `SOURCE.md`, the folder's line in `README.md`. Ask the owner before you change a guide.

## 10 The tests

They need two more public repositories beside this one:

```
folder/MMBasic-for-Windows      your fork
folder/CMM2V1.5                 git clone -b v8-dev https://github.com/UKTailwind/CMM2V1.5
folder/mmbasic-conformance      git clone https://github.com/UKTailwind/mmbasic-conformance
```

```
pip install pyserial            # Python 3.11 or later; Pillow too for reset.py, draw.py, threadweb.py, telnet2.py
export MMCT=$PWD/mmbasic-conformance MMB_D=$PWD/d MMB4L=1 TEMP=/tmp TMPDIR=/tmp SDL_AUDIODRIVER=dummy
mkdir -p d
cd MMBasic-for-Windows
python3 test/ct.py --tier core,cap -j 8
```

`MMCT` is where the suite is. `MMB_D` stands for drive `D:`, which some test files name. `TEMP` must be `/tmp` for `test/wcmd.py`. `/tmp` is a link to `/private/tmp` on a Mac: a test that compares paths may say so.

These were run from a fresh public clone on Linux, unless it says otherwise:

| Command (`python3 test/...`) | What | Right |
|---|---|---|
| `ct.py --tier core,cap -j 8` | the conformance suite | 60 modules, 1,408 checks, all right; about a minute |
| `ct.py --tier core,cap,native -j 8` | with native modules. Not run from the clone: needs `test/native.py` and the PicoMite's repository | 65 modules, 1,783 checks, right but for two lines of module `nn` (10 and 15). Both are faults of the test, not of MMBasic, and are about to be corrected |
| `gold.py cmm2 -j 8 --cap 70` | programs with known output | 110 of 129. Windows and Linux have the same number: see `SOURCE.md` for the others |
| `edit.py` | the editor | all but `22_usb_drive` (wants a USB stick) and the last check of `07_new_file` |
| `net.py` | web server, UDP, MQTT, telnet, TFTP | all right |
| `com.py` | serial ports, with pseudo terminals | 0 wrong |
| `keep.py`, `limits.py`, `tabs.py`, `lpt.py`, `threadend.py` | what is kept; the limits; tabs; printing; threads | 0 wrong each |
| `wcmd.py` | words for the computer's own things | 0 wrong |
| `apps.py` | apps, modules, services | 32 right, 0 wrong; needs the apps' tools |
| `reset.py`, `draw.py`, `scim.py`, `threadweb.py`, `telnet2.py` | not run from the clone; `SOURCE.md` says what they test | 0 wrong each, by `SOURCE.md` |

The same command on your Linux build and on the Mac is the best test there is: **the two outputs should be the same**. When a module of the suite differs, run it alone: `ct.py --only NAME -v`.

What you cannot run: `test/cases.py` needs files that are not public. `test/pins.py` is for a Raspberry Pi. `test/window.py`, `test/mouse.py` and `test/paste.py` are Windows', `test/xwin.py` is X11's. There is no automatic test of a Mac's window. Make a list by hand from `test/xwin.py`, do it, and put the list with its results into the pull request.

## 11 Built-in modules and apps

**Modules.** Six modules are inside the program: `git`, `nn`, `printer`, `sql`, `ttf`, `tts`. They are C programs that a board would load from a file, made into one object each by `tools/apps.py --own`. The objects for Linux name some functions that only glibc has (`__ctype_b_loc`, `__errno_location`), so they cannot be used on a Mac. Until you have your own, Appendix A gives an empty head for each, and a command that wants one says "Not a module".

To make them: `tools/apps.py NAME --linux --own` shows the steps. Each module must become one object (`ld -r`) with only `_head_NAME` visible from outside, and with its code, its variables with and its variables without a start value in three sections of its own, whose ends `win/builtin.h` names `m_NAME_text`, `m_NAME_textend`, `m_NAME_data`, `m_NAME_dataend`, `m_NAME_bss`, `m_NAME_bssend`. `win/app.c` puts the variables back each time the module is loaded.

**Apps** are programs in files (`.app`, not to be confused with a Mac's app bundles; on the Mac the Finder will take `NAME.app` for one, TRY what it does with the file). On Linux each is an ELF file, linked for 0x18000000, that `LibLoad()` in `lin/os.c` reads, whose few C functions it finds with `dlsym()`, and whose code it makes runnable with `mprotect()`.

- The format need not change. The loader is the repository's own code, and does not care which system made the file. What is needed is a compiler and linker that make x86_64 ELF files on a Mac, or a Linux machine that does.
- Linux's own app files will not run as they are: their C library part (`tools/sdk/libc.c`, `tools/sdk/linux/linux.c`) is filled in for glibc.
- On Apple silicon native code must be in `MAP_JIT` memory, or in a signed file. `MAP_JIT` cannot be used with `MAP_FIXED`, so the place cannot be chosen. This is the real obstacle for apps in native arm64.

Leave the apps out of the first pull request. MMBasic is whole without them, and `OsLibLoad()` returning `NULL` gives a clean message. Ask the owner whether they are wanted at all.

**CSUBs** run everywhere: `win/arm.c` is an interpreter for ARM code, in C.

## 12 Native arm64

**This is a proposal. Nobody has built it.** It is way C of section 3, to be tried after the x86_64 version works.

**The idea.** Keep 4 GB of addresses free somewhere high, beginning at a multiple of 4 GB: `BASE`, say 0x800000000. The CMM2's address `a` is then the real address `BASE + a`. The lower 32 bits of a real pointer **are** the CMM2's address. So:

- pointer to 32-bit number: cutting off the top half is right as it is;
- 32-bit number to pointer: `BASE` must be added, in the 526 places, and in constants such as `(volatile uint32_t *)0x40000000`.

No person should change these places. A build step does it, on clang's own intermediate form:

```
clang -arch arm64 -O2 -Xclang -disable-llvm-passes -emit-llvm -S file.i -o file.ll
python3 mac/window.py file.ll            # the step to be written
clang -arch arm64 -O2 -c file.ll -o file.o
```

What `mac/window.py` changes, in the files of `core/` and the shared ones of `win/` only:

| In the `.ll` file | Becomes |
|---|---|
| `inttoptr` of a number made from 32 bits | the same of that number with `BASE` added, but 0 stays 0 (`NULL`), and so do numbers below 65536 |
| `inttoptr` of a constant | the constant with `BASE` added |
| `inttoptr` of a real 64-bit pointer number | unchanged: its top half is not 0. The test is at run time: add only if the top half is 0 |
| `ptrtoint` to 32 bits | unchanged |
| `ptrtoint` to 64 bits, then compared with a CMM2 address | look at each. `BASE` has to be taken off |

**The program itself** must lie in the window too, as `core/` keeps addresses of its variables and functions. Link it with `-image_base` at `BASE` + 0xD2000000. From there to 0xE0000000 the map is free (224 MB), and that leaves room for the 16 MB by which the kernel moves an arm64 program at random.

**By hand:** `AT()` in `mac/os.c`, and every test there that an address is below 4 GB; the assembler, which reads `ldmodsp` as 32 bits; `WinCallAny`; the apps (last).

`WinCallAny` differs from Linux's arm64: Apple puts arguments that are on the stack one after another by their own size, not in 8 bytes each, and puts all arguments of a function with `...` on the stack. `error(char *, ...)` is called so from CSUBs.

**TRY, in this order**, before any real work:

| Try | If it works | If not |
|---|---|---|
| `mmap()` of 4 GB at 0x800000000 with `PROT_NONE` at the start of a small arm64 program, on several Macs and after several starts | use that base | try other multiples of 4 GB up to 0x1000000000; above that, up to 0x7000000000, the kernel keeps a range for itself |
| the same program linked with `-image_base` inside that range | the map around it can be taken afterwards, piece by piece with `MAP_FIXED`, but never over the program | the idea fails as it stands: the variables of `core/` would have to be copied into the window by another way |
| one file of `core/` (`core/Src/Memory.c`) through the three commands, and a look at the result | write the step for all | see what the compiler folds together before the step: then it must work on clang's tree instead |
| all files, console only | go on with section 9 from step 2 | |

Way B, the entitlement, needs none of this. But only members of one paid team could build a program that starts.

## 13 Bringing over an existing Mac version

Your own version may be made from this source, from the CMM2's, from the PicoMite's, or be written anew. First find out which: that decides only how much of the **language** is the same. What can be used is the same in all cases.

| You have | Goes to |
|---|---|
| opening a window, drawing a picture into it | `lin/os_win.c` has it with SDL. Use yours (Metal, AppKit) only if you can give it the functions of "Window and picture" exactly, and keep the rules for threads |
| keyboard layouts, Cmd and Option keys | `mac/os_keys.c`: most valuable, as that is new work here |
| clipboard | `mac/os_clip.m` |
| serial ports | `mac/os_com.c`: the finding, naming and opening. Keep the rings and the two threads |
| network, Wi-Fi scan | the three or four Mac places in `lin/os_net.c` |
| an app bundle, icon, signing scripts | `mac/`, with no keys or team numbers in it |
| timing, memory, a fork of the interpreter, its commands, its editor, its drawing | **cannot be used.** The shared source has all that |

How to go about it:

1. Start from a fresh fork of this repository, not from your own tree. Do not try to merge the two.
2. Make a table: each Mac function of yours, and the function in section 5 that it serves. What has no place in section 5 is either part of the interpreter, which stays behind, or something new, which needs a question to the owner.
3. Copy the code function by function, give it the names and the contracts of section 5, and test it by section 9.
4. Run your own test programs on the new version and on your old one. For each difference ask which is the CMM2's behaviour. The manual and the conformance suite decide, not your version.
5. If your version has commands that this one has not, that is another subject: a change to the language belongs in the CMM2's repository, by itself, after the platform is in.

## 14 Git and the pull request

### Fork and branch

Press **Fork** on `https://github.com/UKTailwind/MMBasic-for-Windows`. Then, with your own GitHub name for `YOU`:

```
git clone https://github.com/YOU/MMBasic-for-Windows
cd MMBasic-for-Windows
git config core.autocrlf false
git remote add upstream https://github.com/UKTailwind/MMBasic-for-Windows
git fetch upstream --tags
git switch -c macos upstream/main
git log -1 --format=%h            # bc662b4, or later: then read what has changed since
```

`.gitattributes` says `* -text`: each file keeps the line ends it has. Your editor must do so too.

### The commits

Small, in this order, each one leaving Windows and Linux building:

| | Commit | Files |
|---|---|---|
| 1 | The shared files' tests for Linux ask for macOS too | the seven files of section 5.4 |
| 2 | `cmd_stepper`: no function inside a function | `tools/patches.py`, `core/Src/stepper.c` |
| 3 | `lin/os_file.c`: the places where macOS differs | `lin/os_file.c` |
| 4 | macOS: the build, and MMBasic in the terminal | `build_mac.py`, `mac/`, `.gitignore` |
| 5 | macOS: other programs, the window | `lin/os_win.c`, `mac/` |
| 6 | macOS: the keyboard and the clipboard | `mac/` |
| 7 | macOS: sound and gamepads | `lin/os_pad.c`, `mac/` |
| 8 | macOS: serial ports | `mac/os_com.c` |
| 9 | macOS: the network | `lin/os_net.c`, `mac/` |
| 10 | macOS: the built-in modules | `mac/`, `tools/` |
| 11 | macOS: how it is built and tested | `mac/README.md`, `SOURCE.md` |

If commits 1 to 4 are ready long before the rest, ask whether they are wanted as a pull request of their own.

```
git add win/app.c win/cpu.h win/csub.c win/fat.c win/hal.c win/os.h win/pre.h
git commit -m "The shared files' tests for Linux ask for macOS too"
git push -u origin macos
```

To follow changes here: `git fetch upstream`, then `git rebase upstream/main`, then all tests again.

### What must not be in it

- programs, objects, libraries, app bundles, disk images (the modules' objects only if the owner has said yes);
- ROMs, games, music, fonts or other files that are not yours to give;
- SDL's source or any other library's;
- hand changes in `core/` and `Inc/`; generated files other than `win/builtin.h` and `win/ownfiles.h`, which must come out unchanged;
- files with new line ends, new indentation, or moved code. `git diff --stat upstream/main` shows a file that is changed from end to end;
- certificates, keys, team numbers, paths of your own computer.

Look before you push:

```
git diff --stat upstream/main
git diff upstream/main -- core Inc       # only core/Src/stepper.c
git diff --check upstream/main
```

### How anybody can check that Windows and Linux are untouched

On x86_64 Linux, with `gcc-mingw-w64-x86-64` and `g++-mingw-w64-x86-64` for the Windows version, in a clone of its own and with a home folder of its own, so that no other build is touched:

```
git clone https://github.com/YOU/MMBasic-for-Windows check && cd check
mkdir ../home && export HOME=$(realpath ../home) SOURCE_DATE_EPOCH=1800000000
both() {
  rm -rf $HOME/mmb4l-build $HOME/mmb4w-build
  python3 build_linux.py -j 8 && objcopy --strip-all --remove-section=.note.gnu.build-id mmbasic ../linux-$1
  CPATH=$(echo $HOME/mmb4l-build/*/inc) python3 build.py -j 8 && x86_64-w64-mingw32-objcopy --strip-all MMBasic.exe ../windows-$1
}
git switch --detach bc662b4 && both before
git switch --detach origin/macos && both after
cmp ../linux-before ../linux-after && cmp ../windows-before ../windows-after && echo the same
```

- `SOURCE_DATE_EPOCH` is needed because the time of the build is in the program.
- `CPATH` is needed only on a disk that tells capitals from small letters: `build.py` does not find `fileIO.h` there without the links that `build_linux.py` makes.
- This was done for commit 1, and both programs were the same. Commit 2 moves a function, so there the programs differ: run the suite instead. For commits 3 to 11 they must be the same as after commit 2.

### The pull request's text

```
Title: macOS as a platform (x86_64, runs on Apple silicon with Rosetta)

What it adds
  One paragraph. Made for commit bc662b4 (or the one you rebased on).

Shared files that are changed, and why
  win/...: 11 lines, tests for the system
  core/Src/stepper.c, by tools/patches.py: clang
  lin/...: places with __APPLE__

Windows and Linux
  The check of both programs: the same, or the suite's result with numbers.

Tried on
  Mac model, processor, macOS version, Xcode version; for each Mac

Test                          Result
  test/ct.py --tier core,cap  60 modules, ... checks, ... wrong
  test/gold.py cmm2           ... of 129
  test/edit.py, net.py, com.py, keep.py, limits.py ...
  by hand: window, keyboard layouts, sound, pads, serial adapters

Not tried, not working
  Say it plainly. This is the most useful part.

Licence
  My files may be distributed under LICENSE. Code from elsewhere: none, or what and on which terms.

If an AI did the work, say so, and say what you checked yourself.
```

```
gh pr create --repo UKTailwind/MMBasic-for-Windows --base main --head YOU:macos --draft
```

Begin it as a draft if the work goes on. Leave "Allow edits by maintainers" on.

## 15 Signing and notarising

- **Unsigned, from the internet:** macOS refuses to open it. The user has to try it once and then allow it in System Settings, Privacy & Security, "Open Anyway". Say so in the guide.
- **Built on one's own Mac:** it runs. The linker signs arm64 programs "ad hoc" by itself. After `strip` or any change to the file, sign again: `codesign -s - mmbasic`.
- **Notarised:** opens as users expect. It needs membership in Apple's developer programme (paid), a Developer ID certificate, the hardened runtime, a secure time stamp, `xcrun notarytool submit` and `xcrun stapler staple`. Loadable apps will need `com.apple.security.cs.allow-jit` or a similar entitlement then.
- TRY early whether the hardened runtime and the memory map of section 3 go together.

Who signs is the owner's decision, as it is that person's name that the user sees. Keep all of it out of the first pull request.

## 16 What is about to change here

Work on the Raspberry Pi version goes on. It is not public yet, and may still change. These interfaces will be touched, so that you are not surprised when you rebase:

| File | Change |
|---|---|
| `win/os.h` | a new function `void OsExact(int on)`, for parts on pins whose times are in microseconds. Without pins it does nothing, and the one in `win/os_pins.c` is enough for a Mac |
| `win/pre.h`, `win/pins.c` | new functions behind it |
| `win/sound.c` | the constant `AHEAD` becomes a variable `SoundAhead`, which `lin/os_snd.c` may raise, and `SoundTick()` makes the sound evenly by the clock |
| `win/app_wait.h` | other limits for arm64 in how an app's waiting is noticed |
| `build_linux.py` | a variable `MMB_ARCH` names the processor in place of `platform.machine()` |
| `lin/os_pins.c` | much larger; a Mac does not use it |
| `core/`, `Inc/` | made again from a later commit of the CMM2 (77febc4 or after it, in place of 6db5846). `SOURCE.md` always names the commit: use that one with `tools/import.py` |
| `tools/patches.py` | more entries, mostly for pins. The one of section 2 for `cmd_stepper()` was tried with the later source and still fits |
| `win/hal.c`, `WinCrashLoop()` | names the right folder on Linux |
| `tools/apps.py`, `tools/sdk/build.py`, `tools/sdk/arm.py`, `tools/app_patches.py` | making apps for arm64 |
| `test/ct.py`, `test/gps.py`, `test/pins.py`, `test/linux_zip.py` | small |

`lin/os.c`, `lin/os_win.c`, `lin/os_file.c`, `lin/os_net.c` and `lin/os_com.c` are not touched by it at present.

## 17 What is not known

Each of these needs a Mac. Try them in this order, and write down what you find.

| Question | Try | Section |
|---|---|---|
| May an x86_64 program have this memory map, on Intel and under Rosetta? | `probe_low.c` | 3 |
| Is a tick by signal exact enough, and may a handler send the thread elsewhere? | `probe_tick.c` | 7 |
| Does the `#pragma` bring all variables of `core/` together? | the link map | 8 |
| Does the linker reach `_ebss` at a fixed address? | the first link | 8 |
| Does the hardened runtime allow the map? | `codesign --options runtime`, then `probe_low` | 15 |
| Is Rosetta's floating point exactly Intel's? | `test/gold.py`, `test/ct.py` | 10 |
| May a program without administrator's rights use ports 23 and 69? | `test/net.py` | 9 |
| How does a ping's answer look? | `WEB PING` | 9 |
| Does a Wi-Fi scan give names without leave for Location? | `CoreWLAN` in a small program | 9 |
| Can the 4 GB window be had on every Apple silicon Mac? | section 12's first two lines | 12 |

## 18 Sources for what is said about macOS

Read on 1 January 2027.

| Subject | Where |
|---|---|
| page zero, arm64, random places | `https://github.com/apple-oss-distributions/xnu`: `bsd/kern/mach_loader.c`, `osfmk/vm/vm_map.c`, `bsd/kern/kern_mman.c` |
| a smaller page zero on arm64 | `https://developer.apple.com/forums/thread/655950` |
| the entitlement for addresses below 4 GB | `https://developer.apple.com/forums/thread/845976`; `https://list.winehq.org/hyperkitty/list/wine-devel@list.winehq.org/thread/CKG5CEN2BE5VRXZ7O7NX4YUSBH3247WH/`; `https://github.com/Broyojo/hadron/blob/main/docs/architecture.md` (not Apple's, and they differ in places) |
| Rosetta and its end | `https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment`, `https://developer.apple.com/news/?id=w5ngl9k2` |
| how Wine keeps low addresses | `https://gitlab.winehq.org/wine/wine`: `configure.ac`, `loader/main.c` |
| calling functions on arm64 | `https://developer.apple.com/documentation/xcode/writing-arm64-code-for-apple-platforms` |
| writing code and running it | `https://developer.apple.com/documentation/apple-silicon/porting-just-in-time-compilers-to-apple-silicon` |
| `SIGBUS` and `SIGSEGV` | xnu, `bsd/uxkern/ux_exception.c` |
| exact timers | `https://developer.apple.com/library/archive/technotes/tn2169/_index.html` |
| App Nap | `https://developer.apple.com/library/archive/documentation/Performance/Conceptual/power_efficiency_guidelines_osx/AppNap.html` |
| `poll()` and devices, `renamex_np()`, `getxattr()` | the manual pages `poll(2)`, `rename(2)`, `getxattr(2)` |
| waiting for an address | `https://github.com/apple-oss-distributions/libplatform`: `include/os/os_sync_wait_on_address.h` |
| `#pragma clang section` | `https://clang.llvm.org/docs/LanguageExtensions.html` |
| SDL on macOS | `https://github.com/libsdl-org/SDL/blob/SDL2/docs/README-macos.md` |
| notarising | `https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution` |
| opening an unsigned program | `https://support.apple.com/en-gb/102445` |

## Appendix A: `mac/os_none.c`

What step 2 needs in place of all that is not there yet. It was compiled and run on Linux with this commit: the program starts, and passes `test/keep.py`, `test/limits.py`, `test/threadend.py` and 59 of 60 modules of `test/ct.py --tier core,cap` (1,379 checks right, 0 wrong; `ttf` stops for want of its module). Compile it with `-IInc`. When a part comes, set its `HAVE_...`.

```c
/* mac/os_none.c: the parts of the system layer that are not there yet. MMBasic runs in the terminal and on -port with these: no window, no sound, no network, no
   serial ports, and none of its six own modules. Take a part out of here as its own file comes. */
#include <stdio.h>
#include <string.h>
#include "cmm2win.h"
#include "os.h"
#include "os_net.h"
int OsMenu(void) { return 0; }                  /* (no -install on a Mac: an app bundle needs none) */
void OsPinsEnd(void) {}
#ifndef HAVE_WINDOW
volatile int OsKeepAwake;
void OsWindowOpen(void) {}                      /* (main() then finds no window, and goes on in the terminal) */
void OsWindowRun(void) {}
int OsWindowThere(void) { return 0; }
int OsWindowActive(void) { return 1; }
int OsWindowIsFull(void) { return 0; }
void OsWindowFull(int on) { (void)on; }
void OsWindowPicture(int w, int h) { (void)w; (void)h; }
void OsWindowPointer(int show) { (void)show; }
void OsWindowTitle(const char *t) { (void)t; }
void OsWindowMessage(const char *m) { fprintf(stderr, "%s\n", m); }
void OsPointerTo(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
void OsPointerBy(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
const char *OsMouseHint(void) { return NULL; }
int OsFrameBegin(OsFrame *f, uint32_t bytes) { (void)f; (void)bytes; return 0; }
void OsFrameEnd(const OsFrame *f) { (void)f; }
int OsInputGet(OsInput *e) { (void)e; return 0; }
int OsKeyLetter(int usage, int mods, int locks, int press, uint16_t two[2]) { (void)usage; (void)mods; (void)locks; (void)press; (void)two; return -1; }
int OsPasteGet(int *kind) { (void)kind; return -1; }
int OsPasting(void) { return -1; }
void OsPasteStop(void) {}
uint32_t OsClipSeq(void) { return 0; }
uint32_t OsClipPut(const char *t, int n) { (void)t; (void)n; return 0; }
const char *OsClipGet(int *n) { *n = 0; return NULL; }
int OsPadGet(OsPad *e) { (void)e; return 0; }
int OsPadSend(int id, int report, const void *data, int len) { (void)id; (void)report; (void)data; (void)len; return 0; }
void OsPadRumble(int id, int left, int right) { (void)id; (void)left; (void)right; }
#endif
#ifndef HAVE_SOUND                              /* the clock takes the frames, so that a program that waits for a tune to end does not wait for ever */
static uint64_t TakenAt; static uint32_t Frames;
void OsSoundOpen(void) { TakenAt = OsMicros(); }
void OsSoundKeepOpen(void) {}
void OsSoundKeep(const uint32_t *f, int n) { (void)f; (void)n; }
int OsSoundQueued(void) {
    uint64_t now = OsMicros(), n = (now - TakenAt) * 441 / 10000;
    if(n >= Frames) { Frames = 0; TakenAt = now; } else if(n) { Frames -= (uint32_t)n; TakenAt += n * 10000 / 441; }
    return (int)Frames;
}
void OsSoundPut(const uint32_t *f, int n) { (void)f; if(!Frames) TakenAt = OsMicros(); Frames += n; }
#endif
#ifndef HAVE_SERIAL
volatile int OsComNews;
int OsComThere(int n) { (void)n; return 0; }
int OsComName(int k, char *port, char *name) { (void)k; (void)port; (void)name; return 0; }
int OsComOpen(int n, int baud, int bits, int parity, int stop) { (void)n; (void)baud; (void)bits; (void)parity; (void)stop; return OSCOM_NONE; }
void OsComClose(int n) { (void)n; }
int OsComOpened(int n) { (void)n; return 0; }
int OsComAlive(int n) { (void)n; return 0; }
int OsComRead(int n, void *b, int max) { (void)n; (void)b; (void)max; return 0; }
int OsComWrite(int n, const void *b, int len) { (void)n; (void)b; (void)len; return 0; }
int OsComWaiting(int n) { (void)n; return 0; }
void OsComBreak(int n, int on) { (void)n; (void)on; }
#endif
#ifndef HAVE_RUN
OsRun *OsRunStart(const char *cmd, const char *folder, int capture) { (void)cmd; (void)folder; (void)capture; return NULL; }
int OsRunRead(OsRun *q, char *b, int n) { (void)q; (void)b; (void)n; return -1; }
int OsRunEnd(OsRun *q, int stop) { (void)q; (void)stop; return 0; }
int OsEnv(const char *name, char *b, int n) { (void)name; (void)n; *b = 0; return 0; }
const char *OsStartFile(const char **args) { (void)args; return NULL; }
#endif
#ifndef HAVE_NET
void NetInit(void) {}
void NetReset(void) {}
NetS NetTcpConnect(uint32_t ip, int port, int *err) { (void)ip; (void)port; *err = NET_FAIL; return NET_NONE; }
int NetTcpState(NetS s) { (void)s; return NET_LOST; }
NetS NetTcpListen(int port, int backlog, int *err) { (void)port; (void)backlog; *err = NET_FAIL; return NET_NONE; }
NetS NetTcpAccept(NetS l, uint32_t *ip, int *port) { (void)l; (void)ip; (void)port; return NET_NONE; }
int NetSend(NetS s, const void *p, int n) { (void)s; (void)p; (void)n; return NET_LOST; }
int NetRecv(NetS s, void *p, int n) { (void)s; (void)p; (void)n; return NET_LOST; }
void NetEnd(NetS s) { (void)s; }
void NetClose(NetS s, int reset) { (void)s; (void)reset; }
NetS NetUdp(int port, int *err) { (void)port; *err = NET_FAIL; return NET_NONE; }
int NetPort(NetS s) { (void)s; return 0; }
int NetSendTo(NetS s, const void *p, int n, uint32_t ip, int port) { (void)s; (void)p; (void)n; (void)ip; (void)port; return NET_FAIL; }
int NetRecvFrom(NetS s, void *p, int n, uint32_t *ip, int *port) { (void)s; (void)p; (void)n; (void)ip; (void)port; return NET_WAIT; }
int NetName(const char *name) { (void)name; return -1; }
int NetNameDone(int k, uint32_t *ip) { (void)k; (void)ip; return -1; }
int NetPing(uint32_t ip, const void *d, int n, int ms) { (void)ip; (void)d; (void)n; (void)ms; return -1; }
int NetPingDone(int k, void *d, int max, uint32_t *ip) { (void)k; (void)d; (void)max; (void)ip; return -1; }
void NetGetHere(NetHere *h) { memset(h, 0, sizeof(*h)); }
int NetScan(void) { return -1; }
int NetScanGet(NetWifi *w) { (void)w; return -1; }
uint32_t NetRandom(void) { uint32_t r; OsRandom(&r, sizeof(r)); return r; }
#endif
#ifndef HAVE_MODULES                            /* win/builtin.h names them: with an empty head none is ever found */
#define NO(n) const cmm2win_header head_##n; char m_##n##_text[1], m_##n##_textend[1], m_##n##_data[1], m_##n##_dataend[1], m_##n##_bss[1], m_##n##_bssend[1];
NO(git) NO(nn) NO(printer) NO(sql) NO(ttf) NO(tts)
#endif
```

## Appendix B: two probes

Both were compiled and run on Linux, where they say what they should. The parts for `__APPLE__` have not been compiled.

### `probe_low.c`

```c
/* probe_low.c: may an x86_64 program on this Mac have its memory at the CMM2's addresses, below 4 GB? */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __APPLE__                                /* two segments with nothing in them keep the addresses until main() maps over them */
__asm__(".zerofill MMB_LOW,MMB_LOW"); __asm__(".zerofill MMB_HIGH,MMB_HIGH");
__attribute__((used, section("MMB_LOW,MMB_LOW"))) static char Low[0xFFFF000];
__attribute__((used, section("MMB_HIGH,MMB_HIGH"))) static char High[0xEC000000];
#endif
static const uint32_t Map[][2] = {{0x08000000, 0x200000}, {0x14000000, 0xB000000}, {0x1FF10000, 0x10000}, {0x20000000, 0x20000}, {0x21000000, 0x400000}, {0x24000000, 0x80000},
    {0x30000000, 0x50000}, {0x38000000, 0x80000}, {0x38800000, 0x10000}, {0x40000000, 0x40000}, {0x48000000, 0x40000}, {0x50000000, 0x3010000}, {0x58000000, 0x40000},
    {0x5C000000, 0x10000}, {0x60000000, 0x8000000}, {0x68000000, 0x18000000}, {0x80000000, 0x42200000}, {0xD0000000, 0x2000000}, {0xE0000000, 0x100000}};
static int Global = 42;
int main(void) {
    int bad = 0; char name[] = "/tmp/probeXXXXXX"; int f = mkstemp(name);
    printf("main %p  a variable %p  malloc %p\n", (void *)main, (void *)&Global, malloc(100));
    if(f < 0 || ftruncate(f, 0x200000)) { perror("the file"); return 1; }
    for(unsigned i = 0; i < sizeof(Map) / sizeof(Map[0]); i++) {
        void *at = (void *)(uintptr_t)Map[i][0]; int file = !i;         /* (the first is a file, shared: the flash) */
        char *p = mmap(at, Map[i][1], PROT_READ | PROT_WRITE, MAP_FIXED | (file ? MAP_SHARED : MAP_PRIVATE | MAP_ANON | MAP_NORESERVE), file ? f : -1, 0);
        if(p != at) { printf("%08X: %s\n", Map[i][0], strerror(errno)); bad++; continue; }
        p[0] = 1; p[Map[i][1] - 1] = 2;
    }
    char c = 0; if(pread(f, &c, 1, 0) != 1 || c != 1) { printf("the flash's file was not written\n"); bad++; }
    unsigned char *code = (unsigned char *)0x18000000;                  /* where a loadable program's code is: written, then run */
    code[0] = 0xC3;                                                      /* ret */
    if(mprotect(code, 0x10000, PROT_READ | PROT_EXEC)) { printf("code: %s\n", strerror(errno)); bad++; } else ((void (*)(void))code)();
    if((uintptr_t)&Global >> 32 || (uintptr_t)main >> 32) { printf("the program itself is above 4 GB\n"); bad++; }
    printf("%d wrong\n", bad); unlink(name); return bad != 0;
}
```

### `probe_tick.c`

```c
/* probe_tick.c: the clock's signal, a fault's signal, and going on somewhere else from a handler, as lin/os.c does all three */
#ifndef __APPLE__
#define _GNU_SOURCE
#include <ucontext.h>
#endif
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach/mach_time.h>
#if defined(__x86_64__)
#define PC(c) ((c)->uc_mcontext->__ss.__rip)
#define SP(c) ((c)->uc_mcontext->__ss.__rsp)
#define ENTRY_SP 8
#else
#define PC(c) ((c)->uc_mcontext->__ss.__pc)
#define SP(c) ((c)->uc_mcontext->__ss.__sp)
#define ENTRY_SP 0
#endif
static uint64_t Now(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static void Until(uint64_t ns) { static mach_timebase_info_data_t t; if(!t.denom) mach_timebase_info(&t); mach_wait_until(ns * t.denom / t.numer); }
#else
#define PC(c) ((c)->uc_mcontext.gregs[REG_RIP])
#define SP(c) ((c)->uc_mcontext.gregs[REG_RSP])
#define ENTRY_SP 8
static uint64_t Now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; }
static void Until(uint64_t ns) { struct timespec t = {ns / 1000000000, ns % 1000000000}; clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL); }
#endif
static pthread_t Main; static volatile uint64_t Due; static volatile int Ticks, Late1, Late5, Leave; static volatile uint64_t Worst; static char *volatile Page, Other[65536] __attribute__((aligned(16)));
static void Landed(void) { static const char t[] = "going on elsewhere, on another stack: right\n"; if(write(1, t, sizeof(t) - 1)) {} _exit(0); }
static void OnTick(int s, siginfo_t *i, void *v) {
    ucontext_t *c = v; uint64_t late = Now() - Due; (void)s; (void)i;
    Ticks++; if(late > Worst) Worst = late; if(late > 1000000) Late1++; if(late > 5000000) Late5++;
    if(Leave) { PC(c) = (uintptr_t)Landed; SP(c) = (uintptr_t)(Other + sizeof(Other) - 64 - ENTRY_SP); }
}
static void OnFault(int s, siginfo_t *i, void *v) {
    static int times; char t[200]; if(++times > 3) _exit(4);
    int n = snprintf(t, sizeof(t), "fault: signal %d (SIGSEGV is %d, SIGBUS %d), address %s, code %d\n", s, SIGSEGV, SIGBUS, (char *)i->si_addr == Page + 8 ? "right" : "WRONG", i->si_code); (void)v;
    if(write(1, t, n)) {}
    mprotect(Page, getpagesize(), PROT_READ | PROT_WRITE);
}
static void *Clock(void *u) { (void)u; for(uint64_t t = Now(); ; ) { t += 1000000; Until(t); Due = t; pthread_kill(Main, SIGUSR1); } return NULL; }
static void *Work(void *u) {
    stack_t st = {.ss_sp = malloc(1 << 20), .ss_size = 1 << 20}; struct sigaction a; pthread_t t; volatile double x = 0; (void)u;
    Main = pthread_self(); sigaltstack(&st, NULL); memset(&a, 0, sizeof(a)); sigemptyset(&a.sa_mask);
    a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART; a.sa_sigaction = OnTick; sigaction(SIGUSR1, &a, NULL);
    a.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER; a.sa_sigaction = OnFault; sigaction(SIGSEGV, &a, NULL); sigaction(SIGBUS, &a, NULL);
    Page = mmap(NULL, getpagesize(), PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0); ((volatile char *)Page)[8] = 1;
    pthread_create(&t, NULL, Clock, NULL);
    for(uint64_t end = Now() + 5000000000ull; Now() < end; ) x = x * 1.0000001 + 1;
    printf("5 s of work: %d ticks of 5000, the latest %.3f ms late, %d more than 1 ms, %d more than 5 ms\n", Ticks, Worst / 1e6, Late1, Late5); fflush(stdout);
    Leave = 1; for(;;) x = x + 1;
    return NULL;
}
int main(void) { pthread_t t; pthread_create(&t, NULL, Work, NULL); pthread_join(t, NULL); return 1; }
```
