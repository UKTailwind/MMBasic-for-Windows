# MMBasic for Windows

**User Guide, version 8.00.00RC3**

![The prompt](guide/prompt.png)

## What it is

MMBasic for Windows is the BASIC of the Colour Maximite 2 (CMM2) in a window on your PC. It is made from the same source as the
CMM2's firmware. So the language, the graphics, the sound, the editor and the network commands are the same ones, and a program
written on one runs on the other.

It is one file, `MMBasic.exe`. There is nothing to install, and no other file is needed. It needs 64-bit Windows. It also
runs [on Linux](#on-linux).

You can use it:

- to learn BASIC and write programs for the PC, with graphics and sound in the language itself;
- to write and try programs for a CMM2 on a PC, with a large screen and a proper keyboard;
- to run programs that were written for a CMM2, for many PicoMites, and for the older MMBasic for Windows;
- to run the CMM2's apps: emulators of old computers, games, a word processor, a spreadsheet, a web browser and more.

This guide explains how to run it, what it can do and what is different on a PC. The CMM2's manuals are its manuals for all the rest:

| Manual | |
|---|---|
| **[Colour Maximite 2 User Manual][manual]** | every command, function and option, the editor, graphics, sound, the network |
| **[App User Guide][apps]** | how to start, use and leave each app |
| [MMBasic Threads User Manual][threads] | programs that do several things at once |
| [C Compiler][ccman], [386 PC Emulator][pcman], [The Maximite Orchestra][orch] | three of the apps in full |
| [Loadable Programs][loadable] | writing apps of your own in C |

These links always open the newest version.

- [What it can do](#what-it-can-do)
- [Getting started](#getting-started), and [on Linux](#on-linux)
- [The window](#the-window)
- [The editor and the file manager](#the-editor-and-the-file-manager)
- [Drives and files](#drives-and-files)
- [Programs from other machines](#programs-from-other-machines)
- [Sound, mouse, gamepads and COM ports](#sound-mouse-gamepads-and-com-ports)
- [The network](#the-network)
- [Printing, speech, fonts, SQL, GIT and NN](#printing-speech-fonts-sql-git-and-nn)
- [Apps](#apps)
- [Memory](#memory)
- [Commands that only Windows has](#commands-that-only-windows-has)
- [What is not there](#what-is-not-there)
- [If something goes wrong](#if-something-goes-wrong)
- [Options on the command line](#options-on-the-command-line)
- [Where things are kept](#where-things-are-kept)
- [What has been tested](#what-has-been-tested)

## What it can do

| | |
|---|---|
| **The language** | All of MMBasic 8, as in the [User Manual][manual]: integers, double precision numbers and strings, structures (`TYPE`), SUBs and FUNCTIONs, long strings, regular expressions, JSON, matrix and signal processing (`MATH`), threads, interrupts, structured error handling |
| **Graphics** | The CMM2's modes, 240 x 216 to 1920 x 1080, in 8, 12, 16 or 32-bit colour. Pages, layers and framebuffers, sprites, tile maps, 3D objects, ray casting, turtle graphics, GUI controls. BMP, GIF, JPG and PNG pictures |
| **Sound** | Tones, a sound synthesiser, MIDI, FM, WAV, FLAC, MP3 and MOD files, and speech in six voices |
| **Files** | The PC's own folders and drives, `VAR SAVE`, a file manager with two panels, SQL databases |
| **Input** | Keyboard, mouse, gamepads, and serial devices on COM ports |
| **Network** | Web client and server, TLS, UDP, MQTT, TFTP, NTP, telnet, and `GIT` for GitHub |
| **Printing** | Listings, text and pictures on a network printer |
| **Machine code** | CSUBs made for a CMM2 or a PicoMite run as they are |
| **Apps** | Over 40, from a BBC Micro to a 386 PC |

What it cannot do is work real pins, as a PC has none. See [What is not there](#what-is-not-there).

## Getting started

### Put it in place

1. Put `MMBasic.exe` in any folder and double-click it. It is not a signed program, so Windows may say the first time that it is from
   an unknown publisher. Choose *More info*, then *Run anyway*.
2. If you want the apps, unzip `MMBasic_for_Windows_Programs.zip` into the folder `MMBasic` in your Documents. Make that
   folder if it is not there yet. It is drive `A:`. [Where drive A: is](#where-drive-a-is) tells how to find it, or to use another folder.
3. For the ROMs that some of the emulators need, type `RUN "roms.bas"`. It fetches them from the internet.

That is all. To leave, close the window or type `QUIT`.

### Your first program

At the prompt, type a line and press Enter, and it is done at once:

```
PRINT 22 / 7
```

To write a program, type `EDIT "bounce.bas"` and put this in. You can copy it from here and paste it with Ctrl+V:

```
' A ball that bounces until a key is pressed
Option Explicit
Option Default None
Dim Integer x = 100, y = 100, dx = 5, dy = 4
Mode 1, 16
Page Write 1
Do
  CLS RGB(0, 0, 64)
  Circle x, y, 30, 0, 1, , RGB(YELLOW)
  Text MM.HRes \ 2, 20, "Press any key to stop", "CT", 3, 1, RGB(WHITE), -1
  Page Copy 1 To 0, B
  x = x + dx : If x < 30 Or x > MM.HRes - 30 Then dx = -dx
  y = y + dy : If y < 30 Or y > MM.VRes - 30 Then dy = -dy
Loop Until Inkey$ <> ""
Page Write 0
```

Press F2 to save it and run it. `Page Copy 1 To 0, B` waits for the screen's next frame, so the ball moves at the same speed as on
a CMM2.

![The program in the editor](guide/editor.png)

### The first things to know

| To | Type or press |
|---|---|
| see what is in the folder | `FILES`, or `FM` for the file manager |
| write or change a program | `EDIT "name.bas"` |
| run a program | `RUN "name.bas"`, or F2 in the editor |
| stop a program | Ctrl+C |
| read about a word | `HELP CIRCLE` |
| see the settings | `OPTION LIST` |
| see the memory in use | `MEMORY` |

### Starting a program from Windows

Drop a `.bas` file on `MMBasic.exe`, or name it on the command line. What follows the name is the program's `MM.CMDLINE$`:

```
MMBasic.exe "C:\my programs\clock.bas" 24 hours
```

You can have several MMBasics open together. The first one keeps the options. The others start with a copy of them, and what they
change is not kept.

### On Linux

There is a version of its own for Linux PCs, [MMBasic for Linux][linguide], and it is the one to use there. It needs nothing but its one file, and has the same commands and apps. It is in the
same [release][release] as this one.

`MMBasic.exe` also runs on Linux by means of Wine, as before: `wine MMBasic.exe`. Linux's files are then on drive `Z:`.

## The window

The window is made for the screen it is on, and the picture always fills it in its right shape. A small mode is shown larger:
320 x 240 on a 720-line monitor is 640 x 480. One as large as the screen is shown a little smaller, so that the window still fits. It is
never the whole screen unless you ask for that. You can drag its edges, and its place and size are kept.

| To | Press | or right-click its title |
|---|---|---|
| fill the screen, and go back | Alt+Enter | Full screen |
| go back to the best size | | Best window size |
| copy the picture to the clipboard | Ctrl+Shift+C | Copy picture |
| paste text at the prompt, in `INPUT`, in `AUTOSAVE` and in the editor | Ctrl+V or Shift+Insert | Paste text |
| paste text into a program that reads the keys itself, as if it were typed | Ctrl+Shift+V | |
| stop the program | Ctrl+C | Stop the program |
| get the mouse back from a program that holds it | Ctrl+Alt: press both and let go | |
| reset MMBasic, whatever it is doing, as with the CMM2's reset button | Ctrl+Alt+R | Reset MMBasic |
| see the files | | Open the A: folder |
| close it | Alt+F4 | Close |

Print Screen saves the picture as a file on drive A:, as on the CMM2. If the editor has text that is not saved, closing the window asks
first.

## The editor and the file manager

`EDIT "name.bas"` opens a file. The bottom line of the screen shows the keys:

| Key | |
|---|---|
| F1 | save and leave |
| F2 | save and run |
| Esc | leave without saving; it asks first if there are changes |
| F3, F6 | find; find again |
| F4 | start marking a block; the arrows extend it. F4 again cuts it, F5 copies it |
| F5 or Ctrl+V | paste |
| F7, F8 | replace what was found; do the same again |
| F11 | the manual's text for the word at the cursor |
| F12 | tidy the program's indents |

The editor's clipboard is Windows' own. Text that you cut or copy here can be pasted in Notepad, and the other way round.

To bring in a whole program without the editor, copy its text, type `AUTOSAVE "name.bas"`, paste it with Ctrl+V and press F1. F2 instead of
F1 runs it too.

`FM` is the file manager. It has two panels, each with a folder of its own. It copies, moves, renames and deletes, and opens, runs, plays or
shows a file. F1 there lists its keys. It starts with drive `A:` on the left and `C:` on the right. Press V, or click *V:Drive* at the top, and then a
drive's letter, to show any other drive in the panel you are in. G goes to a folder, and takes a drive too, such as `D:/work`.

## Drives and files

| Drive | What it is |
|---|---|
| `A:` (and `B:`) | the folder `MMBasic` in your Documents. It is made the first time |
| `C:`, `D:` and so on | the PC's own drives, with USB sticks, SD cards and network drives |

So a program for the CMM2, which has its SD card as A:, runs as it is: copy the card's files to `Documents\MMBasic`. File names can be long
and have spaces. As on Windows, capitals make no difference.

MMBasic starts in `A:/`. `OPTION DEFAULT PATH "C:/work"` makes it start in another folder.

To use another drive, type its name in a path, such as `LOAD "D:/work/clock.bas"`, or make it the current one with `DRIVE "D:"`.

### Where drive A: is

It does not matter where `MMBasic.exe` itself is, or from which folder you start it. Drive `A:` is always the folder `MMBasic` inside your Documents, and
MMBasic makes that folder the first time it runs. **Your programs, and the unzipped apps, belong in there.** Copying the zip itself is not enough.

To see it, press the Windows key and R together, type `shell:Personal` and press Enter. Windows opens your Documents. They are often in
`C:\Users\`*you*`\Documents`, but not always: if you have moved your Documents to another disk, or OneDrive keeps them, then drive `A:` is there too, and
nothing of it is on `C:`. A folder called Documents or `MMBasic` that you made somewhere else is not the one that Windows means.

**To use another folder as drive `A:`,** start MMBasic with `-home` and the folder:

```
MMBasic.exe -home "D:\My BASIC"
```

To have it always so, make a shortcut to `MMBasic.exe`. Right-click it, choose *Properties*, and put `-home "D:\My BASIC"` after what is in the box *Target*, with a
space before it. MMBasic then keeps its options and settings in that folder too, and uses nothing in your Documents.

**Take care with `KILL`, `RMDIR` and the file manager's Delete on `C:` and the other drives.** They are real, and do not use the recycle bin.

## Programs from other machines

### From a Colour Maximite 2

Copy the files to `Documents\MMBasic` and run them. `MM.DEVICE$` is `Colour Maximite 2 G3`, so that a program finds what it expects. A program can
tell where it is in this way:

```
If MM.Info$(PLATFORM) = "MMBasic for Windows" Then Print "on a PC" Else Print "on a CMM2"
```

Going the other way, a program written here has the same memory as on a CMM2 G3, so it fits there too, unless you have asked for more (see
[Memory](#memory)).

### From a PicoMite

The language is the same. The display is not: a PicoMite's `MODE` numbers mean other sizes. `OPTION PICOMITE` gives a program the
PicoMite's modes, fonts and colours, and its name in `MM.DEVICE$`:

| | |
|---|---|
| `OPTION PICOMITE HDMI` | a PicoMite with HDMI |
| `OPTION PICOMITE VGA` | a PicoMite with VGA |
| `OPTION PICOMITE PicoMitePC3 RP2350B` | a Pico Computer 3; the names are those that `MM.DEVICE$` gives |
| `OPTION PICOMITE HDMI, 1280x720` | the same, with the PicoMite's resolution |
| `OPTION PICOMITE NONE` | back to the CMM2 |

Typed at the prompt it is kept. In a program it is for that program only. *Running PicoMite Programs* in the [User Manual][manual] has the details. Programs that use the
PicoMite's own hardware, such as `PIO` or an LCD panel, do not run.

With `OPTION PICOMITE` some things are as on a PicoMite here too:

| | |
|---|---|
| **Drive `C:`** | is a folder, `MMBasic C`, beside your `MMBasic` folder. On a PicoMite C: is a USB stick, and a program may delete what is on it. The PC's own `C:` is then `Z:`, or the last letter that is free |
| **Serial ports** | keep the PC's numbers: `COM5` is the PC's COM5. `SETPIN GP1, GP0, COM1` is accepted, so `OPEN "COM1:9600"` opens the PC's COM1 |
| **Bluetooth** | `BLUETOOTH` and its options are accepted and do nothing: Windows looks after Bluetooth |
| **`LOAD` and `SAVE`** | load and save the program in memory, as on a PicoMite |
| **Framebuffers and layers** | work in all five modes |

### From the older MMBasic for Windows

Most run as they are. The changes from versions 5:

- **MODE 19 and 20 are now 21 and 22.** On the CMM2, 19 is a mode of its own.
- **`MM.DEVICE$`** was `MMBasic for Windows`. `MM.INFO$(PLATFORM)` says that now.
- **`GAMEPAD ON`, `OFF`, `VIBRATE` and `STOP`, `GAMEPAD(...)`, `TRON`, `TROFF`, `GUI BEEP`, `PLAY CONVERT`, `MATH(UPSAMPLE ...)`, `CHDIR SEARCH`,
  `OPTION DEFAULT FONT`** and the old `TURTLE DRAW` and `FILL` words still work. `BACKLIGHT` is accepted and does nothing.
- Your programs were in a folder of your choice, and now `A:` is `Documents\MMBasic`. `CHDIR "C:/..."` or `OPTION DEFAULT PATH` goes to the old one.

### CSUBs

CSUBs are ARM machine code inside a program. They run as they are, those made for a CMM2 and those made for a PicoMite, in a program, in a file it
includes or in the library. MMBasic works through their ARM code step by step. One made for a CMM2 was 2.5 to 6 times as fast as the same work in
BASIC, and one made for a PicoMite about as fast as BASIC or slower. If a CSUB does something that isn't possible here, the program stops with an
error that gives its name and the place in its code. Ctrl+C stops one that never ends.

## Sound, mouse, gamepads and COM ports

- **Sound** goes to the PC's usual output. All the CMM2's `PLAY` commands work: WAV, FLAC, MP3, MOD, MIDI and OPL, TTS, SOUND, BBC.
- **The mouse** is the CMM2's: `GUI CURSOR`, `DEVICE(MOUSE ...)`, `CONTROLLER MOUSE` and the interrupts. A game that turns with the mouse, and so keeps
  putting it back in the middle, holds the pointer inside the window. **Ctrl+Alt** (press both and let go) or Alt+Tab frees it. Click the
  picture to give it back. A line on the picture says so when a program takes the mouse.
- **Gamepads**: Xbox pads, and USB PlayStation, Nintendo and other pads, with the CMM2's `GAMEPAD` commands and `DEVICE(GAMEPAD ...)`. MMBasic says so when one is
  plugged in, with its channel.
- **COM ports**: `OPEN "COM6:115200" AS #1` is the PC's own COM6. `LIST COM PORTS` shows what there is, and `COMPORT(6)` is 1 if there is a COM6.

## The network

The PC is on the network already, so `OPTION WIFI` is not needed and `WEB CONNECT` succeeds at once. Everything in the [User Manual][manual]'s chapter on the network
works: `WEB TCP` client and server, `TRANSMIT`, `TLS`, `UDP`, `MQTT`, `TFTP`, `NTP`, `PING`, `SCAN`, and `OPTION TELNET CONSOLE`. This fetches a page:

```
Option Explicit
Option Default None
Dim Integer reply(2000)
Dim String nl = Chr$(13) + Chr$(10)
Dim String ask = "GET / HTTP/1.1" + nl + "Host: example.com" + nl + "Connection: close" + nl + nl
WEB OPEN TCP CLIENT "example.com", 80
WEB TCP CLIENT REQUEST ask, reply()
WEB CLOSE TCP CLIENT
Print LGetStr$(reply(), 1, 200)
```

- The first time a program opens a server, Windows' firewall asks whether to allow it. Programs on the same PC can reach it even if you say
  no. Others on your network cannot.
- Setting `TIME$` or `DATE$`, or `WEB NTP`, sets MMBasic's clock and not the PC's.

## Printing, speech, fonts, SQL, GIT and NN

On the CMM2 these need files on the SD card. Here they are inside the exe:

| | |
|---|---|
| `PLAY TTS "Hello"` | speech, with six voices |
| `LOAD FONT` of a `.ttf` file | TrueType fonts. Four DejaVu fonts are in the exe |
| `SQL` | SQLite databases |
| `GIT` | keeps a folder in step with a repository on GitHub |
| `NN` | runs neural networks |
| `OPEN "LPT1:"` | a printer on the network, by `printer.app` |

If drive A: has a file of the same name, such as `A:/ttf/DejaVuSans.ttf`, that one is used.

## Apps

The CMM2's apps are made for Windows too, from the same source. They are in `MMBasic_for_Windows_Programs.zip`, with the files they need. The
**[App User Guide][apps]** has a chapter on each, and `README.txt` in the zip a few lines. Most are started from their own folder (`CHDIR` first):

```
CHDIR "A:/nes"
RUN "nes.app"
```

![Plumb, a puzzle game](guide/plumb.png)

| Folder | What it is |
|---|---|
| **Computers and consoles** | |
| `ace`, `spectrum`, `zx81` | Jupiter Ace; ZX Spectrum 48K and 128K; Sinclair ZX81 and ZX80 |
| `atom`, `electron`, `bbc` | Acorn Atom, Electron, BBC Micro Model B and Master 128 |
| `c64`, `amiga` | Commodore 64 with its disk drive; Amiga 500 |
| `atari800`, `atarist` | Atari 400/800, XL/XE and 5200; Atari ST |
| `apple2`, `cpc`, `dragon`, `msx`, `trs80` | Apple //e; Amstrad CPC; Dragon 32 and 64; MSX and MSX2; TRS-80 Models I, III and 4 |
| `nes`, `gameboy` | NES; Game Boy and Game Boy Color |
| `pc386`, `cpm` | a 386 PC that runs DOS and Windows 3.1; CP/M 2.2 with its tools |
| **Games** | |
| `plumb` | Plumb, a puzzle game in rooms where any wall can be the floor |
| `Doom`, `heretic`, `hexen`, `quake` | the originals: Doom, Heretic and Quake with their free or shareware data, Hexen with its demo's (`roms.bas`) or your own |
| `quest` | ScummVM, with three free adventure games |
| **Work and tools** | |
| `wordgrinder`, `scim` | a word processor; a spreadsheet |
| `browser`, `radio`, `curl` | a web browser; internet radio and podcasts; curl |
| `orchestra` | The Maximite Orchestra, a band that plays your songs |
| `cc`, `micropython.app` | a C compiler, which compiles MMBasic programs too; MicroPython |
| `sql`, `git`, `nn`, `tts`, `ttf`, `printer` | databases, GitHub, neural networks, speech, fonts and printing: examples and programs |
| `zip`, `vt100` | zip, unzip, gzip and tar; a VT100 terminal for a COM port |

![The Maximite Orchestra](guide/orchestra.png)

- **Use these apps, not a CMM2's own.** An app made for the CMM2 is ARM machine code, and stops with *This program is for the CMM2, not MMBasic for
  Windows*. All the other files (games, ROMs, disks, settings) are the same for both.
- `roms.bas` fetches the ROMs that it can. The Amiga needs a Kickstart ROM and disks of your own, and the Game Boy your own games.
- They run at their machine's own speed, not faster.
- `RUN "prog.c"` compiles a C program with `A:/cc/cc.app` and runs it with `mmbrun.app`, which must be in the same folder. The compiler makes bytecode here
  and ARM code on a CMM2, so copy the `.c` file from one to the other, not the `.bc`.
- In MicroPython, `@micropython.native` is taken as plain Python. `viper` and `asm_thumb`, which are for ARM code, are refused. The pins in `machine` can be
  used in a program, but they do nothing.
- These have no Windows build: **zeptoforth**, a Forth written in ARM machine code, and the two that drive a radio chip, **bt** and **wifi**.

To write apps of your own, use the Windows SDK, `tools/sdk` in the source. A program that sets the CMM2's display, DMA2D, timer or random number
registers itself, or has ARM instructions in its C, needs no change.

## Memory

A program has what a CMM2 G3 gives it: the same heap, the same number of variables, the same size of program. One that runs here has room on the
CMM2 too.

For programs that are only for the PC, type:

```
OPTION MEMORY LARGE
```

| | CMM2 G3 | LARGE |
|---|---|---|
| memory for arrays and variables | about 15.5 MB | 512 MB, or as many as you say: `OPTION MEMORY LARGE, 100` (16 to 1024) |
| a program | 516 KB | 16 MB |
| global variables | 1,024 | 16,384 |
| SUBs and FUNCTIONs | the CMM2's | 8,192 |
| files open | the CMM2's | 127 |

MMBasic restarts with it, and it is kept. `OPTION MEMORY CMM2` goes back. `MM.INFO(OPTION MEMORY)` tells a program which it has. `MMBasic.exe -large` does it for
one run.

## Commands that only Windows has

They are recognised only where a program would otherwise stop with an error. A CMM2 program that has a SUB called `Quit`, or an array called
`gamepad()`, keeps its own.

| | |
|---|---|
| `SYSTEM command$` | runs a Windows command and shows what it prints |
| `SYSTEM command$, s$` | puts what it prints in a string, or in a long string if you give an integer array |
| `SYSTEM "notepad &"` | starts a program and leaves it running |
| `QUIT` | closes MMBasic |
| `RESTART` | starts MMBasic again |
| `CONSOLE ...` | prints as `PRINT` does, on the console only |
| `LIST COM PORTS`, `COMPORT(n)` | the PC's COM ports; is there a port n |
| `CHDIR DEFAULT`, `OPTION DEFAULT PATH p$` | go to the folder MMBasic starts in; set it (`""` for `A:/`) |
| `OPTION MEMORY LARGE [, megabytes]`, `OPTION MEMORY CMM2` | see [Memory](#memory) |
| `MODE 21 [, 8 or 16]`, `MODE 22` | 1920 x 1000; 480 x 320 |
| `MODE -n` | mode n on the whole screen, until the next `MODE` or the end of the program |
| `MM.INFO$(ENVVAR name$)` | one of Windows' environment variables |
| `MM.INFO(FAST TIME)` | a counter for short times, as in the older version |
| `TCP CLIENT name$, port`, `TCP SEND s$`, `TCP RECEIVE s$`, `TCP CLOSE` | the older version's network commands. `WEB TCP` does more |
| `GETIP$(name$)` | the address of a computer |

## What is not there

- **The CMM2's pins.** `SETPIN`, `PIN()`, `I2C`, `SPI`, `PWM`, `CAN`, `ADC`, `DAC`, the sensors and the rest stop a program with *Not available on Windows*. Programs
  that use them can still be written, edited and listed here.
- **CSUBs that drive pins,** wait for a pin's interrupt or program the flash themselves have nothing to work with here.
- **`BLUETOOTH`.** Pair a keyboard or a speaker with Windows itself.
- **`OPTION COMPILE`** does nothing. A PC is fast enough.
- **The CMM2's speed.** Things take the time a PC takes. A program that waits with an empty loop, and not with `PAUSE`, `TIMER` or a frame wait, runs far too fast.

## If something goes wrong

| What you see | What to do |
|---|---|
| Windows says the publisher is unknown | *More info*, then *Run anyway*. The exe is not signed |
| *Not available on Windows* | the program uses a CMM2's pins or other hardware. See [What is not there](#what-is-not-there) |
| *This program is for the CMM2, not MMBasic for Windows* | the `.app` came from a CMM2's card. Take the one in `MMBasic_for_Windows_Programs.zip` |
| *Could not find the file* | the program expects to be started from its folder: `CHDIR` to it first |
| an emulator asks for a ROM | `RUN "roms.bas"`, or see its chapter in the [App User Guide][apps] |
| no sound | MMBasic plays to Windows' default output. Check which one that is, and the volume mixer |
| nobody else can reach your web server | allow MMBasic in Windows' firewall |
| a program does not stop with Ctrl+C | it has turned the key off. Close the window |
| the options are in a muddle | close MMBasic and delete `flash.bin` (see [Where things are kept](#where-things-are-kept)). Your programs are not touched, but the flash slots are lost |

## Options on the command line

They come before the program's name, if there is one.

| | |
|---|---|
| `-home folder` | this folder is drive A:, and the options and settings are kept in it. A way to carry it all on a USB stick |
| `-large [megabytes]` | as `OPTION MEMORY LARGE`, for this run |
| `-mute` | no sound |
| `-console` | no window of its own: the CMM2's serial console, in the command window it was started from. `-console -window` has both |
| `-port n` | the serial console is a telnet port on this PC |
| `-local` | only programs on this PC can reach its servers, and the firewall does not ask |
| `-background` | the window does not come to the front. Pasting is off |
| `-gdi` | MMBasic draws the window without the graphics card. It does so by itself if Direct2D, Windows' way to the card, does not start |
| `-wav file` | the sound is written to a file too |
| `-log file` | notes for finding faults |

## Where things are kept

| | |
|---|---|
| your programs | `Documents\MMBasic` |
| the options and the flash slots | `flash.bin` in `%LOCALAPPDATA%\MMBasic` |
| the variables of `VAR SAVE` | `vars.bin` there |
| the window's place, the memory and the starting folder | `settings.txt` there |

To remove MMBasic, delete the exe and those two folders. Nothing is put in the registry.

The licences of all that is in the exe are in it too: `LIST "A:/licences.txt"`. Those of the apps are in `licences` in the programs zip.

## What has been tested

This is a release candidate. It passes the conformance suite of the CMM2 and the PicoMite, but for the checks that need pins, which were left out.
The CMM2's own programs with recorded output, its editor scripts, and its network tests have been run on it, and every app has been started.

So far that was on one PC with Windows 11. These have not been tried yet: Windows 10, other PCs, and playing with Xbox and PlayStation pads. If something
does not work, say what you typed, what you got and which Windows you have. Starting with `-log notes.txt` makes a file that helps.

[linguide]: https://github.com/UKTailwind/MMBasic-for-Windows/blob/main/MMBasic_for_Linux_Guide.md
[release]: https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest
[manual]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_User_Manual.pdf
[apps]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_App_User_Guide.pdf
[threads]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/MMBasic_Threads_User_Manual.pdf
[ccman]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_C_Compiler.pdf
[pcman]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_386_PC_Emulator.pdf
[loadable]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_Loadable_Programs.pdf
[orch]: https://github.com/UKTailwind/CMM2V1.5/releases/tag/orchestra
