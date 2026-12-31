#!/bin/bash
# runs MMBasic.exe under tools/dbg.c and names the addresses
cd "$(dirname "$0")"; T="$TEMP/mmb4w"; mkdir -p "$T/home"
[ "$T/dbg.exe" -nt tools/dbg.c ] || { cp tools/dbg.c "$T/dbg.c"; MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash -c "cd ~/mmb4w-build; x86_64-w64-mingw32-gcc -O1 -static -o dbg.exe \$(wslpath -a '$(cygpath -m "$T")')/dbg.c && cp dbg.exe \$(wslpath -a '$(cygpath -m "$T")')/"; }
"$T/dbg.exe" "$(cygpath -w "$PWD/MMBasic.exe")" -port 2424 -console -home "$T/home" -log "$T/mmbasic.log" "$@" < /dev/null > "$T/dbg.txt" 2>&1
head -12 "$T/dbg.txt" | cut -c1-900
A=$(head -6 "$T/dbg.txt" | grep -oE '\b10[01][0-9A-Fa-f]{5}\b' | tr '\n' ' ')
[ -n "$A" ] && MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash -c "cd ~/mmb4w-build; x86_64-w64-mingw32-addr2line -a -f -s -e MMBasic.exe $A | paste - - - | head -40"
