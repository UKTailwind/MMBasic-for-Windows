# MMBasic for Linux 8.00.00RC2, the first release candidate

**https://github.com/UKTailwind/MMBasic-for-Windows/releases/tag/v8.00.00RC2**

MMBasic now runs on Linux PCs, as a program of Linux's own. Wine is no longer needed. It is the Colour Maximite 2's MMBasic in a window on your PC: the same language, graphics, sound, editor and network commands. There is nothing to install.

It needs a 64-bit Intel or AMD PC made in about 2009 or later, and a Linux from 2022 or later, such as Linux Mint 21 or Ubuntu 22.04.

The same release has RC2 of MMBasic for Windows, which has a post of its own.

## One source for Linux, Windows and the real CMM2

This is not a separate MMBasic. About 98% of its code is the same as in MMBasic for Windows, and most of that is the CMM2's own firmware. Only the parts that talk to Linux are new: the window, sound, files, serial ports and the network.

So fixes in one end up in the other. The Linux and Windows versions will both be kept current, along with the CMM2.

## Getting started on Linux

Everything is in one file, with over 40 of the CMM2's apps. Download **MMBasic_for_Linux_PC.tar.gz**, open a terminal and paste this line:

```
tar xzf ~/Downloads/MMBasic_for_Linux_PC.tar.gz -C ~ && ~/mmbasic/mmbasic -menu
```

MMBasic is then in the menu, under Programming. Its programs are in the folder MMBasic in your Documents, which is its drive A:. Then try this:

```
PLAY TTS "Hello from Linux"
```

Start an app from its own folder:

```
CHDIR "A:/plumb"
RUN "plumb.app"
```

Some of the emulators need ROMs, and this fetches them:

```
RUN "A:/roms.bas"
```

**MMBasic_for_Linux_Guide.pdf** has the rest. It is also in the folder mmbasic.

## What it can do

- **Programs for the CMM2 run as they are,** CSUBs too, unless they work real pins. Many PicoMite programs run with OPTION PICOMITE.
- **Programs for MMBasic for Windows run too,** unless they use Windows' own paths or commands.
- **The apps are all there:** emulators from the ZX81 to the Amiga and the Atari ST, Doom and Quake, a word processor, a spreadsheet, a web browser, internet radio, a C compiler and MicroPython.
- **The window fits your monitor.** Alt+Enter fills the screen, and goes back. Ctrl+Alt+R resets MMBasic, like the button on a CMM2.

## What to watch for

- **There are no pins.** SETPIN, PIN, I2C, SPI, PWM and the like stop a program with "Not available on Linux".
- **Serial ports have numbers.** A USB adapter is COM4 and up, and a PicoMite on USB is COM21 and up. LIST COM PORTS shows them. Linux may want you to join the group dialout first: the guide has the command.
- **Servers need a port of 1024 or higher,** because Linux keeps the lower ones for itself. Use OPTION TCP SERVER PORT 8080, for example.
- **Use the apps that come with it,** not those from a CMM2 or from Windows. The games, ROMs, disks and settings are the same files on all of them.
- **KILL and the file manager's Delete are real on C:,** which is all of the computer's files. They do not use the wastebasket.

## Raspberry Pi

A version for the Raspberry Pi is in testing. It adds I/O on the 40-pin connector, with the CMM2's pin numbers and commands. I will announce it soon.

## Testing

I have tried it on one PC, with Linux Mint 27. 1,775 checks of the conformance suite were run there, and all but two passed. Those two are of the neural networks, and expect a CMM2's speed and memory. The checks that need pins were left out. Every app was started, and I tried the sound, keyboard, mouse and a PlayStation 3 gamepad by hand.

It has not been tried on any other kind of Linux, except Ubuntu inside Windows, nor with serial devices on USB, USB sticks or a printer. So I would like to hear how it does on yours.

Please report problems here, or as an issue at https://github.com/UKTailwind/MMBasic-for-Windows/issues. Say what you typed, what you got, and which Linux you have.
