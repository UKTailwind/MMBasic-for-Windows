#!/bin/bash
# SDL2 as the released MMBasic for Linux has it: inside the program, and finding the desktop's own parts (X11, Wayland, sound, udev) when it runs, so that nothing
# has to be installed for it. sdl_linux.sh SOURCE-FOLDER TO: then MMB_SDL=TO for build_linux.py. The source is SDL2-2.32.10.tar.gz from github.com/libsdl-org/SDL's
# releases, sha256 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165. To build it: cmake, and what Ubuntu's libsdl2-dev brings
set -e
S=$(realpath "$1"); T=$(realpath -m "$2"); B=$T/build; rm -rf "$B"; mkdir -p "$B"
on() { for x in "$@"; do printf -- "-D%s=ON " $x; done; }; off() { for x in "$@"; do printf -- "-D%s=OFF " $x; done; }
cmake -S "$S" -B "$B" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$T" -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_C_FLAGS="-O2 -fno-pie" -DCMAKE_EXE_LINKER_FLAGS=-no-pie -DCMAKE_POSITION_INDEPENDENT_CODE=OFF -DSDL_DEPS_SHARED=ON \
  $(on SDL_STATIC SDL_X11 SDL_X11_SHARED SDL_WAYLAND SDL_WAYLAND_SHARED SDL_WAYLAND_LIBDECOR SDL_WAYLAND_LIBDECOR_SHARED SDL_PULSEAUDIO SDL_PULSEAUDIO_SHARED SDL_ALSA SDL_ALSA_SHARED SDL_DBUS SDL_HIDAPI SDL_HIDAPI_JOYSTICK SDL_OPENGL SDL_OPENGLES) \
  $(off SDL_SHARED SDL_TEST SDL_TESTS SDL_STATIC_PIC SDL_PIPEWIRE SDL_KMSDRM SDL_SNDIO SDL_JACK SDL_ESD SDL_NAS SDL_ARTS SDL_FUSIONSOUND SDL_LIBSAMPLERATE SDL_DIRECTFB SDL_RPI SDL_VIVANTE SDL_VULKAN SDL_IBUS SDL_FCITX SDL_HIDAPI_LIBUSB SDL_RPATH SDL_OSS) > "$T/cmake.txt" 2>&1 || { tail -30 "$T/cmake.txt"; exit 1; }
cmake --build "$B" -j "${J:-$(nproc)}" > "$T/build.txt" 2>&1 || { grep -A3 error "$T/build.txt" | head -30; exit 1; }
cmake --install "$B" > /dev/null; "$T/bin/sdl2-config" --version --static-libs; grep -E "SDL_(X11|WAYLAND|PULSEAUDIO|ALSA|DBUS|HIDAPI|LIBUDEV|VIRTUAL_JOYSTICK|OPENGL)[A-Z0-9_]* .*:" "$T/cmake.txt" | tr -s ' ' | tr '\n' ';'; echo
