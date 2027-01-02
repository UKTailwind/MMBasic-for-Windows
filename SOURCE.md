# How MMBasic for Windows and Linux is made

The Colour Maximite 2's MMBasic (https://github.com/UKTailwind/CMM2V1.5, branch v8-dev) on a Windows layer, as one stand-alone 64-bit exe. [Linux](#linux) has
a layer of its own.
What it does is in [MMBasic_for_Windows_Guide.md](MMBasic_for_Windows_Guide.md).

`core/` is the CMM2's source as of its commit 2272c77 (2 January 2027: 8.00.00RC8 with the corrections for OPTION PICOMITE, tabs, LPT1:, the network and infra-red remotes).
Before going on, look at what has changed there since: `git -C ../CMM2V1.5 log 2272c77..`

## How it is put together

| | |
|---|---|
| `core/` | the CMM2's source, copied and patched by `tools/import.py`. **Never edit it**: the next import would lose the change |
| `tools/patches.py` | what is changed in each file, and why. Each edit says how many places it must find, so that a change in the CMM2's source shows here at once and not later as a fault |
| `win/` | the Windows layer |
| `data/` | what is in the exe besides the program: voices, fonts, certificates, licences |
| `own/` | MMBasic's own modules (SQL, speech, fonts, NN, GIT, printing), as objects for the exe. Made by `tools/apps.py --own` |
| `apps/NAME/` | the CMM2's apps built for Windows. They are not kept here: the release's programs zip has them |
| `test/` | the tests |
| `win_sources.py` | which files are compiled, and the libraries |

The layer gives the CMM2's code what it expects to find:

