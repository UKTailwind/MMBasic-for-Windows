MMBasic for Linux, for PCs with a 64-bit Intel or AMD processor
===============================================================

To put it in place
  Open a terminal and type this line:

      tar xzf ~/Downloads/MMBasic_for_Linux_PC.tar.gz -C ~ && ~/mmbasic/mmbasic -menu

  MMBasic is then in the desktop's menu, under Programming, and its programs are
  in the folder MMBasic in your Documents, which is its drive A:. Nothing else on
  the computer is changed. Without the menu, double-click the file mmbasic in the
  folder mmbasic in your home folder.

To start one of the games or emulators
      CHDIR "A:/plumb"
      RUN "plumb.app"
  The ROMs that some of the emulators need come with   RUN "A:/roms.bas"

If it is stuck
  Ctrl+Alt+R resets MMBasic. Ctrl+Alt frees the mouse if a game holds it.

To use a serial port (COM1: and so on), such as a CMM2's console
  Linux lets only members of the group dialout have them. Type this once, then
  log out and in again:

      sudo adduser $USER dialout

To remove it
  Type   ~/mmbasic/mmbasic -nomenu   and delete the folder mmbasic. Your programs
  in Documents/MMBasic stay until you delete them yourself. MMBasic's saved
  options are in the folder .local/share/mmbasic in your home folder.
