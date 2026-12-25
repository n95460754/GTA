#!/usr/bin/env bash
# Cross-compile Windows x64 and x86 builds from Linux with mingw-w64.
# Downloads the official SDL2 mingw development package into Build/deps/ (once).
set -euo pipefail
cd "$(dirname "$0")/.."
SDL_VER="${SDL_VER:-2.30.10}"
DEPS=Build/deps
mkdir -p "$DEPS"
if [ ! -d "$DEPS/sdl2-mingw/SDL2-$SDL_VER" ]; then
  curl -fsSL -o "$DEPS/sdl2-mingw.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VER/SDL2-devel-$SDL_VER-mingw.tar.gz"
  mkdir -p "$DEPS/sdl2-mingw"
  tar -xzf "$DEPS/sdl2-mingw.tar.gz" -C "$DEPS/sdl2-mingw"
fi
PKG="$(pwd)/$DEPS/sdl2-mingw/SDL2-$SDL_VER"
GEN=""
command -v ninja >/dev/null && GEN="-G Ninja"
for ARCH in x86_64:x64 i686:x86; do
  TRIPLE="${ARCH%%:*}"; NAME="${ARCH##*:}"
  cmake -S . -B "Build/windows-$NAME" $GEN -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="Build/cmake/mingw-w64-$TRIPLE.cmake" \
    -DNGOW_SDL2_ROOT="$PKG/$TRIPLE-w64-mingw32"
  cmake --build "Build/windows-$NAME"
  echo "Built: Build/windows-$NAME/NextGenOpenWorld.exe (+ SDL2.dll)"
done
