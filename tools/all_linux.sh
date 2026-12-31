#!/bin/bash
# on the Pi (or any Linux): everything, from nothing: the six modules, MMBasic with them, then the apps. A line for each part
cd "$(dirname "$0")/.."; export TOGETHER=${TOGETHER:-4}; t() { echo "$1 $(( SECONDS / 60 )):$(printf %02d $(( SECONDS % 60 )))"; }
bash al.sh --own 2>&1 | grep -v "keep_sp\|\^~\|^ *$" | tail -8; t "modules after"
python3 build_linux.py -j 4 2>&1 | tail -3; t "MMBasic after"
bash al.sh all "$@"; t "apps after"
