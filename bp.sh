#!/bin/bash
# for a Raspberry Pi (ARM64), on a PC: bp.sh COMMAND... runs a build command, from Git Bash or inside WSL, with the ARM64 compiler in the PC's place and a build folder of its own
# (~/mmb4l-arm). It takes the package g++-aarch64-linux-gnu, and qemu-user-binfmt, which runs the small ARM64 programs that some builds make for themselves.
#   bp.sh sdl           SDL2, once: tools/sdl_linux.sh with the source that the PC's own is made from
#   bp.sh bash al.sh --own; bp.sh bash bl.sh -j 20; bp.sh bash al.sh all; bp.sh bash tools/linux_dist.sh ZIP
cd "$(dirname "$0")"
if command -v wsl.exe >/dev/null && [ ! -d /mnt/c/Windows ]; then exec env MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --exec bash "$(pwd -W | sed 's#^\([A-Za-z]\):#/mnt/\L\1#')/bp.sh" "$@"; fi
A=aarch64-linux-gnu; command -v $A-g++ >/dev/null || { echo "sudo apt install g++-$A"; exit 1; }
PC=$HOME; export HOME=$PC/mmb4l-arm; X=$HOME/cross; mkdir -p $X/bin $X/inc/misc $HOME/mmb4l-build
for t in gcc g++ cpp ar as ld nm objcopy objdump strip ranlib readelf; do ln -sf /usr/bin/$A-$t $X/bin/$t; done; ln -sf gcc $X/bin/cc; ln -sf g++ $X/bin/c++
printf '#!/bin/sh\n[ "$1" = -m ] && echo aarch64 || exec /usr/bin/uname "$@"\n' > $X/bin/uname; chmod +x $X/bin/uname
# the headers of the desktop's libraries are the same for both processors; the libraries themselves are only looked for when MMBasic runs
for d in X11 wayland libdecor-0 pulse alsa asoundlib.h dbus-1.0 libudev.h xkbcommon GL EGL GLES GLES2 GLES3 KHR; do [ -e /usr/include/$d ] && ln -sfn /usr/include/$d $X/inc/$d; done
for f in /usr/include/wayland-*.h; do ln -sf $f $X/inc/; done
# (a Pi 5's pulse machines: a header of Raspberry Pi's own kernel, /usr/include/misc/rp1_pio_if.h there, that the PC does not have)
[ -f $X/inc/misc/rp1_pio_if.h ] || echo "copy a Pi's /usr/include/misc/rp1_pio_if.h to $X/inc/misc: without it a Pi 5 has no exact pulses"
export PATH=$X/bin:$PATH MMB_ARCH=aarch64 QEMU_LD_PREFIX=/usr/$A CC=gcc CXX=g++ CPATH=$X/inc
[ -d $HOME/mmb4l-build/repo/apps ] || { cp -a $PC/mmb4l-build/first $HOME/mmb4l-build/; rsync -a '--exclude=/apps/*/out' --exclude=/tools --exclude=/Inc $PC/mmb4l-build/repo $HOME/mmb4l-build/; }
# SDL2's build asks the linker whether these are there: a stand-in for each, with the names of its functions and nothing in them, made from the PC's own
if [ "$1" = sdl ]; then
    mkdir -p $X/lib
    for l in X11 Xext Xcursor Xi Xfixes Xrandr Xrender Xss asound udev; do
        so=$(readlink -f /usr/lib/x86_64-linux-gnu/lib$l.so); [ -f "$so" ] || { echo "the PC has no lib$l"; continue; }
        n=$(/usr/bin/objdump -p $so | awk '/SONAME/{print $2}'); { echo '.section .note.GNU-stack,"",%progbits'; echo .text; /usr/bin/nm -D --defined-only $so | awk '$2 ~ /[TWVDBR]/{sub(/@.*/, "", $3); print $3}' | sort -u | sed 's/.*/.globl &\n.type &,%function\n&: ret/'; } > $X/lib/$l.s
        gcc -shared -nostdlib -Wl,-soname,$n -o $X/lib/$n $X/lib/$l.s && ln -sfn $n $X/lib/lib$l.so || echo "no stand-in for lib$l"
    done
    export CMAKE_LIBRARY_PATH=$X/lib CMAKE_INCLUDE_PATH=$X/inc LDFLAGS="-L$X/lib" PKG_CONFIG_PATH=$X/lib/pc
    exec bash tools/sdl_linux.sh $PC/mmb4l-build/sdl-src/SDL2-2.32.10 $HOME/mmb4l-build/sdl
fi
exec "$@"
