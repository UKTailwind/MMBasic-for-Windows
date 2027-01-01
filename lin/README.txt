MMBasic for Linux, for PCs with a 64-bit Intel or AMD processor
===============================================================

To start it
  Unpack this file where you like (your home folder will do), open the folder
  "mmbasic" and double-click the file mmbasic in it. If you are asked, choose Run.

To have it in the menu
  Open a terminal in the folder "mmbasic" and type

      ./mmbasic -menu

  MMBasic is then in the menu under Programming, with its icon. Nothing else is
  installed, and  ./mmbasic -nomenu  takes it out again.

Your programs
  Drive A: is the folder MMBasic in your Documents. MMBasic makes it the first
  time. To add the games, emulators and other programs, unpack
  MMBasic_for_Linux_PC_Programs.zip into that folder.

If it is stuck
  Ctrl+Alt+R resets MMBasic. Ctrl+Alt frees the mouse if a game holds it.

To use a serial port (COM1: and so on), such as a CMM2's console
  Linux lets only members of the group dialout have them. Type this once, then
  log out and in again:

      sudo adduser $USER dialout

To remove it
  ./mmbasic -nomenu , and delete the folder "mmbasic". Your programs in
  Documents/MMBasic stay until you delete them yourself. MMBasic's saved options
  are in the folder .local/share/mmbasic in your home folder.
