#!/bin/bash
# MMBasic on a Raspberry Pi 3, 4 or 5, all of it in one line:
#   curl -fsSL https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest/download/install_pi.sh | sudo bash
# It fetches the newest MMBasic with all its apps from GitHub, puts them into the home folder, sets the Pi up for the pins, and restarts it. The same line brings a newer version.
# The same file comes with MMBasic, as ~/mmbasic/install:
#   sudo ~/mmbasic/install          sets the Pi up for the MMBasic beside it, and fetches nothing
#   ~/mmbasic/install check         shows how everything stands, and changes nothing
#   sudo ~/mmbasic/install undo     puts the Pi's settings back as they were before
# What it sets is the list in Show, below. What was there before is noted in $KEPT, once, so that undo can put it back.
# (All of it is in functions, and the last line starts it: half of it, from a broken connection, does nothing.)
FROM=${MMBASIC_FROM:-https://github.com/UKTailwind/MMBasic-for-Windows/releases/latest/download}
R=${MMBASIC_TEST_ROOT:-}                        # (a folder in place of /, for its own test)
LIMITS=$R/etc/security/limits.d/mmbasic.conf; KEPT=$R/var/lib/mmbasic-setup; MODEL=$R/proc/device-tree/model; PENDING=$R/run/mmbasic-restart
ME=${SUDO_USER:-$(id -un)}; GROUPS_WANTED="gpio i2c spi dialout"

rc() { raspi-config nonint "$@" < /dev/null; }  # (the Pi's own settings program; to it 0 is on and 1 is off)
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
AsMe() { sudo -H -u "$ME" "$@"; }               # (what goes into the home folder is made by its owner)

Fetch() {                                       # MMBasic, the apps and the guide, from GitHub into the home folder
    local h t; h=$(getent passwd "$ME" | cut -d: -f6); [ -d "$h" ] || Stop "The home folder of $ME was not found: nothing was changed."
    [ "$(df --output=avail -k "$h" | tail -1)" -gt 600000 ] || Stop "It needs 600 MB free on the disk, and there is less: nothing was changed."
    t=$h/.MMBasic_download.tar.gz; AsMe rm -f "$t"
    echo; echo "Fetching MMBasic and its apps, about 93 MB:"
    AsMe curl -fL --retry 3 --progress-bar -o "$t" "$FROM/MMBasic_for_Raspberry_Pi.tar.gz" < /dev/null && AsMe gzip -t "$t" || { AsMe rm -f "$t"; Stop "It could not be fetched. Is the Pi on the internet? Nothing was changed."; }
    echo "Putting them in place ..."
    AsMe tar xzf "$t" -C "$h" || { AsMe rm -f "$t"; Stop "They could not be unpacked into $h."; }
    AsMe rm -f "$t"; HERE=$h/mmbasic
}
SetUp() {
    local before; before="$(rc get_spi)$(rc get_serial_hw)$(rc get_serial_cons)$(realtime)$(missing)"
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
    [ "$before" = "$(rc get_spi)$(rc get_serial_hw)$(rc get_serial_cons)$(realtime)$(missing)" ] || { mkdir -p "$(dirname "$PENDING")"; touch "$PENDING"; }
}
Restart() {                                     # by itself, with time to stop it. $PENDING is gone after a restart
    local i; echo
    [ -e "$PENDING" ] || { echo "The Pi was set up already, and does not have to restart."; return; }
    [ -t 1 ] || [ "$MMBASIC_TEST_ROOT" ] || { echo "The Pi has to restart before all of it counts:   sudo reboot"; return; }
    trap 'echo; echo "Later, then:   sudo reboot"; exit 0' INT TERM
    echo "The Pi now restarts, so that all of it takes effect. To stop that, press Ctrl+C."
    for i in 10 9 8 7 6 5 4 3 2 1; do printf '\r  in %2d seconds ' $i; sleep ${MMBASIC_TEST_SLEEP:-1}; done; echo; sync; reboot
}
Main() {
    local self=${BASH_SOURCE[0]:-}; HERE=
    [ -z "$self" ] || HERE=$(cd "$(dirname "$self")" && pwd); [ -f "$HERE/mmbasic" ] && [ -x "$HERE/mmbasic" ] || HERE=       # (empty: to be fetched)
    grep -qsa 'Raspberry Pi' "$MODEL" || Stop "This is not a Raspberry Pi: nothing was changed."
    command -v raspi-config > /dev/null || Stop "This needs Raspberry Pi OS, with its program raspi-config: nothing was changed."
    echo "MMBasic on a $(tr -d '\0' < "$MODEL")"
    if [ "$1" = check ]; then Show; exit 0; fi
    [ "$(id -u)" = 0 ] || Stop "It needs sudo in front:   sudo ~/mmbasic/install $1"
    [ "$ME" != root ] || Stop "Please log in as yourself, not as root, and type it again with sudo in front."
    case "$1" in
    undo)
        [ -e "$KEPT" ] || Stop "It was not set up by this program: nothing was changed."
        . "$KEPT"
        rc do_spi $SPI; rc do_serial_hw $SERIAL; rc do_serial_cons $CONSOLE
        [ "$REALTIME" = 0 ] || rm -f "$LIMITS"
        rm -f "$KEPT"; mkdir -p "$(dirname "$PENDING")"; touch "$PENDING"
        echo; echo "The Pi's settings are as they were before:"; Show ;;
    "")
        [ "$(uname -m)" = aarch64 ] || Stop "MMBasic needs the 64-bit Raspberry Pi OS. This one has 32 bits: nothing was changed."
        [ "$(printf '2.35\n%s\n' "$(getconf GNU_LIBC_VERSION | cut -d' ' -f2)" | sort -V | head -1)" = 2.35 ] || Stop "MMBasic needs the Raspberry Pi OS of 2023 (Bookworm) or later. This one is older: nothing was changed."
        echo "At the end the Pi restarts by itself. Please save your work in other programs first."
        [ "$HERE" ] || Fetch
        SetUp
        AsMe "$HERE/mmbasic" -menu < /dev/null
        echo; echo "The Pi is set up:"; Show
        echo; echo "MMBasic is in the menu, under Programming. Its programs are in the folder MMBasic in your Documents." ;;
    *)  Stop "It knows: install, install check, install undo" ;;
    esac
    Restart
}
Main "$@"; exit
