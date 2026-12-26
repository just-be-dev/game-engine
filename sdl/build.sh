#!/bin/sh
# Compile SDL, from its source in `SDL/`, into `lib/libSDL3.a`. That's done once, until what it's made of changes.
#
# The files are the ones that SDL's own build has for a Mac or for Linux with X11 and ALSA. Each knows from `config/` whether it's wanted.
set -e
cd "$(dirname "$0")"
[ -f SDL/src/SDL.c ] || { echo "sdl/SDL is empty: run git submodule update --init" >&2; exit 1; }
made_of="$(uname -sm) $(cat build.sh config/*.h SDL/include/SDL3/SDL_version.h | cksum)"
[ "$(cat lib/made_of 2>/dev/null)" = "$made_of" ] && exit 0

cd SDL
files=$(ls src/*.c src/atomic/*.c src/audio/*.c src/audio/dummy/*.c src/audio/disk/*.c src/camera/*.c src/camera/dummy/*.c src/core/*.c \
    src/cpuinfo/*.c src/dialog/*.c src/dynapi/*.c src/events/*.c src/filesystem/*.c src/filesystem/posix/*.c src/gpu/*.c src/haptic/*.c \
    src/haptic/dummy/*.c src/haptic/hidapi/*.c src/hidapi/*.c src/io/*.c src/io/generic/*.c src/joystick/*.c src/joystick/hidapi/*.c \
    src/joystick/virtual/*.c src/libm/*.c src/loadso/dlopen/*.c src/locale/*.c src/main/*.c src/main/generic/*.c src/misc/*.c src/power/*.c \
    src/process/*.c src/process/posix/*.c src/render/*.c src/render/software/*.c src/sensor/*.c src/sensor/dummy/*.c src/stdlib/*.c src/storage/*.c src/storage/generic/*.c \
    src/storage/steam/*.c src/thread/*.c src/thread/pthread/*.c src/time/*.c src/time/unix/*.c src/timer/*.c src/timer/unix/*.c \
    src/tray/SDL_tray_utils.c src/video/*.c src/video/dummy/*.c src/video/offscreen/*.c src/video/yuv2rgb/*.c)
case "$(uname -s)" in
    Darwin)
        files="$files $(ls src/audio/coreaudio/*.m src/dialog/cocoa/*.m src/filesystem/cocoa/*.m src/gpu/metal/*.m src/joystick/apple/*.m \
            src/joystick/darwin/*.c src/locale/macos/*.m src/misc/macos/*.m src/power/macos/*.c src/tray/cocoa/*.m src/video/cocoa/*.m)"
        # No newer than what Blood links for.
        flags="-fobjc-arc -mmacosx-version-min=13.0"
        ;;
    Linux)
        files="$files $(ls src/audio/alsa/*.c src/core/linux/SDL_evdev*.c src/core/linux/SDL_threadprio.c src/core/unix/*.c src/dialog/dummy/*.c \
            src/dialog/unix/SDL_zenitymessagebox.c src/filesystem/unix/*.c src/gpu/vulkan/*.c src/joystick/linux/*.c src/locale/unix/*.c \
            src/misc/unix/*.c src/tray/dummy/*.c src/video/x11/*.c)"
        flags="-idirafter src/video/khronos -D_REENTRANT"
        ;;
    *) echo "no SDL for $(uname -s) here yet" >&2; exit 1 ;;
esac
rm -rf ../lib
mkdir -p ../lib/objects
echo "Compiling SDL, which takes a minute, once"
for f in $files; do echo "$f"; done | xargs -P "$(getconf _NPROCESSORS_ONLN)" -I FILE sh -c '
    f=$1; shift
    exec cc "$@" -c "$f" -o "../lib/objects/$(echo "$f" | tr / _).o"
' sh FILE -O2 -w -fno-strict-aliasing -DUSING_GENERATED_CONFIG_H -DSDL_STATIC_LIB -I../config -Iinclude -Iinclude/build_config -Isrc $flags
ar rcs ../lib/libSDL3.a ../lib/objects/*.o
rm -r ../lib/objects
echo "$made_of" > ../lib/made_of
