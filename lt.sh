#!/bin/bash
# a test inside WSL, from Git Bash: lt.sh sync | lt.sh gold.py cmm2 -j 5 ... | lt.sh ct.py ... (test/'s scripts, on the program that bl.sh made)
cd "$(dirname "$0")"
if command -v wsl.exe >/dev/null && [ ! -d /mnt/c/Windows ]; then exec env MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --exec bash "$(pwd -W | sed 's#^\([A-Za-z]\):#/mnt/\L\1#')/lt.sh" "$@"; fi
T=~/mmb4l-build; [ -d /mnt/d/Dropbox ] || export MMB_D=$T/d; export MMDROP=${MMB_D:-/mnt/d}/Dropbox MMB4L=1 PYTHONPATH=$T/py MMCT=$T/mmbasic-conformance TEMP=/tmp SDL_AUDIODRIVER=${SDL_AUDIODRIVER-dummy}
unset DISPLAY WAYLAND_DISPLAY PULSE_SERVER XDG_RUNTIME_DIR      # (never a window on the desktop, nor a sound)
if [ "$1" = sync ]; then
  mkdir -p $T/py $T/CMM2V1.5
  rsync -rt --delete /mnt/d/Dropbox/VSCode-STM32/CMM2V1.5/tests /mnt/d/Dropbox/VSCode-STM32/CMM2V1.5/tools $T/CMM2V1.5/ &
  rsync -rt --delete --exclude=/results --exclude=/ledger /mnt/d/Dropbox/PicoMite/mmbasic-conformance $T/ &
  [ -d $T/py/serial ] || cp -r /mnt/c/Users/peter/AppData/Local/Python/pythoncore-3.14-64/Lib/site-packages/serial $T/py/
  wait; mkdir -p $T/mmbasic-conformance/results; exit
fi
rsync -rt --exclude=__pycache__ --exclude=/test/native --exclude=/tools/shot.py test tools $T/src/; [ -d apps-linux ] && rsync -rt apps-linux $T/src/
f=$1; shift; cd $T/src || exit
[ "$f" = pins.py ] || [ "$f" = envphat.py ] || [ "$f" = wires.py ] || export MMBASIC_NOPINS=1          # (no other test may touch a Raspberry Pi's connector: many of the CMM2's own set pins)
case $f in net.py|cases.py|telnet2.py) exec unshare -rn bash -c 'ip link set lo up; exec python3 test/"$@"' x $f "$@";; esac     # (a network of its own, where the ports below 1024 are free to use: telnet's and TFTP's)
exec python3 test/$f "$@"
