# Building

Requirements: a C++17 compiler (GCC 9+, Clang 10+, MSVC 2019+), CMake ≥ 3.16, SDL2 ≥ 2.0.10 and OpenGL
headers. Ninja is optional.

## Linux (native)

```bash
# Debian / Ubuntu / Mint
sudo apt install build-essential cmake ninja-build libsdl2-dev libgl1-mesa-dev
# Fedora
sudo dnf install gcc-c++ cmake ninja-build SDL2-devel mesa-libGL-devel
# Arch
sudo pacman -S base-devel cmake ninja sdl2 mesa

./Build/build_linux.sh            # Release build into Build/linux/
./Build/linux/ngow_tests          # unit tests
./Build/linux/NextGenOpenWorld    # play
```

Manual equivalent:

```bash
cmake -S . -B Build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Build/linux
ctest --test-dir Build/linux --output-on-failure
```

## Windows: cross-compile from Linux (mingw-w64)

```bash
sudo apt install g++-mingw-w64-x86-64-posix g++-mingw-w64-i686-posix
./Build/build_windows_cross.sh        # downloads the official SDL2 mingw dev package into Build/deps/
```

Outputs: `Build/windows-x64/NextGenOpenWorld.exe` (64-bit) and `Build/windows-x86/NextGenOpenWorld.exe`
(32-bit), each with `SDL2.dll` next to it. The C++ runtime is linked statically.

## Windows: native (MSVC)

1. Download `SDL2-devel-2.30.x-VC.zip` from the SDL releases page and extract it, for example to `C:\SDL2`.
2. Run:
   ```bat
   cmake -S . -B Build\msvc -DSDL2_DIR=C:\SDL2\cmake
   cmake --build Build\msvc --config Release
   copy C:\SDL2\lib\x64\SDL2.dll Build\msvc\Release\
   ```
The MSVC build has not been compiled in this environment yet. Please report any problems.

## Options

| CMake option | Default | Meaning |
|---|---|---|
| `NGOW_BUILD_TESTS` | ON | Build `ngow_tests` and register CTest tests |
| `NGOW_WARNINGS_AS_ERRORS` | OFF | `-Werror` |
| `NGOW_SDL2_ROOT` | empty | Use a prebuilt SDL2 tree (include/, lib/, bin/) instead of `find_package` |

## Runtime flags

Run `NextGenOpenWorld --help` for the full list. The most useful ones are `--profile=…`, `--legacy`,
`--time=21.5`, `--weather=rain`, `--play`, `--screenshot=out.png --scene=drive --frames=120` and
`--selftest`.
