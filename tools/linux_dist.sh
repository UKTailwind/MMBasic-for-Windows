#!/bin/bash
# the downloads for a Linux PC, in ~/mmb4l-build/dist: linux_dist.sh MMBasic_for_Windows_Programs.zip, after bl.sh, the apps (al.sh all) and the guide's PDF. One has
# everything and is unpacked into the home folder by one line; the other is the program alone
set -e
L=$(realpath "$(dirname "$0")/.."); Z=$(realpath "$1"); cd ~/mmb4l-build; rm -rf dist; mkdir -p dist/all/mmbasic dist/all/Documents/MMBasic dist/one/mmbasic
strip -s -o dist/one/mmbasic/mmbasic src/mmbasic; cp "$L/lin/README.txt" dist/one/mmbasic/; cp dist/one/mmbasic/* "$L/MMBasic_for_Linux_Guide.pdf" dist/all/mmbasic/
python3 "$L/test/linux_zip.py" "$Z" dist/programs.zip "$L/apps-linux/x86_64"; unzip -q dist/programs.zip -d dist/all/Documents/MMBasic
cd dist; find all one -type d -exec chmod 755 {} +; find all one -type f -exec chmod 644 {} +; chmod 755 */mmbasic/mmbasic
# (Documents itself is not named in it: one's own folder keeps its date and its rights)
T="tar --owner=0 --group=0 --numeric-owner --sort=name"; $T -cf - -C all mmbasic Documents/MMBasic | gzip -6 > MMBasic_for_Linux_PC.tar.gz & $T -cf - -C one mmbasic | gzip -9 > MMBasic_for_Linux_PC_program_only.tar.gz; wait
sha256sum *.gz; tar tzf MMBasic_for_Linux_PC.tar.gz | wc -l
