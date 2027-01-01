#!/bin/bash
# MMBasic on a Raspberry Pi, set up in one step:   sudo ~/mmbasic/install
#   ~/mmbasic/install check         shows how everything stands, and changes nothing
#   sudo ~/mmbasic/install undo     puts the Pi's settings back as they were before
# What it sets is the list in Show, below. What was there before is noted in $KEPT, once, so that undo can put it back.
R=${MMBASIC_TEST_ROOT:-}                        # (a folder in place of /, for its own test)
LIMITS=$R/etc/security/limits.d/mmbasic.conf; KEPT=$R/var/lib/mmbasic-setup; MODEL=$R/proc/device-tree/model
HERE=$(cd "$(dirname "$0")" && pwd); ME=${SUDO_USER:-$(id -un)}
GROUPS_WANTED="gpio i2c spi dialout"

rc() { raspi-config nonint "$@"; }              # (the Pi's own settings program; to it 0 is on and 1 is off)
yes() { [ "$1" = 0 ] && echo yes || echo no; }
realtime() { grep -qs '^@gpio.*rtprio' "$LIMITS"; echo $?; }
missing() { local g; for g in $GROUPS_WANTED; do getent group $g > /dev/null && ! id -nG "$ME" | tr ' ' '\n' | grep -qx $g && echo -n "$g "; done; }
Show() {
    echo "  real-time for the pins (sensors, servos)        $(yes $(realtime))"
    echo "  COM1 on pins 8 and 10                           $(yes $(rc get_serial_hw))"
    echo "  COM1 free for programs (no login on it)         $([ "$(rc get_serial_cons)" = 1 ] && echo yes || echo no)"
    echo "  fast SPI on pins 19, 21 and 23 (displays)       $(yes $(rc get_spi))"
    printf '  %-47s %s\n' "$ME may use the pins" "$([ -z "$(missing)" ] && echo yes || echo "no: $(missing)")"
    echo "  Linux's own I2C (MMBasic does not need it)      $(yes $(rc get_i2c))"
}
Stop() { echo "$*" >&2; exit 1; }

grep -qsa 'Raspberry Pi' "$MODEL" || Stop "This is not a Raspberry Pi: nothing was changed."
command -v raspi-config > /dev/null || Stop "This needs Raspberry Pi OS, with its program raspi-config: nothing was changed."
echo "MMBasic on a $(tr -d '\0' < "$MODEL")"
if [ "$1" = check ]; then Show; exit 0; fi
[ "$(id -u)" = 0 ] || Stop "Please type it with sudo in front:   sudo ~/mmbasic/install $1"
[ "$ME" != root ] || Stop "Please log in as yourself, not as root, and type:   sudo ~/mmbasic/install $1"

case "$1" in
undo)
    [ -e "$KEPT" ] || Stop "It was not set up by this program: nothing was changed."
    . "$KEPT"
    rc do_spi $SPI; rc do_serial_hw $SERIAL; rc do_serial_cons $CONSOLE
    [ "$REALTIME" = 0 ] || rm -f "$LIMITS"
    rm -f "$KEPT"
    echo; echo "The Pi's settings are as they were before:"; Show ;;
"")
    [ "$(uname -m)" = aarch64 ] || Stop "MMBasic needs the 64-bit Raspberry Pi OS. This one has 32 bits: nothing was changed."
    if [ ! -e "$KEPT" ]; then
        mkdir -p "$(dirname "$KEPT")"
        printf 'SPI=%s\nSERIAL=%s\nCONSOLE=%s\nREALTIME=%s\n' "$(rc get_spi)" "$(rc get_serial_hw)" "$(rc get_serial_cons)" "$(realtime)" > "$KEPT"
    fi
    for g in $(missing); do usermod -aG $g "$ME"; done
    mkdir -p "$(dirname "$LIMITS")"
    printf '# MMBasic: a program that may use the pins may ask for real-time. Linux keeps 5 %% of the time for everything else\n@gpio - rtprio 20\n' > "$LIMITS"
    chmod 644 "$LIMITS"
    rc do_spi 0
    rc do_serial_hw 0
    rc do_serial_cons 1                         # (1: no login on the port)
    [ ! -x "$HERE/mmbasic" ] || sudo -H -u "$ME" "$HERE/mmbasic" -menu
    echo; echo "The Pi is set up:"; Show
    echo; echo "MMBasic is in the menu, under Programming." ;;
*)  Stop "It knows: install, install check, install undo" ;;
esac
echo "The Pi has to restart before all of it counts."
if [ -t 0 ]; then read -r -p "Restart now? (y/n) " a; case "$a" in y|Y|yes) reboot ;; *) echo "Later, then:   sudo reboot" ;; esac; else echo "To restart:   sudo reboot"; fi
