The third release candidate, and the first with a version for the **Raspberry Pi 3, 4 and 5**, which works the pins of the 40-pin connector too.

## What to download

| For Windows | |
|---|---|
| **MMBasic.exe** | all of MMBasic. Nothing to install: double-click it |
| **MMBasic_for_Windows_Programs.zip** | the apps, with the files they need. Unzip it into the folder `MMBasic` in your Documents, which is drive A: |
| **MMBasic_for_Windows_Guide.pdf** | how to start it, what it can do, what is different on a PC |

| For Linux PCs | |
|---|---|
| **MMBasic_for_Linux_PC.tar.gz** | MMBasic, all the apps and the guide in one file |
| **MMBasic_for_Linux_PC_program_only.tar.gz** | MMBasic alone, for those who have the apps already |
| **MMBasic_for_Linux_Guide.pdf** | the guide |

| For a Raspberry Pi 3, 4 or 5 | |
|---|---|
| **install_pi.sh** | fetches and sets up everything: see the line below |
| **MMBasic_for_Raspberry_Pi.tar.gz** | the same by hand, for a Pi without the internet: MMBasic, all the apps, two examples for the pins and the guide in one file |
| **MMBasic_for_Raspberry_Pi_program_only.tar.gz** | MMBasic alone, for those who have the apps already |
| **MMBasic_for_Linux_Guide.pdf** | the guide: it has a chapter on the Pi and its pins |

**If you have RC2,** MMBasic alone is enough: MMBasic.exe, or the *program only* file for a Linux PC. Of the apps only three are new: the Amiga and the BBC Micro emulators use less of the processor, and the Game Boy has the newest version of its engine. They come with the large files. Your options, programs, ROMs and the games saved in the emulators stay as they are.

On a Linux PC this line puts everything in place, and MMBasic in the menu under Programming:

```
tar xzf ~/Downloads/MMBasic_for_Linux_PC.tar.gz -C ~ && ~/mmbasic/mmbasic -menu
```

On a Raspberry Pi it is this one, and nothing has to be downloaded first. It fetches MMBasic with all its apps, puts it in the menu, sets the Pi up for the pins and restarts it:

```
curl -fsSL https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest/download/install_pi.sh | sudo bash
```

- Windows: 64-bit. The exe is not signed, so the first time Windows may warn of an unknown publisher: *More info*, then *Run anyway*.
- Linux: a 64-bit Intel or AMD PC of about 2009 or later, and a Linux from 2022 or later, such as Linux Mint 21 or Ubuntu 22.04.
- Raspberry Pi: the 64-bit Raspberry Pi OS with its desktop, from 2023 (Bookworm) or later.

For everything else, the CMM2's manuals: the [User Manual](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_User_Manual.pdf) and the [App User Guide](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_App_User_Guide.pdf).

## New

- **MMBasic for the Raspberry Pi.** The same MMBasic as on Linux PCs, with the CMM2's commands and pin numbers for the connector: inputs and outputs, interrupts, counting, `PWM`, `SERVO`, `PULSE`, `I2C`, `SPI`, `COM1`, `TEMPR`, `ONEWIRE`, `HUMID`, `DISTANCE`, `IR` and more. Two examples come with it: Pimoroni's Enviro pHAT, and Waveshare's 4-inch display with touch.
- **The file manager reaches every drive of the PC.** Press V, or click *V:Drive*, and choose a letter. G takes a path on any drive, such as `D:/work`.
- **The guides tell where drive A: is,** and how to put it in another folder or on another disk.

## Corrected since RC2

- **Copying a file onto itself by its other name emptied it.** Drive A: is also a folder on a drive of the PC, so the same file has two names. `COPY` and the file manager now refuse it. RC1 had this fault too.
- **`OPTION COMPILE ON`** could crash MMBasic. It is now taken and ignored, as programs here do not need it.
- **Sound** is sent to the computer a little further ahead on Linux, so that it does not break up.
- **The network:** a request longer than the array ended a server's program in `WEB TCP READ`; a length that the array does not have is an error in `WEB TCP SEND`; `WEB MQTT CONNECT` reports a name that is not found at once; files by TFTP with very large blocks had wrong bytes.
- **Names of files and networks** are printed without control characters.
- **`PRINT`** kept the wrong column after a function in the same line had changed the font.
- **The Game Boy emulator** has pico-gameboy 3.4.9. A few unusual cartridges now start, and one that asks for a clock register that there is not no longer spoils the memory.
- The links inside the guides' PDFs work.

It is made from the source of the CMM2's 8.00.00RC8, with its corrections since then.

## What to know

- **The Pi's pins are for 3.3 V only.** Unlike a CMM2's, they do not stand 5 V: that damages the Pi. There are no analogue inputs. Please read *Before you connect anything* in the guide.
- On a PC, real pins, `I2C`, `SPI`, `PWM` and so on stop a program with *Not available on Windows*, or *on Linux*.
- Apps are made for one system: those for a CMM2, Windows, a Linux PC and a Raspberry Pi are not exchangeable. Their games, disks and settings are.
- **If you go back to RC1** after you have saved `OPTION TAB 10`, RC1 takes the options for damaged and resets them all.
- It passes the conformance suite, about 1,700 checks, on Windows 11, on Linux in Windows (WSL) and on a Raspberry Pi 5; on a Pi 3 and a Pi 4 an earlier build of this version did. RC2 was tried on a PC with Linux Mint 27.
- On a Pi 3 a few of the heaviest emulators do not reach their full speed.

Please report what does not work in Issues, with what you typed, what you got, and which Windows, Linux or Pi you have.
