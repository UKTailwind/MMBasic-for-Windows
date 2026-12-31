# MMBasic for Windows

The BASIC of the Colour Maximite 2, in a window on your PC. One file, `MMBasic.exe`: nothing to install.

![The prompt](guide/prompt.png)

- **The same MMBasic as the Colour Maximite 2 (CMM2)**, version 8, made from the same source: graphics, sprites, sound, the editor, threads, SQL, the network.
- **Runs programs for the CMM2 as they are**, many for the PicoMite, and those for the older MMBasic for Windows.
- **Runs the CMM2's apps**: emulators from a ZX81 to an Amiga and a 386 PC, games, a word processor, a spreadsheet, a web browser, a C compiler and more.
- **Uses the PC's own** drives, sound, gamepads, mouse, COM ports and network.

Real pins, `I2C`, `SPI` and the like are not there, as a PC has none.

## Get it

From the [latest release](https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest):

| File | |
|---|---|
| `MMBasic.exe` | all of MMBasic. Double-click it |
| `MMBasic_for_Windows_Programs.zip` | the apps, with the files they need. Unzip it into `Documents\MMBasic` |
| `MMBasic_for_Windows_Guide.pdf` | the guide |

It needs 64-bit Windows, and has been tried on Windows 11. The exe is not signed, so the first time Windows may warn of an unknown publisher: *More info*, then *Run anyway*.

This is a release candidate, 8.00.00RC2. Please report what does not work in [Issues](https://github.com/UKTailwind/MMBasic-for-Windows/issues).

## Manuals

| | |
|---|---|
| [MMBasic for Windows User Guide](MMBasic_for_Windows_Guide.md) | how to start it, what it can do, what is different on a PC |
| [Colour Maximite 2 User Manual](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_User_Manual.pdf) | every command and function |
| [App User Guide](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_App_User_Guide.pdf) | how to use each app |
| [How it is made](SOURCE.md) | the source, building it, and the tests |

## Licence

MMBasic is copyright Geoff Graham, Peter Mather and Gerry Allardice, under the terms in [LICENSE](LICENSE). The libraries in it have their own, all in
[data/licences.txt](data/licences.txt). Each app has its own too, many of them the GNU GPL: the programs zip has them in `licences`, and its `README.txt` says where
the source of each is.
