# MMBasic for Windows 8.00.00RC1, the first release candidate of version 8

**https://github.com/UKTailwind/MMBasic-for-Windows/releases/tag/v8.00.00RC1**

The first release candidate of version 8 of MMBasic for Windows is on GitHub. It is the Colour Maximite 2's MMBasic in a window on your PC, made from the same source as the CMM2's firmware. It takes over from the old MMBasic for Windows, version 5. It is one file, MMBasic.exe. There is nothing to install and no other file is needed. It needs 64-bit Windows.

## What it can do

- **All of MMBasic 8.** The language, graphics, sound, editor, file manager and HELP are the CMM2's own.
- **Programs for the CMM2 run as they are,** CSUBs too, unless they work real pins. Copy the files from your SD card to the folder MMBasic in your Documents. That is drive A:.
- **Over 40 of the CMM2's apps,** built for Windows: emulators from the ZX81 to the Amiga and the Atari ST, Doom and Quake, a word processor, a spreadsheet, a web browser, internet radio, a C compiler and MicroPython.
- **Many PicoMite programs run too.** OPTION PICOMITE HDMI, for example, gives a program the PicoMite's modes, fonts and colours.
- **The network.** Web client and server, TLS, MQTT, UDP, TFTP, telnet and GIT use the PC's own connection. OPTION WIFI is not needed.
- **Speech, TrueType fonts, SQL and neural networks** work without any other files.
- **The window fits your monitor.** Small modes are shown larger, and 1920x1080 a little smaller. Alt+Enter fills the screen, and goes back.
- **The same memory as a CMM2 Generation 3,** so that what runs here has room there. OPTION MEMORY LARGE gives a program up to 1 GB instead.
- **It runs on Linux too,** with Wine, on a PC with an Intel or AMD processor. The guide says how.

## Getting started

Put MMBasic.exe in any folder and double-click it. It is not a signed program, so Windows may say the first time that it is from an unknown publisher. Choose "More info" and then "Run anyway". Then try this:

```
PLAY TTS "Hello from Windows"
```

For the apps, unzip **MMBasic_for_Windows_Programs.zip** into the folder MMBasic in your Documents (make it, if it is not there yet). Some of the emulators need ROMs, and this fetches them:

```
RUN "roms.bas"
```

Start an app from its own folder:

```
CHDIR "A:/nes"
RUN "nes.app"
```

**MMBasic_for_Windows_Guide.pdf** has the rest: what is different on a PC, the commands that only Windows has, and links to the CMM2's manuals.

## If you use the old MMBasic for Windows

Most programs run as they are. What has changed:

- **MODE 19 and MODE 20 are now 21 and 22,** because 19 is a mode of its own on the CMM2.
- **MM.DEVICE$ is the CMM2's.** MM.INFO$(PLATFORM) now gives "MMBasic for Windows".
- **MMBasic starts in A:/,** which is the folder MMBasic in your Documents. OPTION DEFAULT PATH makes it start in another folder, such as the one with your old programs.

## What to watch for

- **There are no pins.** SETPIN, PIN, I2C, SPI, PWM and the like stop a program with "Not available on Windows". COM ports do work: OPEN "COM6:115200" AS #1 is the PC's own COM6.
- **Use the apps in the new zip,** not those on a CMM2's SD card. The games, ROMs, disks and settings are the same files on both.
- **KILL and the file manager's Delete are real on C:,** and do not use the recycle bin.
- **Some of it is newer than the CMM2's manuals.** This version is made from what will be the CMM2's RC8. Printing with OPEN "LPT1:", TrueType fonts, and the ZX81 and Game Boy emulators are not in the manuals until that is out. The links in the guide always open the newest ones.
- **A program that waits with an empty loop** runs far too fast on a PC. Use PAUSE or TIMER.

## Tested

1,768 checks of the conformance suite were run, and all but two passed. Those two are of the neural networks, and expect a CMM2's speed and memory. The checks that need pins were left out. Every app in the zip has been started. I have tried the sound, the keyboard, the mouse and a plain USB gamepad by hand.

That was all on one PC, with Windows 11. It has not been tried on Windows 10 or on any other PC, nor with an Xbox or PlayStation gamepad. On Linux, with Wine 10 on Ubuntu, the suite gave the same result but for the TFTP server, whose port Linux does not allow, and every app started. The sound and gamepads have not been tried there. So I would like to hear how it does on yours, and above all if Windows will not run it at all.

Please report problems here, or as an issue at https://github.com/UKTailwind/MMBasic-for-Windows/issues. Say what you typed, what you got, and which Windows you have.
