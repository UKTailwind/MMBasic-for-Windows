#!/bin/bash
# the names of addresses in the last build's exe: names.sh 100C8B90 ... (none given: the log's last fault's)
[ $# -gt 0 ] || set -- $(grep -A3 fault "$TEMP/mmb4w/mmbasic.log" | tail -3 | grep -oE '\b10[01][0-9A-Fa-f]{5}\b')
MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash -c "cd ~/mmb4w-build; x86_64-w64-mingw32-addr2line -a -f -s -e MMBasic.exe $* | paste - - - | cut -c11-"
