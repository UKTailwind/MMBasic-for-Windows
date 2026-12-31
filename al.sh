#!/bin/bash
# the apps for Linux, from Git Bash or inside WSL: al.sh NAME [...] | al.sh --own. Made inside WSL (tools/apps.py --linux) from the apps as they were last
# fetched for Windows (~/mmb4w-build/repo), the CMM2's repository not looked at; they come back to apps-linux/ and lin/own-(processor)/
cd "$(dirname "$0")"
if command -v wsl.exe >/dev/null && [ ! -d /mnt/c/Windows ]; then exec env MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --exec bash "$(pwd -W | sed 's#^\([A-Za-z]\):#/mnt/\L\1#')/al.sh" "$@"; fi
T=~/mmb4l-build; H=$(pwd)
if [ ! -d $T/repo/apps ]; then mkdir -p $T; cp -a ~/mmb4w-build/first $T/; rsync -a --exclude=/apps/*/out --exclude=/tools --exclude=/Inc ~/mmb4w-build/repo $T/; fi
rsync -rt --exclude=__pycache__ --exclude=/apps ./tools ./Inc ./core ./lin $T/src/
cd $T/src
if [ "$1" = all ]; then shift; python3 tools/apps.py --linux; bash tools/appsall_linux.sh "$@"; else python3 tools/apps.py --linux "$@"; fi; r=$?
[ -d apps-linux ] && rsync -rt apps-linux $H/
ls -d lin/own-* >/dev/null 2>&1 && rsync -rt lin/own-* $H/lin/
exit $r
