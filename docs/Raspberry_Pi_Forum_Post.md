# MMBasic for the Raspberry Pi, 8.00.00RC3

**https://github.com/UKTailwind/MMBasic-for-Windows/releases/tag/v8.00.00RC3**

MMBasic now runs on the Raspberry Pi 3, 4 and 5, and it works the pins of the 40-pin connector. It is the Colour Maximite 2's MMBasic in a window on the Pi's desktop: the same language, graphics, sound, editor and network commands, and over 40 of its apps.

The CMM2's connector was designed to follow the Pi's. So the pins have the same numbers on both, and many programs that use them need no change.

## Installing it

You need a Raspberry Pi 3, 4 or 5 with the 64-bit Raspberry Pi OS, of 2023 (Bookworm) or later, and its desktop. Save your work in other programs, open a terminal on the Pi, and paste this line:

```
curl -fsSL https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest/download/install_pi.sh | sudo bash
```

It does everything. It fetches MMBasic and its apps from GitHub, puts MMBasic in the menu under Programming, sets the Pi up for the pins, and restarts it. The same line brings a newer version later.

Its programs are in the folder MMBasic in your Documents, which is its drive A:.

## What works on the pins

- **Inputs and outputs:** SETPIN, PIN, PORT, PULSE, interrupts, and counting pulses, frequency and period.
- **PWM and servos** on pins 12, 22, 29, 36 and 31.
- **I2C and SPI,** two of each, and the serial port COM1 on pins 8 and 10.
- **Sensors:** the DS18B20 with TEMPR or ONEWIRE, the DHT11 and DHT22 with HUMID, the HC-SR04 with DISTANCE.
- **Infra-red remotes** with IR, on pin 32.
- **WS2812 lamps** with BITBANG WS2812, on a Pi 5 only.

Linux does other things while your program runs, and that can spoil the timing of a sensor or a servo. So the installer allows MMBasic to work in real time for these moments. With an oscilloscope on a Pi 4, the pulses for a servo were never more than about 0.01 ms too long, with the Pi at rest or busy.

## Two examples to start with

```
RUN "A:/examples/enviro_phat.bas"
```

This shows everything that Pimoroni's Enviro pHAT measures: temperature, pressure, light, movement, compass and voltages.

```
RUN "A:/examples/lcd_4inch.bas"
```

This is a small paint program for Waveshare's 4inch RPi LCD (A), a display with touch.

## Before you connect anything

- **The pins are for 3.3 V only.** A CMM2's inputs stand 5 V. A Pi's do not, and 5 V damages the Pi.
- **Switch the Pi off** before you connect or remove anything.
- **There are no analogue inputs,** because a Pi has none. A converter chip on I2C or SPI does that work.

**MMBasic_for_Linux_Guide.pdf** has a chapter on the Pi: each pin and what it is for, how to wire the sensors, and what the installer sets and how to undo it. It is also in the folder mmbasic.

## One source for all of them

This is not a separate MMBasic. Nearly all of its code is the same as in MMBasic for Windows and for Linux PCs, and most of that is the CMM2's own firmware. So fixes in one end up in the others, and all of them will be kept current.

## What has been tested

I have run it on a Pi 3, a Pi 4 and a Pi 5. On each of them it passed the conformance suite, all the apps ran, and I tried a DS18B20, a DHT11 or DHT22, a servo, the Enviro pHAT, the 4-inch display and the sound by hand. On a Pi 3 a few of the heaviest emulators are slower than they should be.

An infra-red remote was tried on the Pi 4 and 5, the HC-SR04 on the Pi 3 and 4, and a GPS on the Pi 4. Not tried yet: real WS2812 lamps (only their signal was measured), several servos at once, and any other Pi.

Please report problems here, or as an issue at https://github.com/UKTailwind/MMBasic-for-Windows/issues. Say what you typed, what you got, which Pi you have, and what is connected to it.