| Files | |
|---|---|
| `os*.c`, `os*.cpp`, `os.h` | all that calls Windows: memory, threads, the window (its picture is drawn by Direct2D, or by GDI with `-gdi` and where Direct2D does not start), sound (WASAPI), pads, files, COM ports, sockets, the console. `os_dll.c` loads the few DLLs that Windows would look for beside the exe first, from Windows' own folder only: do not link them |
| `hal.c`, `board.c`, `cpu.*`, `stubs.*` | the chip: the timers, the interrupts and their priorities, "interrupts off", the registers that the core reads, the flash |
| `display.c` | the display chip: each frame made from the pages in their own colour depth, the layers and the colour table |
| `sound.c`, `input.c`, `pad.c`, `com.c`, `fat.c`, `lwip.c` | the sound output, keyboard and mouse, gamepads, USB serial, FatFs's calls and lwIP's calls |
| `app.c`, `app.h` | the loader of apps and modules, and their services table |
| `hw.c`, `cmm2win.h` | the registers that an app uses itself (see [The apps](#the-apps)) |
| `arm.c`, `arm.h`, `csub.c` | CSUBs: the interpreter of their ARM code; what they find of MMBasic (see [CSUBs](#csubs)) |
| `wincmd.c`, `winlim.c` | the words that only Windows has; the limits, CMM2 or LARGE |

Two things to know before changing it:

- **All of MMBasic's memory is below 4 GB**, much of it at the CMM2's own addresses, because the source keeps addresses in 32-bit numbers. The exe is linked at
  &H10000000 for that. Windows' own handles are above 4 GB: they stay in `os*.c` and never go into the core.
- **An "interrupt" is a thread that stops the main one.** Code that runs in one has the rules it has on the CMM2.

## Building

In WSL's Ubuntu, with `gcc-mingw-w64-x86-64` and `g++-mingw-w64-x86-64` (13):

```
build.cmd
```

or `bash b.sh` from Git Bash. It takes about a minute, and objects go to a folder of their own for each source folder in `~/mmb4w-build` in WSL. This needs nothing but this repository, as `core/` and `own/`
have all that comes from elsewhere. All the rest below (a newer CMM2, the apps, most of the tests) needs the CMM2's repository beside this one:

```
folder\CMM2V1.5                  git clone -b v8-dev https://github.com/UKTailwind/CMM2V1.5
folder\MMBasic-for-Windows       this one
```

### Taking in a newer CMM2

1. `python tools/import.py` copies and patches the source. It stops with the file and the edit if a patch no longer fits: correct it in `tools/patches.py`.
   The version number and the last year of our own copyrights are set there too (`VERSION`, `YEAR`). The year is also in `LICENSE` and `tools/make_programs_zip.py`, and
   `tools/licences.py` carries it into the exe's licence text.
2. `python tools/apps.py --own` makes the modules that are in the exe, and `bash tools/appsall.sh` all the other apps, or `bash tools/appsall.sh NAME ...` some. `python tools/make_programs_zip.py CMM2_Programs_....zip` puts them, and the files they need, in `MMBasic_for_Windows_Programs.zip`, from the CMM2's own programs zip.
3. `python tools/licences.py`, if a library was changed.
4. `bash b.sh`, then the tests.

## Linux

`lin/` has what calls Linux, in place of `win/os*` and `win/cpu.S`: about 2,700 lines, 2 % of MMBasic's own code. All the rest is the same files as for Windows. The window, sound and gamepads go by SDL2.

| | |
|---|---|
| `build_linux.py` | builds the program `mmbasic`, on a PC or on a Raspberry Pi 3, 4 or 5. Between the preprocessor and the compiler it makes a `long` an `int`, as on the CMM2 |
| `tools/sdl_linux.sh` | makes SDL2 to go inside the program. `MMB_SDL` is then its folder. Without it the computer's own `libsdl2-dev` is used, and the program needs SDL2 wherever it runs |
| `lin/old.c` | functions that are newer than glibc 2.35, so that the program runs on a Linux from 2022 on. The build says which version it needs |
| `tools/apps.py --linux NAME`, `--linux --own` | an app, or the modules in the program (`lin/own-x86_64` and `lin/own-aarch64`). `tools/sdk/linux` has what its library needs there |
| `tools/linux_dist.sh PROGRAMS.zip` | the two downloads, from the Windows programs zip and the apps in `apps-linux`. `bp.sh bash tools/linux_dist.sh ...` makes the Pi's, and its `install_pi.sh` |
| `lin/install_pi.sh` | what the Pi's one line fetches and runs: MMBasic and its apps from the latest release, the settings for the pins, a restart. It is in the Pi's download too, as `mmbasic/install` |
| `lin/os_pins.c` | a Raspberry Pi's connector, for `win/pins.c`: Linux's own ways (gpiochip, spidev, the Pi 5's PIO), and the Pi 3's and 4's register for servos |
| `bp.sh` | on a PC: the same builds for the Pi, by the cross compiler `aarch64-linux-gnu-gcc` in WSL |
| `bl.sh`, `al.sh`, `lt.sh`, `xs.sh` | from Git Bash, by way of WSL: the build, the apps, a test without a window, a test on hidden screens (Xvfb) |

On a Linux PC: `sudo apt install gcc g++ python3 libsdl2-dev`, then `python3 build_linux.py -j 8`.

The tests below run there too, with `MMB4L=1` set as `lt.sh` does. `test/xwin.py` is the window's own, `test/com.py` the serial ports', and `test/pins.py` the Raspberry Pi's connector's. **Never run that last one
with something connected** that its outputs could harm.

## The apps

`tools/apps.py NAME` copies the CMM2's `apps/NAME` into WSL and runs its own `make.py` there, with `tools/sdk` in the place of the CMM2's SDK. The services table is the
CMM2's, the same numbers and the same order. What an app does without the services is taken care of as it is compiled, so that its source stays as it is:

| An app has | What happens |
|---|---|
| a register, `(*(volatile uint32_t *)0x50001044)`, or a peripheral's structure at its address | `tools/sdk/arm.py`, between the preprocessor and the compiler, puts a call in front of it, `cmm2_hw(0x50001044)`. That is a system call that only Windows has. It is given in a table of its own (`cmm2win.h`), so the CMM2's services are not renumbered |
| | `win/hw.c` then does what the last writes ask for and brings the register up to date: DMA2D (all modes, blending, colour tables), LTDC (size, place, scan rate, layers, the beam's line), RCC, DWT's cycle counter, SysTick, the timers, the random numbers |
| ARM instructions in `asm` | `arm.py` makes C of them. One that it does not know stops the build only if that code is used |
| interrupts turned off, `cpsid i` | the layer's interrupts wait |
| address 0 and a little above used by mistake, harmless on a CMM2 | it is given memory there (`LowMemory` in `win/os.c`) |
| constants written to, or the question "is this address ROM" | the sections are laid out and may be written as on the CMM2 (`tools/sdk/build.py`) |

What is still changed in an app's source is in `tools/app_patches.py`, with the reason: an ARM assembler file (bbc), a program that starts itself again (spectrum), places
that take a 64-bit machine for a PC (cc, spectrum), and MicroPython's makers of ARM code. The radio comes from the PicoMite's repository, and MicroPython from
`~/src/micropython` in WSL (branch cmm2), whose own Makefile is used (`tools/make_micropython.py`). Not possible: zeptoforth, and bt and wifi, which drive a radio chip.

## CSUBs

A CSUB's ARM code is run by an interpreter, `win/arm.c`: Thumb and Thumb-2 as a Cortex-M7 and a Cortex-M33 have them, and the FPU, singles and doubles. It decodes the whole of a CSUB
into its own form when it is first called, and runs that. The time that instructions take is not imitated. Its results are ARM's, bit for bit (`test/arm.py`).

`win/csub.c` is the rest. A CSUB finds its arguments, the memory, the registers and the three tables (CallTable at &H080002A0, CallTableP and CallTablePS) where they are on a CMM2.
The tables hold 4-byte entries: the address of a variable, or a number above &HF8000000 for a function. To jump there calls the function here, with the arguments that
its **signature** in `csub.c` says: ARM and Windows put them in different places. So, when the CMM2's `CallTable.h` or `CallTable[]` gets a new entry:

- the build stops, as the number of entries is checked: add the signature at the same place in `New[]` or `Old[]`;
- `test/csub.py` says so if a name is not the one in `CallTable.h`.

What goes wrong in a CSUB is a BASIC error with its name and the place in its code: an unknown instruction, an address where there is nothing, a full stack, a jump to nowhere. CTRL-C stops
one that does not end. A handler in `CFuncmSec` is called each millisecond in the interrupts' thread; an error in one stops the program at its next line, with the handler off.

How fast, on the PC it was written on, in milliseconds:

| | BASIC | CSUB for a CMM2 | CSUB for a PicoMite |
|---|---|---|---|
| the PicoMite repo's `Bas/solar_eclipse.bas`, `sefunc` as a CSUB (the same output in all three) | 113 | 44 | 108 |
| `tests/cmm2/julia_m7.bas`, `julia_ps.bas`: the picture | 370 | 66 | 545 |

The one for a PicoMite calls MMBasic for each sum with floats, as that processor has no FPU.

What is different from a CMM2:

- What a CSUB writes to the flash goes nowhere, and `flash.bin` stays as it is. Nor can one program the flash with the chip's registers.
- `CFuncInt1` to `CFuncInt4` can be set, but nothing calls them: they are the pins' interrupts. Pins read as nothing connected.
- In a variable's record the bytes for its level and its string length are not at the CMM2's places. The name, type, dimensions and value are.
- Not known: half precision, rounding other than to the nearest, and what a CSUB may not do on a CMM2 either (changing to another stack or mode).
- A read or a write a little outside its own arrays that does no harm on a CMM2 may hit something else here.

## The tests

They use the CMM2's own tests as they stand, from `../CMM2V1.5` and the PicoMite's `mmbasic-conformance`, and write to `%TEMP%\mmb4w`. They run muted, with no window in front. The folders are those of the PC they were
written on: look at the first lines of a script.

| | What | State on 1 January 2027, on Windows |
|---|---|---|
| `test/ct.py --tier core,cap,native -j 8` | the conformance suite, from the PicoMite's repository (`SUITE` in `ct.py` is its folder); `--tier net --skip tftp`, and `--tier net --only tftp --pre "OPTION TFTP ON"` | 65 modules, 1,783 checks: right, but for two of `nn` that expect a CMM2's speed and memory. Nine more need pins or are the PicoMite's |
| `test/cases.py` | the CMM2's checks of its latest corrections (`CMM2V1.5/build/rc9_cases`, not in its repository), 15 parts at once, about a minute | 0 wrong; 11 need a board's pins or DAC |
| `test/gold.py cmm2 -j 12 --cap 70` | programs with known output | 110 of 129 match. The others need the board's pins or an option, or their expected file is older (below) |
| `test/edit.py`, `test/edit.py edit_fm_test`, `fm_mouse_test`, `edit_heap_test` | the editor and the file manager | all pass, but for `22_usb_drive`, which needs a USB stick at C:, and the last check of `07_new_file`, whose Z: is a network drive on this PC |
| `test/net.py` | web server, UDP, MQTT, telnet, TFTP | all right |
| `test/apps.py` | apps, modules and every service | 32 right, 0 wrong |
| `test/programs_zip.py ZIP` | every app of the programs zip, unpacked as a new user has it, started as its README says, with its picture | 41 programs, 0 wrong |
| `test/hw.py` | the registers that apps use, against RM0433's rules | 51 right in each of three modes, 0 wrong |
| `test/arm.py -n 300` | the ARM interpreter against QEMU's (`qemu-arm` in WSL): 196 kinds of instruction with made-up numbers, bit for bit, in three ways | 825,600 runs in each, 0 wrong |
| `test/csub.py` | CSUBs, compiled for the test (`test/csub_arm.c`): every entry of the tables, interrupts, threads, errors, CTRL-C, the library, LARGE, PicoMite mode | 109 right, 0 wrong |
| `test/limits.py` | the CMM2's limits, and LARGE | 0 wrong |
| `test/keep.py` | what is kept when MMBasic is closed: options, `VAR SAVE` | 0 wrong |
| `test/scim.py`, `test/lpt.py`, `test/tabs.py` | the spreadsheet is left without a lock-up; printing to `LPT1:`; tabs by `OPTION TAB` | 0 wrong |
| `test/reset.py` | the reset key Ctrl+Alt+R in the middle of everything; F11 and F12 in an app (`keys_raw`) | 0 wrong |
| `test/draw.py` | the window's picture at every size against the program's own, and a DLL's own exceptions left to it | 0 wrong |
| `test/wcmd.py`, `test/window.py` | the words that only Windows has; the window | 0 wrong |
| `test/mouse.py` | a game's mouse, with the PC's own pointer: leave the mouse alone for half a minute | every move counted |
| `test/programs.py` | the CMM2 repo's games, demos and other programs, with pictures | read it: programs.lst says what to expect |
| `test/gps.py COM25` | a real COM device: a GPS receiver, as a file and as a GPS | 0 wrong |
| `test/threadend.py` | the last thread ends during each kind of wait | 0 wrong |
| `test/threadweb.py` | the last thread ends during the main program's WEB command | 0 wrong |
| `test/telnet2.py` | two telnet clients, the older one reset | 0 wrong |
| `test/paste.py` | pasting at the prompt, in AUTOSAVE, INPUT, a program and the editor, both ways, on a hidden desktop with a clipboard of its own | 0 wrong |

`julia_m7` and `julia_ps`, two CSUBs, differ in one checksum: their expected files are from before a G3 had its full colour levels. BASIC and a separate calculation give the same number as the CSUBs.
`gold.py`: `guictl` matches with `--pre "OPTION MAXCTRLS 200"`; `tilemap` and `pmcompat` with `--args "-testg2 x" --pre "OPTION DEFAULT MODE 8"`. `sprites` and `osk` differ because their
expected files are from another version, and `inttick` because a PC does its 2,000 string operations in under 5 ms.

For a fault: `bash run.sh` runs it with a log and names the addresses; `bash dbg.sh` runs it under a small debugger; `tools/where.py PID` shows where a running one is.

The guides' PDFs are made by `python tools/guide_pdf.py` and `python tools/guide_pdf.py Linux` (Python's `markdown`, and Edge).
