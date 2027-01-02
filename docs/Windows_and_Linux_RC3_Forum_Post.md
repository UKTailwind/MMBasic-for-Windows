# MMBasic for Windows and Linux 8.00.00RC3

**https://github.com/UKTailwind/MMBasic-for-Windows/releases/tag/v8.00.00RC3**

The third release candidate of MMBasic for Windows and for Linux PCs is on GitHub. It corrects a fault that could empty a file, and the file manager now reaches every drive of the PC.

The same release has the first MMBasic for the Raspberry Pi, which has a post of its own.

## How to update from RC2

- **Windows:** put the new MMBasic.exe in place of the old one.
- **Linux:** download MMBasic_for_Linux_PC_program_only.tar.gz, open a terminal and paste this line:

```
tar xzf ~/Downloads/MMBasic_for_Linux_PC_program_only.tar.gz -C ~
```

The apps are those of RC2, except for three. The Amiga and the BBC Micro emulators use less of the processor, and the Game Boy emulator has the newest version of its engine, pico-gameboy 3.4.9. To have those as well, take **MMBasic_for_Windows_Programs.zip** and unzip it into the folder MMBasic in your Documents, or on Linux take the large file MMBasic_for_Linux_PC.tar.gz. Your options, programs, ROMs and saved games stay as they are. If you have changed one of the BASIC programs that came with the apps, save it under another name first.

If you are new to it, the guide for your system tells you how to start: **MMBasic_for_Windows_Guide.pdf** or **MMBasic_for_Linux_Guide.pdf**.

## Corrected

- **Copying a file onto itself by its other name emptied it.** Drive A: is also a folder on one of the PC's drives, so the same file has two names, such as A:/test.bas and C:/Users/you/Documents/MMBasic/test.bas. COPY and the file manager now refuse to do this. RC1 and RC2 both had this fault, so please update.
- **OPTION COMPILE ON** could crash MMBasic. It is now ignored, because programs here do not need it.
- **WEB TCP READ** ended a server's program if a request was longer than the array. Now the array gets what it can hold.
- **WEB MQTT CONNECT** says at once if the name is not found.
- **TFTP** with very large blocks wrote wrong bytes.
- **PRINT** lost count of the column if a function in the same line changed the font.
- **The links inside the guides' PDFs** now work.

## New

- **The file manager reaches every drive,** USB sticks and network drives too. Press V, or click V:Drive at the top, and choose a letter. Or press G and type a path, such as D:/work.
- **The guides say where drive A: is.** It is the folder MMBasic in the Documents folder that Windows or Linux uses for you, wherever that is. If you have moved your Documents to another disk, drive A: is there too. To use another folder, start MMBasic with -home and the folder:

```
MMBasic.exe -home "D:\My BASIC"
```

## What to watch for

- **The file manager can now delete on every drive.** Delete is real there, and does not use the recycle bin. Folders that Windows or Linux protects stay protected.
- **The apps are for one system only.** Those from a CMM2, from Windows and from Linux are not exchangeable. The games, ROMs, disks and settings are the same files on all of them.

## Testing

The conformance suite, about 1,700 checks, passed on Windows 11 and on Ubuntu inside Windows, and every app was started from the new downloads. I would still like to hear from anyone with Windows 10, or with a Linux other than Mint.

Please report problems here, or as an issue at https://github.com/UKTailwind/MMBasic-for-Windows/issues. Say what you typed, what you got, and which Windows or Linux you have.
