#!/bin/bash
# runs MMBasic.exe for a few seconds and shows the log, with the addresses of a fault made names
T="$TEMP/mmb4w"; mkdir -p "$T/home"; rm -f "$T/mmbasic.log"; cd "$(dirname "$0")"
timeout ${1:-6} ./MMBasic.exe -port 2424 -console -home "$T/home" -log "$T/mmbasic.log" < /dev/null > "$T/out.txt" 2>&1; echo "exit $?"; head -c 1500 "$T/out.txt"
A=$(grep -A3 fault "$T/mmbasic.log" | grep -oE '\b10[0-9A-Fa-f]{6}\b' | tr '\n' ' ')
[ -n "$A" ] && MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash -c "cd ~/mmb4w-build; x86_64-w64-mingw32-addr2line -f -s -e MMBasic.exe $A | paste - - | head -30"
tail -5 "$T/mmbasic.log" | cut -c1-700
