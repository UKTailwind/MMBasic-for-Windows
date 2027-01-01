# MMBasic for Windows 8.00.00RC2

**https://github.com/UKTailwind/MMBasic-for-Windows/releases/tag/v8.00.00RC2**

The second release candidate of MMBasic for Windows is on GitHub. It corrects the faults found in RC1. Thank you to everyone who tried RC1 and reported what went wrong.

## How to update

Please take both files, as every app has been built again:

- **MMBasic.exe:** put it in place of the old one.
- **MMBasic_for_Windows_Programs.zip:** unzip it into the folder MMBasic in your Documents, over what is there.

Your options, programs, ROMs and the games you saved in the emulators stay as they are. If you have changed one of the BASIC programs that came in the zip, save it under another name first.

If you are new to it, put MMBasic.exe in any folder and double-click it. There is nothing to install. It is not a signed program, so Windows may say the first time that it is from an unknown publisher. Choose "More info" and then "Run anyway". **MMBasic_for_Windows_Guide.pdf** has the rest.

## Corrected

- **The spreadsheet** locked MMBasic up when you left it, and got accented letters wrong.
- **Ctrl+Alt+R,** the reset key, now gets you out of that kind of lock-up too.
- **VAR SAVE** did not keep its variables when MMBasic was closed. Now it does, as on a CMM2. So programs that keep high scores or settings that way now find them again.
- **The web browser** could crash while it read a page.
- **The same letter twice in quick succession** could lose one of the two, when the keys came from another program or a remote desktop.
- **AUTOSAVE** saved text as one long line if its lines ended with CR alone.
- **An app could leave numbers with a decimal comma** on a PC set to German, French and so on.
- **POLYGON** with an array of colours was nearly black with OPTION LEGACY.
- **The window** had the wrong size after full screen, if the MODE had changed meanwhile.

## New

- **OPTION PICOMITE is much closer to a real PicoMite:** its colours, MAP, BLIT buffers, SAVE IMAGE, LOAD, SAVE, FILES, RUN and messages, and FRAMEBUFFER and layers in modes 4 and 5. Drive C: is then a folder of its own, because on a PicoMite it is a USB stick.
- **Tabs follow OPTION TAB** on LPT1:, the console and Telnet, and OPTION TAB 10 is allowed.
- **LIST ALL on LPT1:** heads its pages with the name of what it lists.
- **FILES** no longer shows MMBasic's own settings files.
- **A server says so** if its port cannot be opened.
- **Programs that only wait for a key** use less of the processor.

It is made from the source of the CMM2's RC8, with the corrections made there since.

## What to watch for

- **If you go back to RC1** after you have saved OPTION TAB 10, RC1 takes the options for damaged and resets them all.
- **The apps are for Windows only.** Those from a CMM2's SD card do not run here, and these do not run there. The games, ROMs, disks and settings are the same files on both.

## MMBasic for Linux

There is now an MMBasic for Linux too, in the same release, so Wine is no longer needed. It shares about 98% of its code with this one, and both will be kept current. It has a post of its own.

## Testing

1,783 checks of the conformance suite were run, and all but two passed. They are the same two as in RC1, of the neural networks, and expect a CMM2's speed and memory. The checks that need pins were left out. Every app in the zip has been started.

That was all on one PC, with Windows 11. I would still like to hear from anyone with Windows 10.

Please report problems here, or as an issue at https://github.com/UKTailwind/MMBasic-for-Windows/issues. Say what you typed, what you got, and which Windows you have.
