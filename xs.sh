#!/bin/bash
# tools/xshot.py, or xs.sh test/xwin.py ..., inside WSL, from Git Bash; the pictures come to ../xs/
cd "$(dirname "$0")"
if command -v wsl.exe >/dev/null && [ ! -d /mnt/c/Windows ]; then exec env MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --exec bash "$(pwd -W | sed 's#^\([A-Za-z]\):#/mnt/\L\1#')/xs.sh" "$@"; fi
H=$(pwd); XS=tools/xshot.py; case "$1" in *.py) XS=$1; shift;; esac; export XS; mkdir -p ../xs; rm -f /tmp/mmb4w/*.png; rsync -rt --exclude=/tools/shot.py --exclude=/test/native-linux --exclude=__pycache__ tools test ~/mmb4l-build/src/; echo "from xshot import *" > ~/mmb4l-build/src/tools/shot.py; [ -f ~/mmb4l-build/mmbasic ] || true; [ -d /mnt/d/Dropbox ] || export MMB_D=~/mmb4l-build/d; unset DISPLAY WAYLAND_DISPLAY PULSE_SERVER XDG_RUNTIME_DIR; N=; export N MMBASIC_NOPINS=1 TEMP=/tmp MMB4L=1 PROGS=12 MMEXE=${MMEXE:-$(ls -t ~/mmb4l-build/*/mmbasic | head -1)}
cd ~/mmb4l-build/src
# (WSL's own desktop has the folder of X's sockets, read-only: the hidden screens get one of their own, which only this sees)
N=; case $XS in *telnet2*|*tabs*) N=n;; esac      # (a network of its own: there port 23 is free to use)
unshare -rm$N bash -c '[ -n "$N" ] && ip link set lo up; mount -t tmpfs -o mode=1777 none /tmp/.X11-unix; exec python3 -u $XS "$@"' x "$@"; r=$?; cp /tmp/mmb4w/*.png $H/../xs/ 2>/dev/null; exit $r
