#!/bin/bash
# inside WSL or on Linux: builds the apps for Linux, or those named: a line for each, its log in /tmp/mmb4w/appb. al.sh all runs it
cd "$(dirname "$0")/.."; T=/tmp/mmb4w/appb; mkdir -p $T
[ $# -gt 0 ] || set -- ace amiga apple2 atari800 atarist atom bbc browser c64 cc cpc cpm curl doom dragon electron gameboy heretic hexen micropython msx nes orchestra pc386 pdcurses plumb quake radio scim scummvm spectrum trs80 vt100 wordgrinder zip zx81
one() { s=$(date +%s); python3 tools/apps.py --linux --nosdk $1 > $T/$1.log 2>&1; r=$?; if [ $r = 0 ]; then echo "$1 ok $(( $(date +%s) - s )) s: $(ls apps-linux/$(uname -m)/$1 2>/dev/null | tr '\n' ' ' | cut -c1-90)"; else echo "$1 FAILED $(( $(date +%s) - s )) s"; grep -E 'error|undefined|Error|No such|TLS' $T/$1.log | sed "s#$HOME/mmb4l-build/repo/apps/##" | cut -c1-${W:-170} | head -${N:-3} | sed 's/^/      /'; fi; }
for a in "$@"; do one $a & [ $(jobs -r | wc -l) -ge ${TOGETHER:-4} ] && wait -n; done; wait
