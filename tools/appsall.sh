#!/bin/bash
# builds the CMM2's apps for Windows, or those named: a line for each, its log in %TEMP%/mmb4w/appb
cd "$(dirname "$0")/.."; T=$(cygpath "$TEMP")/mmb4w/appb; mkdir -p $T
[ $# -gt 0 ] || set -- ace amiga apple2 atari800 atarist atom bbc browser c64 cc cpc cpm curl doom dragon electron gameboy heretic hexen micropython msx nes orchestra pc386 pdcurses plumb quake radio scim scummvm spectrum trs80 vt100 wordgrinder zip zx81
one() { s=$(date +%s); python tools/apps.py $1 2>&1 | cat > $T/$1.log; r=${PIPESTATUS[0]}; if [ $r = 0 ]; then echo "$1 ok $(( $(date +%s) - s )) s: $(ls apps/$1 2>/dev/null | tr '\n' ' ' | cut -c1-90)"; else echo "$1 FAILED $(( $(date +%s) - s )) s"; grep -E 'error|undefined|Error|No such' $T/$1.log | sed 's#/home/peter/mmb4w-build/repo/apps/##' | cut -c1-${W:-150} | head -${N:-2} | sed 's/^/      /'; fi; }
for a in "$@"; do one $a & [ $(jobs -r | wc -l) -ge 4 ] && wait -n; done; wait
