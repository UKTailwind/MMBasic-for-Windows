#!/bin/bash
# a build, from Git Bash or inside WSL: bl.sh [build_linux.py's arguments]. It is made in a copy of this folder inside WSL, whose own disk is much quicker
cd "$(dirname "$0")"
if command -v wsl.exe >/dev/null && [ ! -d /mnt/c/Windows ]; then exec env MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --exec bash "$(pwd -W | sed 's#^\([A-Za-z]\):#/mnt/\L\1#')/bl.sh" "$@"; fi
S=~/mmb4l-build/src; mkdir -p $S
[ -n "$MMB_SDL" ] || [ ! -x ~/mmb4l-build/sdl/bin/sdl2-config ] || export MMB_SDL=~/mmb4l-build/sdl        # (SDL2 inside the program: tools/sdl_linux.sh)
rsync -rt --delete --exclude=.git --exclude=/apps --exclude=/own '--exclude=*.exe' --exclude=/mmbasic --exclude=/win/builtin.h --exclude=/win/ownfiles.h --exclude=/hands-on --exclude=/test/native-linux --exclude=/apps-linux --exclude=__pycache__ ./ $S/ && cd $S && exec python3 build_linux.py "$@"
