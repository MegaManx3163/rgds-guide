#!/bin/sh
# Cross-compile rgds-guide for the Anbernic RG DS. Needs zig, curl and tar.
# The SDL libraries are copied from your own handheld the first time:
#   DEVICE=root@<handheld-ip> ./build.sh
set -eu
cd "$(dirname "$0")"
SDL=2.32.10
TTF=2.20.2
LIBS="libSDL2-2.0.so.0 libSDL2_ttf-2.0.so.0 libSDL2_image-2.0.so.0"

if [ ! -f inc/SDL2/SDL_ttf.h ]; then
    mkdir -p dl inc/SDL2
    curl -sSfL -o dl/sdl.tar.gz "https://github.com/libsdl-org/SDL/releases/download/release-$SDL/SDL2-$SDL.tar.gz"
    curl -sSfL -o dl/ttf.tar.gz "https://github.com/libsdl-org/SDL_ttf/releases/download/release-$TTF/SDL2_ttf-$TTF.tar.gz"
    tar -xzf dl/sdl.tar.gz -C dl "SDL2-$SDL/include"
    tar -xzf dl/ttf.tar.gz -C dl "SDL2_ttf-$TTF/SDL_ttf.h"
    cp "dl/SDL2-$SDL/include/"*.h "dl/SDL2_ttf-$TTF/SDL_ttf.h" inc/SDL2/
fi

mkdir -p lib
for name in $LIBS; do
    [ -s "lib/$name" ] && continue
    : "${DEVICE:?set DEVICE=root@<handheld-ip> to copy the libraries}"
    scp "$DEVICE:/usr/lib/$name" "lib/$name"
done

set --
for name in $LIBS; do set -- "$@" "lib/$name"; done
zig cc -target aarch64-linux-gnu -O2 -s -Wall -Iinc -Iinc/SDL2 guide.c "$@" \
    -Wl,--allow-shlib-undefined -o rgds-guide
echo "built $(pwd)/rgds-guide"
