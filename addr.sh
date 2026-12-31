#!/bin/bash
# names in a loadable program: addr.sh NAME.app 1800C680 ... (as the last build of it here by tools/sdk/build.py or tools/apps.py)
n=$1; shift; MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash -c "cd ~/mmb4w-build/sdk; e=\$(ls -t */$n 2>/dev/null | head -1); [ -n \"\$e\" ] || { ls | head; exit; }; x86_64-w64-mingw32-addr2line -a -f -s -e \$e $* | paste - - - | cut -c11-"
