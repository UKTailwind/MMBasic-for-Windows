MMBasic for the Raspberry Pi 3, 4 and 5, with the 64-bit Raspberry Pi OS
========================================================================

To put it in place, or a newer one in its place
  Open a terminal and type this line. It fetches everything, sets the Pi up for
  the pins, and restarts it:

curl -fsSL https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest/download/install_pi.sh | sudo bash

  For a Pi without the internet, with this file in Downloads:

      tar xzf ~/Downloads/MMBasic_for_Raspberry_Pi.tar.gz -C ~ && sudo ~/mmbasic/install

  MMBasic is then in the desktop's menu, under Programming, and its programs are
  in the folder MMBasic in your Documents, which is its drive A:.

  What the installer sets on the Pi: real-time for programs that use the pins,
  the serial port COM1 on pins 8 and 10, and Linux's fast SPI for displays.
      ~/mmbasic/install check         shows how everything stands
      sudo ~/mmbasic/install undo     puts the Pi's settings back as they were

To start one of the games or emulators
      CHDIR "A:/plumb"
      RUN "plumb.app"
  The ROMs that some of the emulators need come with   RUN "A:/roms.bas"

If it is stuck
  Ctrl+Alt+R resets MMBasic. Ctrl+Alt frees the mouse if a game holds it.

The pins of the 40-pin connector
  They have the CMM2's numbers, which are also their places on the connector:
  SETPIN 12, DOUT is pin 12. They are for 3.3 V only. Unlike a CMM2's, they do
  not stand 5 V: that damages the Pi. There are no analogue inputs.
  A servo goes on pin 12, 22, 29, 36 or 31: see "Servos and PWM" in the guide.
  Two examples:
      RUN "A:/examples/enviro_phat.bas"     Pimoroni's Enviro pHAT
      RUN "A:/examples/lcd_4inch.bas"       Waveshare's 4inch RPi LCD (A), with touch

To remove it
  Type   sudo ~/mmbasic/install undo
  then   ~/mmbasic/mmbasic -nomenu   and delete the folder mmbasic. Your programs
  in Documents/MMBasic stay until you delete them yourself. MMBasic's saved
  options are in the folder .local/share/mmbasic in your home folder.
