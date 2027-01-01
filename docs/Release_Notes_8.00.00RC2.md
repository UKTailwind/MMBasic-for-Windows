The second release candidate. It corrects the faults found in RC1, and MMBasic now runs on Linux too, as a program of Linux's own.

## What to download

| For Windows | |
|---|---|
| **MMBasic.exe** | all of MMBasic. Nothing to install: double-click it |
| **MMBasic_for_Windows_Programs.zip** | the apps, with the files they need. Unzip it into the folder `MMBasic` in your Documents, which is drive A: |
| **MMBasic_for_Windows_Guide.pdf** | how to start it, what it can do, what is different on a PC |

If you have RC1, take both the exe and the zip. Every app has been built again. Your options, programs, ROMs and the games saved in the emulators stay as they are.

| For Linux PCs | |
|---|---|
| **MMBasic_for_Linux_PC.tar.gz** | MMBasic, all the apps and the guide in one file |
| **MMBasic_for_Linux_PC_program_only.tar.gz** | MMBasic alone, for those who have the apps already |
| **MMBasic_for_Linux_Guide.pdf** | the guide |

On Linux this line puts everything in place, and MMBasic in the menu under Programming:

```
tar xzf ~/Downloads/MMBasic_for_Linux_PC.tar.gz -C ~ && ~/mmbasic/mmbasic -menu
```

The Windows version needs 64-bit Windows. The exe is not signed, so the first time Windows may warn of an unknown publisher: *More info*, then *Run anyway*.
The Linux version needs a 64-bit Intel or AMD PC of about 2009 or later, and a Linux from 2022 or later, such as Linux Mint 21 or Ubuntu 22.04.

For everything else, the CMM2's manuals: the [User Manual](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_User_Manual.pdf) and the [App User Guide](https://github.com/UKTailwind/CMM2V1.5/releases/latest/download/Colour_Maximite_2_App_User_Guide.pdf).

## New

- **MMBasic for Linux.** About 98% of its code is the Windows version's, and most of that is the CMM2's. Wine is no longer needed.
- **`OPTION PICOMITE` is much closer to a PicoMite:** its colours, `MAP`, `BLIT` buffers, `SAVE IMAGE`, `LOAD`, `SAVE`, `FILES`, `RUN` and messages, and `FRAMEBUFFER` and layers in modes 4 and 5. Drive `C:` is then a folder of its own, because on a PicoMite it is a USB stick.
- **Tabs follow `OPTION TAB`** on `LPT1:`, the console and Telnet, and `OPTION TAB 10` is allowed.
- `LIST ALL` on `LPT1:` heads its pages with the name of what it lists.
- `FILES` no longer shows MMBasic's own settings files. A server says so if its port cannot be opened.
- The source is that of the CMM2's 8.00.00RC8, with its corrections since then.

## Corrected since RC1

- **The spreadsheet `scim`** locked MMBasic up when you left it, and got accented letters wrong.
- **Ctrl+Alt+R** now resets MMBasic even when it waits for Windows and nothing else answers.
- **The same letter twice in quick succession** could lose one of the two, when the keys came from another program or a remote desktop.
- **`VAR SAVE`** did not keep its variables when MMBasic was closed. Now it does, as on a CMM2. What RC1 saved with it is gone.
- **The web browser** could crash while it read a page.
- **An app could leave numbers with a decimal comma** on a PC set to German, French and so on.
- **`AUTOSAVE`** saved text as one long line if its lines ended with CR alone.
- **`POLYGON`** with an array of colours was nearly black with `OPTION LEGACY`.
- **The window** had the wrong size after full screen, if the `MODE` had changed meanwhile.
- Programs that only wait for a key use less of the processor.
- Under Wine: serial ports have Linux's names, and a change of mode no longer prints an error.

## What to know

- Real pins, `I2C`, `SPI`, `PWM` and so on stop a program with *Not available on Windows*, or *on Linux*.
- **If you go back to RC1** after you have saved `OPTION TAB 10`, RC1 takes the options for damaged and resets them all.
- Apps are made for one system: those for a CMM2, for Windows and for Linux are not exchangeable. Their games, disks and settings are.
- The Windows version has been tried on Windows 11. The Linux version has been tried on one PC with Linux Mint 27, and in Windows' own Linux.
- On both, 1,775 checks of the conformance suite were run, and on Windows 8 more for TFTP. All but two passed: those are of the neural networks, and expect a CMM2's speed and memory.
- A version for the Raspberry Pi 4 and 5, with I/O on the 40-pin connector, is in testing. Its source is here, but there is no download yet.

Please report what does not work in Issues, with what you typed, what you got, and which Windows or Linux you have.
