# Retro Edition (Windows 2000 / 98 / 95): feasibility study

**Status: planned, not implemented.**

## Why the current build cannot run there
- SDL2 does not support Windows 9x/2000.
- The mingw-w64 C/C++ runtimes and `std::thread` require NT-family APIs that are missing on 9x.
- C++17 compilers do not target Win9x.

## What makes it feasible
- The game simulation is plain C++ with no OS calls (by design; see ARCHITECTURE.md).
- The legacy renderer already uses only OpenGL 1.1, which Windows 95 OSR2 and later can run through
  `opengl32.dll` (Microsoft's software GL or a vendor ICD).
- Rendering is data-driven through the `Renderer` interface, and the platform through `Platform`.

## Plan
1. **Platform backend** `Platform/PlatformWin32.cpp`: `CreateWindowEx` + `ChoosePixelFormat`/`wglCreateContext`,
   message pump for input, `waveOut*` for audio, `timeGetTime` for timing, and `GetModuleFileName` for the
   save folder.
2. **Toolchain:** an older MinGW (GCC 3.x/4.x era) or Open Watcom targeting Win32 with a C++98 subset.
   Replace `std::thread` with single-threaded generation and `std::function` with function pointers where
   needed.
3. **Content:** a "Retro" world preset of about 1 km² (`City::G` = 10) with no props in LOD, 6 cars and 8
   pedestrians, at 640×480.
4. **Verification:** run on Windows 98 SE in a VM (VirtualBox, software GL) and on period hardware.

Estimated effort: 2–4 engineer-weeks, mostly the platform backend and C++98 down-porting.
