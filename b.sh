#!/bin/bash
# a build from Git Bash: b.sh [build.py's arguments]
cd "$(dirname "$0")"; MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- python3 "$(pwd -W | sed 's#^\([A-Za-z]\):#/mnt/\L\1#')/build.py" "$@"
