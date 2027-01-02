#!/bin/bash
# the downloads for a Linux PC, or on a Raspberry Pi those for it, in ~/mmb4l-build/dist: linux_dist.sh MMBasic_for_Windows_Programs.zip, after bl.sh, the apps (al.sh all) and the guide's PDF. One has
# everything and is unpacked into the home folder by one line; the other is the program alone
set -e
case $(uname -m) in aarch64) N=MMBasic_for_Raspberry_Pi; R=README_Pi.txt;; *) N=MMBasic_for_Linux_PC; R=README.txt;; esac
L=$(realpath "$(dirname "$0")/.."); Z=$(realpath "$1"); cd ~/mmb4l-build; rm -rf dist; mkdir -p dist/all/mmbasic dist/all/Documents/MMBasic dist/one/mmbasic
strip -s -o dist/one/mmbasic/mmbasic src/mmbasic; cp "$L/lin/$R" dist/one/mmbasic/README.txt; [ $(uname -m) != aarch64 ] || tr -d '\r' < "$L/lin/install_pi.sh" > dist/one/mmbasic/install; cp dist/one/mmbasic/* "$L/MMBasic_for_Linux_Guide.pdf" dist/all/mmbasic/
python3 "$L/test/linux_zip.py" "$Z" dist/programs.zip "$L/apps-linux/$(uname -m)"; unzip -q dist/programs.zip -d dist/all/Documents/MMBasic
[ $(uname -m) != aarch64 ] || cp -r "$L/examples" dist/all/Documents/MMBasic/       # (they work the pins)
cd dist; find all one -type d -exec chmod 755 {} +; find all one -type f -exec chmod 644 {} +; chmod 755 */mmbasic/mmbasic; [ ! -e one/mmbasic/install ] || chmod 755 */mmbasic/install
# (Documents itself is not named in it: one's own folder keeps its date and its rights)
T="tar --owner=0 --group=0 --numeric-owner --sort=name"; $T -cf - -C all mmbasic Documents/MMBasic | gzip -6 > $N.tar.gz & $T -cf - -C one mmbasic | gzip -9 > ${N}_program_only.tar.gz; wait
[ ! -e one/mmbasic/install ] || cp one/mmbasic/install install_pi.sh       # (the one line of the guide fetches it by itself)
sha256sum *.gz *.sh 2> /dev/null || true; tar tzf $N.tar.gz | wc -l
