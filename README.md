# MMBasic for Windows, Linux and the Raspberry Pi

The BASIC of the Colour Maximite 2, in a window on your PC or Raspberry Pi. One file, `MMBasic.exe` on Windows and `mmbasic` on Linux: nothing to install.

![The prompt](guide/prompt.png)

- **The same MMBasic as the Colour Maximite 2 (CMM2)**, version 8, made from the same source: graphics, sprites, sound, the editor, threads, SQL, the network.
- **Runs programs for the CMM2 as they are**, many for the PicoMite, and those for the older MMBasic for Windows.
- **One source** for Windows, Linux and the CMM2's own firmware. What is corrected in one is corrected in the others.
- **Runs the CMM2's apps**: emulators from a ZX81 to an Amiga and a 386 PC, games, a word processor, a spreadsheet, a web browser, a C compiler and more.
- **Uses the PC's own** drives, sound, gamepads, mouse, serial ports and network.
- **On a Raspberry Pi 3, 4 or 5 it works the 40-pin connector** too, with the CMM2's commands and pin numbers: inputs and outputs, `PWM`, servos, `I2C`, `SPI`, `COM1`, sensors, infra-red remotes.

On a PC, real pins, `I2C`, `SPI` and the like are not there, as it has none.

## Get it

From the [latest release](https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest):

| For Windows | |
|---|---|
| `MMBasic.exe` | all of MMBasic. Double-click it |
| `MMBasic_for_Windows_Programs.zip` | the apps, with the files they need. Unzip it into `Documents\MMBasic` |
| `MMBasic_for_Windows_Guide.pdf` | the guide |

| For Linux PCs | |
|---|---|
| `MMBasic_for_Linux_PC.tar.gz` | MMBasic, the apps and the guide in one file |
| `MMBasic_for_Linux_PC_program_only.tar.gz` | MMBasic alone, for those who have the apps |
| `MMBasic_for_Linux_Guide.pdf` | the guide |

On Linux, one line in a terminal puts it all in place and in the menu:

```
tar xzf ~/Downloads/MMBasic_for_Linux_PC.tar.gz -C ~ && ~/mmbasic/mmbasic -menu
```

It needs a 64-bit Intel or AMD PC of about 2009 or later, and a Linux from 2022 or later, such as Linux Mint 21 or Ubuntu 22.04. It has been tried on Linux Mint 27.

| For a Raspberry Pi 3, 4 or 5 | |
|---|---|
| `install_pi.sh` | does it all: see the line below |
| `MMBasic_for_Raspberry_Pi.tar.gz` | MMBasic, the apps, two examples for the pins and the guide in one file |
| `MMBasic_for_Raspberry_Pi_program_only.tar.gz` | MMBasic alone, for those who have the apps |
| `MMBasic_for_Linux_Guide.pdf` | the guide: it has a chapter on the Pi and its pins |

It needs the 64-bit Raspberry Pi OS from 2023 (Bookworm) or later. Nothing has to be downloaded first. This line in a terminal on the Pi fetches MMBasic with all its apps, puts it in the menu, sets the Pi up for the pins and restarts it:

```
curl -fsSL https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest/download/install_pi.sh | sudo bash
```

The pins are for 3.3 V only. Unlike a CMM2's, they do not stand 5 V: that damages the Pi.

On Windows it needs a 64-bit one, and has been tried on Windows 11. The exe is not signed, so the first time Windows may warn of an unknown publisher: *More info*, then *Run anyway*.

This is a release candidate, 8.00.00RC3. Please report what does not work in [Issues](https://github.com/UKTailwind/MMBasic-for-Windows/issues).

## Manuals

| | |
|---|---|
| [MMBasic for Windows User Guide](MMBasic_for_Windows_Guide.md), [MMBasic for Linux User Guide](MMBasic_for_Linux_Guide.md) | how to start it, what it can do, what is different on a PC |
| [Colour Maximite 2 User Manual](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_User_Manual.pdf) | every command and function |
| [App User Guide](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_App_User_Guide.pdf) | how to use each app |
| [How it is made](SOURCE.md) | the source, building it, and the tests |

## Licence

MMBasic is copyright Geoff Graham, Peter Mather and Gerry Allardice, under the terms in [LICENSE](LICENSE). The libraries in it have their own, all in
[data/licences.txt](data/licences.txt). Each app has its own too, many of them the GNU GPL: they come with the apps, in `licences`, and the apps' `README.txt` says where
the source of each is.
