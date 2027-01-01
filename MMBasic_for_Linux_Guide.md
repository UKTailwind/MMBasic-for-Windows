# MMBasic for Linux

**User Guide, version 8.00.00RC2**

![The prompt](guide/linux_prompt.png)

## What it is

MMBasic for Linux is the BASIC of the Colour Maximite 2 (CMM2) in a window on your PC. It is made from the same source as the
CMM2's firmware. So the language, the graphics, the sound, the editor and the network commands are the same ones, and a program
written on one runs on the other.

It is one file, `mmbasic`. There is nothing to install, and no other file is needed. It needs:

- a PC with a 64-bit Intel or AMD processor, made in about 2009 or later. A version for the Raspberry Pi is in testing;
- a Linux from 2022 or later, such as Linux Mint 21, Ubuntu 22.04, Debian 12 or Fedora 36, or anything newer than those.

You can use it:

- to learn BASIC and write programs for the PC, with graphics and sound in the language itself;
- to write and try programs for a CMM2 on a PC, with a large screen and a proper keyboard;
- to run programs that were written for a CMM2, for many PicoMites, and for MMBasic for Windows;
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
- [Getting started](#getting-started)
- [The window](#the-window)
- [The editor and the file manager](#the-editor-and-the-file-manager)
- [Drives and files](#drives-and-files)
- [Programs from other machines](#programs-from-other-machines)
- [Sound, mouse and gamepads](#sound-mouse-and-gamepads)
- [Serial ports](#serial-ports)
- [The network](#the-network)
- [Printing, speech, fonts, SQL, GIT and NN](#printing-speech-fonts-sql-git-and-nn)
- [Apps](#apps)
- [Memory](#memory)
- [Commands that a CMM2 does not have](#commands-that-a-cmm2-does-not-have)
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
| **Input** | Keyboard, mouse, gamepads, and serial devices on USB |
| **Network** | Web client and server, TLS, UDP, MQTT, TFTP, NTP, telnet, and `GIT` for GitHub |
| **Printing** | Listings, text and pictures on a network printer |
| **Machine code** | CSUBs made for a CMM2 or a PicoMite run as they are |
| **Apps** | Over 40, from a BBC Micro to a 386 PC |

What it cannot do is work real pins, as a PC has none. See [What is not there](#what-is-not-there).

## Getting started

### Put it in place

Everything is in one file, `MMBasic_for_Linux_PC.tar.gz`: MMBasic, and all the apps. Download it. Then open a terminal and type this line, or copy and paste it:

```
tar xzf ~/Downloads/MMBasic_for_Linux_PC.tar.gz -C ~ && ~/mmbasic/mmbasic -menu
```

That is all. MMBasic is now in the desktop's menu, under *Programming*. To leave it, close the window or type `QUIT`.

What the line does:

- It puts MMBasic in a new folder, `mmbasic`, in your home folder, with this guide.
- It puts the apps in the folder `MMBasic` in your Documents. That folder is MMBasic's drive `A:`.
- It adds MMBasic to the menu. Nothing else on the computer is changed.

If your browser saves downloads somewhere other than `Downloads`, name that folder instead. Without a terminal, extract the file into your home folder with the file manager,
then open the folder `mmbasic` and double-click the file `mmbasic`. If you are asked, choose *Run*.

For the ROMs that some of the emulators need, type `RUN "roms.bas"` in MMBasic. It fetches them from the internet.

**A newer version** goes in with the same line. It replaces the files that came with MMBasic, so save a program of ours that you have changed under a name of your own. Your other files
stay. `MMBasic_for_Linux_PC_program_only.tar.gz` is much smaller and has MMBasic without the apps.

If your desktop has another language, its folder for documents has another name, such as `Dokumente`. The apps are then in `Documents/MMBasic` in your home folder all the same, and MMBasic
uses that folder.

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

![The program in the editor](guide/linux_editor.png)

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

### Starting a program from Linux

Name it on the command line, with its Linux path. What follows the name is the program's `MM.CMDLINE$`:

```
~/mmbasic/mmbasic ~/programs/clock.bas 24 hours
```

You can have several MMBasics open together. The first one keeps the options. The others start with a copy of them, and what they
change is not kept.

## The window

The window is made for the screen it is on, and the picture always fills it in its right shape. A small mode is shown larger:
320 x 240 on a 720-line monitor is 640 x 480. One as large as the screen is shown a little smaller, so that the window still fits. It is
never the whole screen unless you ask for that. You can drag its edges, and its place and size are kept.

| To | Press |
|---|---|
| fill the screen, and go back | Alt+Enter |
| go back to the best size, after dragging the edges | Ctrl+Alt+Enter |
| copy the picture to the clipboard | Ctrl+Shift+C |
| paste text at the prompt, in `INPUT`, in `AUTOSAVE` and in the editor | Ctrl+V or Shift+Insert |
| paste text into a program that reads the keys itself, as if it were typed | Ctrl+Shift+V |
| stop the program | Ctrl+C |
| get the mouse back from a program that holds it | Ctrl+Alt: press both and let go |
| reset MMBasic, whatever it is doing, as with the CMM2's reset button | Ctrl+Alt+R |
| close it | Alt+F4 |

If the editor has text that is not saved, closing the window asks first.

Over a remote desktop MMBasic works, but moving pictures are jerky: the network does not carry every frame.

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

The editor's clipboard is the desktop's own. Text that you cut or copy here can be pasted in the desktop's text editor, and the other way round.

To bring in a whole program without the editor, copy its text, type `AUTOSAVE "name.bas"`, paste it with Ctrl+V and press F1. F2 instead of
F1 runs it too.

`FM` is the file manager. It has two panels, each with a folder of its own. It copies, moves, renames and deletes, and opens, runs, plays or
shows a file. F1 there lists its keys.

## Drives and files

| Drive | What it is |
|---|---|
| `A:` (and `B:`) | the folder `MMBasic` in your Documents. It is made the first time |
| `C:` | all of the computer's files. Your home folder is `C:/home/`*you* |
| `D:` and so on | USB sticks and other disks that the desktop has opened, each with its letter for as long as MMBasic runs |

So a program for the CMM2, which has its SD card as A:, runs as it is: copy the card's files to `Documents/MMBasic`. File names can be long
and have spaces. To Linux `Test.txt` and `TEST.TXT` are two names. In MMBasic capitals make no difference, as on a CMM2, and either finds the file.

MMBasic starts in `A:/`. `OPTION DEFAULT PATH "C:/home/`*you*`/work"` makes it start in another folder.

**Take care with `KILL`, `RMDIR` and the file manager's Delete on `C:`.** They are real, and do not use the wastebasket. Linux stops them only on files that
are not yours.

## Programs from other machines

### From a Colour Maximite 2

Copy the files to `Documents/MMBasic` and run them. `MM.DEVICE$` is `Colour Maximite 2 G3`, so that a program finds what it expects. A program can
tell where it is in this way:

```
If MM.Info$(PLATFORM) = "MMBasic for Linux" Then Print "on Linux" Else Print "somewhere else"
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
| **Drive `C:`** | is a folder, `MMBasic C`, beside your `MMBasic` folder. On a PicoMite C: is a USB stick, and a program may delete what is on it. The computer's own files are then on `Z:`, or the last letter that is free |
| **Serial ports** | keep the numbers they have here (see [Serial ports](#serial-ports)). `SETPIN GP1, GP0, COM1` is accepted, and `OPEN "COM1:9600"` opens the PC's COM1 |
| **Bluetooth** | `BLUETOOTH` and its options are accepted and do nothing: the desktop looks after Bluetooth |
| **`LOAD` and `SAVE`** | load and save the program in memory, as on a PicoMite |
| **Framebuffers and layers** | work in all five modes |

### From MMBasic for Windows

BASIC programs run as they are, and so does everything they load. Three things differ:

- **Paths with a drive.** `A:` is the same. `C:` is Linux's files here, so a path such as `C:/Users/...` is not found.
- **`SYSTEM`** runs Linux's commands, not Windows'.
- **Apps.** A `.app` file is made for one system: use the one that came with MMBasic for Linux.

Programs for the older versions, 5.07 and before, also meet the changes that the [guide for Windows][winguide] lists.

### CSUBs

CSUBs are ARM machine code inside a program. They run as they are, those made for a CMM2 and those made for a PicoMite, in a program, in a file it
includes or in the library. MMBasic works through their ARM code step by step. One made for a CMM2 is usually a few times as fast as the same work in
BASIC, and one made for a PicoMite about as fast as BASIC or slower. If a CSUB does something that isn't possible here, the program stops with an
error that gives its name and the place in its code. Ctrl+C stops one that never ends.

## Sound, mouse and gamepads

- **Sound** goes to the output that is chosen in the desktop's sound settings. All the CMM2's `PLAY` commands work: WAV, FLAC, MP3, MOD, MIDI and OPL, TTS,
  SOUND, BBC.
- **The mouse** is the CMM2's: `GUI CURSOR`, `DEVICE(MOUSE ...)`, `CONTROLLER MOUSE` and the interrupts. A game that turns with the mouse, and so keeps
  putting it back in the middle, holds the pointer inside the window. **Ctrl+Alt** (press both and let go) or Alt+Tab frees it. Click the
  picture to give it back. A line on the picture says so when a program takes the mouse.
- **Gamepads**: Xbox, PlayStation, Nintendo and other USB pads, with the CMM2's `GAMEPAD` commands and `DEVICE(GAMEPAD ...)`. MMBasic says so when one is
  plugged in, with its channel.

## Serial ports

Linux gives serial ports names, and MMBasic gives each a number. `LIST COM PORTS` shows both, and `COMPORT(4)` is 1 if there is a COM4.

| In MMBasic | In Linux | What it is |
|---|---|---|
| `COM1`, `COM2` | `/dev/ttyS0`, `/dev/ttyS1` | sockets on the PC itself |
| `COM4`, `COM5` ... | `/dev/ttyUSB0`, `/dev/ttyUSB1` ... | USB to serial adapters: CH340, FTDI, CP210x, PL2303 |
| `COM21`, `COM22` ... | `/dev/ttyACM0`, `/dev/ttyACM1` ... | boards that are a serial port themselves: a PicoMite, an Arduino |
| `COM41` and on | the other `/dev/ttyS` | more of the PC's own |

So `OPEN "COM21:115200" AS #1` opens the first PicoMite that is plugged in.

Linux lets only members of the group `dialout` use them. If MMBasic says *this user may not use serial ports*, type this in a terminal, once. Then log out and in again:

```
sudo adduser $USER dialout
```

## The network

The PC is on the network already, so `OPTION WIFI` is not needed and `WEB CONNECT` succeeds at once. Everything in the [User Manual][manual]'s chapter on the network
works: `WEB TCP` client and server, `TRANSMIT`, `TLS`, `UDP`, `MQTT`, `TFTP`, `NTP`, `PING`, `SCAN`, and `OPTION TELNET CONSOLE`. This fetches a page:

```
Option Explicit
Option Default None
Dim Integer reply(2000)
Dim String nl = Chr$(13) + Chr$(10)
Dim String ask = "GET / HTTP/1.1" + nl + "Host: example.com" + nl
ask = ask + "Connection: close" + nl + nl
WEB OPEN TCP CLIENT "example.com", 80
WEB TCP CLIENT REQUEST ask, reply()
WEB CLOSE TCP CLIENT
Print LGetStr$(reply(), 1, 200)
```

- **Servers need a port of 1024 or higher.** Linux keeps the lower ones for its administrator. So give a web server one such as
  `OPTION TCP SERVER PORT 8080`. `OPTION TELNET CONSOLE ON` and `OPTION TFTP ON` cannot work, as their ports are 23 and 69: MMBasic says that the port cannot be
  opened. For telnet, start MMBasic with `-port 2323` instead. That is for programs on this PC.
- If the PC's firewall is on, it must let the port in before others on your network can reach a server. On Mint and Ubuntu that is `sudo ufw allow 8080/tcp`. It is off
  there unless you have turned it on.
- `WEB SCAN` needs NetworkManager, which most desktops use.
- Setting `TIME$` or `DATE$`, or `WEB NTP`, sets MMBasic's clock and not the PC's.

## Printing, speech, fonts, SQL, GIT and NN

On the CMM2 these need files on the SD card. Here they are inside the program:

| | |
|---|---|
| `PLAY TTS "Hello"` | speech, with six voices |
| `LOAD FONT` of a `.ttf` file | TrueType fonts. Four DejaVu fonts are in the program |
| `SQL` | SQLite databases |
| `GIT` | keeps a folder in step with a repository on GitHub |
| `NN` | runs neural networks |
| `OPEN "LPT1:"` | a printer on the network, by `printer.app` |

If drive A: has a file of the same name, such as `A:/ttf/DejaVuSans.ttf`, that one is used.

## Apps

The CMM2's apps are made for Linux too, from the same source. They come with it, with the files they need. The
**[App User Guide][apps]** has a chapter on each, and `README.txt` on drive `A:` a few lines. Most are started from their own folder (`CHDIR` first):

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
| `zip`, `vt100` | zip, unzip, gzip and tar; a VT100 terminal for a serial port |

![The Maximite Orchestra](guide/orchestra.png)

- **Use these apps, not a CMM2's or those for Windows.** Any other stops with a message such as *This program is for the CMM2, not MMBasic for
  Linux*. All the other files (games, ROMs, disks, settings) are the same for all.
- `roms.bas` fetches the ROMs that it can. The Amiga needs a Kickstart ROM and disks of your own, and the Game Boy your own games.
- They run at their machine's own speed, not faster.
- `RUN "prog.c"` compiles a C program with `A:/cc/cc.app` and runs it with `mmbrun.app`, which must be in the same folder. The compiler makes bytecode here
  and ARM code on a CMM2, so copy the `.c` file from one to the other, not the `.bc`.
- In MicroPython, `@micropython.native` is taken as plain Python. `viper` and `asm_thumb`, which are for ARM code, are refused. The pins in `machine` can be
  used in a program, but they do nothing.
- These are not made for a PC: **zeptoforth**, a Forth written in ARM machine code, and the two that drive a radio chip, **bt** and **wifi**.

To write apps of your own, use `tools/sdk` in the source, with the computer's own C compiler, gcc. A program that sets the CMM2's display, DMA2D, timer or random number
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

MMBasic restarts with it, and it is kept. `OPTION MEMORY CMM2` goes back. `MM.INFO(OPTION MEMORY)` tells a program which it has. `mmbasic -large` does it for
one run.

## Commands that a CMM2 does not have

They are recognised only where a program would otherwise stop with an error. A CMM2 program that has a SUB called `Quit`, or an array called
`gamepad()`, keeps its own.

| | |
|---|---|
| `SYSTEM command$` | runs a Linux command and shows what it prints |
| `SYSTEM command$, s$` | puts what it prints in a string, or in a long string if you give an integer array |
| `SYSTEM "xed &"` | starts a program and leaves it running |
| `QUIT` | closes MMBasic |
| `RESTART` | starts MMBasic again |
| `CONSOLE ...` | prints as `PRINT` does, on the console only |
| `LIST COM PORTS`, `COMPORT(n)` | the PC's serial ports; is there a port n |
| `CHDIR DEFAULT`, `OPTION DEFAULT PATH p$` | go to the folder MMBasic starts in; set it (`""` for `A:/`) |
| `OPTION MEMORY LARGE [, megabytes]`, `OPTION MEMORY CMM2` | see [Memory](#memory) |
| `MODE 21 [, 8 or 16]`, `MODE 22` | 1920 x 1000; 480 x 320 |
| `MODE -n` | mode n on the whole screen, until the next `MODE` or the end of the program |
| `MM.INFO$(ENVVAR name$)` | one of Linux's environment variables |
| `MM.INFO(FAST TIME)` | a counter for short times, as in MMBasic for Windows |
| `TCP CLIENT name$, port`, `TCP SEND s$`, `TCP RECEIVE s$`, `TCP CLOSE` | the old MMBasic for Windows' network commands. `WEB TCP` does more |
| `GETIP$(name$)` | the address of a computer |

## What is not there

- **The CMM2's pins.** `SETPIN`, `PIN()`, `I2C`, `SPI`, `PWM`, `CAN`, `ADC`, `DAC`, the sensors and the rest stop a program with *Not available on Linux*. Programs
  that use them can still be written, edited and listed here.
- **CSUBs that drive pins,** wait for a pin's interrupt or program the flash themselves have nothing to work with here.
- **`BLUETOOTH`.** Pair a keyboard or a speaker in the desktop's own settings.
- **`OPTION COMPILE`** does nothing. A PC is fast enough.
- **The CMM2's speed.** Things take the time a PC takes. A program that waits with an empty loop, and not with `PAUSE`, `TIMER` or a frame wait, runs far too fast.

## If something goes wrong

| What you see | What to do |
|---|---|
| a double-click does nothing, or opens the file as text | it is not marked as a program. Right-click it, *Properties*, *Permissions*, and tick *Allow executing file as program* |
| `GLIBC_2.35' not found` in the terminal | this Linux is from before 2022 |
| *There is no desktop to open a window on* | it was started over ssh or without a desktop. In a terminal it then works without a window |
| *Not available on Linux* | the program uses a CMM2's pins or other hardware. See [What is not there](#what-is-not-there) |
| *This program is for the CMM2, not MMBasic for Linux*, or the same of Windows | use the `.app` that came with MMBasic for Linux |
| *Could not find the file* | the program expects to be started from its folder: `CHDIR` to it first |
| an emulator asks for a ROM | `RUN "roms.bas"`, or see its chapter in the [App User Guide][apps] |
| no sound | see which output is chosen in the desktop's sound settings, and how loud |
| *this user may not use serial ports* | see [Serial ports](#serial-ports) |
| *Port 80 cannot be opened* | use one of 1024 or higher. See [The network](#the-network) |
| the picture is wrong or black | start it with `~/mmbasic/mmbasic -software`, which does without the graphics card. Please report it |
| a program does not stop with Ctrl+C | it has turned the key off. Ctrl+Alt+R resets MMBasic |
| the options are in a muddle | close MMBasic and delete `flash.bin` (see [Where things are kept](#where-things-are-kept)). Your programs are not touched, but the flash slots are lost |

## Options on the command line

They come before the program's name, if there is one.

| | |
|---|---|
| `-home folder` | this folder is drive A:, and the options and settings are kept in it. A way to carry it all on a USB stick |
| `-large [megabytes]` | as `OPTION MEMORY LARGE`, for this run |
| `-mute` | no sound |
| `-console` | no window of its own: the CMM2's serial console, in the terminal it was started from. `-console -window` has both |
| `-port n` | the serial console is a telnet port on this PC |
| `-local` | only programs on this PC can reach its servers |
| `-background` | the window does not come to the front. Pasting is off |
| `-software` | MMBasic draws the window without the graphics card. It does so by itself if the card cannot be used |
| `-wav file` | the sound is written to a file too |
| `-log file` | notes for finding faults |
| `-menu`, `-nomenu` | puts MMBasic in the desktop's menu, or takes it out, and does nothing else |

## Where things are kept

| | |
|---|---|
| your programs | `Documents/MMBasic` |
| the options and the flash slots | `flash.bin` in `.local/share/mmbasic` in your home folder |
| the variables of `VAR SAVE` | `vars.bin` there |
| the window's place, the memory and the starting folder | `settings.txt` there |

To remove MMBasic, type `~/mmbasic/mmbasic -nomenu`. Then delete the folder `mmbasic` in your home folder, and the folder `mmbasic` in `.local/share` there. Folders whose name begins with a
dot are hidden: Ctrl+H shows them in the file manager. `Documents/MMBasic` has your own programs as well as the apps, so look through it before you delete anything there.

The licences of all that is in the program are in it too: `LIST "A:/licences.txt"`. Those of the apps are in the folder `licences` on drive `A:`.

## What has been tested

This is a release candidate. On a PC with Linux Mint 27 (Cinnamon, NVIDIA card):

- 1,775 checks of the conformance suite of the CMM2 and the PicoMite were run, and all but two passed. Those two are of the neural networks, and expect a CMM2's
  speed and memory. The checks that need pins were left out.
- Every app was started.
- The sound, the keyboard, the mouse and a PlayStation 3 gamepad were tried by hand.

The same checks gave the same result on Ubuntu 26.04, in Windows' own Linux (WSL).

These have not been tried yet: other kinds of Linux and other desktops, versions older than those two, serial devices on USB, USB sticks, and printing. If something
does not work, say what you typed, what you got and which Linux you have. Starting with `-log notes.txt` makes a file that helps.

[manual]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_User_Manual.pdf
[apps]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_App_User_Guide.pdf
[threads]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/MMBasic_Threads_User_Manual.pdf
[ccman]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_C_Compiler.pdf
[pcman]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_386_PC_Emulator.pdf
[loadable]: https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_Loadable_Programs.pdf
[orch]: https://github.com/UKTailwind/CMM2V1.5/releases/tag/orchestra
[winguide]: https://github.com/UKTailwind/MMBasic-for-Windows/blob/main/MMBasic_for_Windows_Guide.md
