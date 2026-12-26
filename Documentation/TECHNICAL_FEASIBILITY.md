# Technical feasibility report

## 1. The brief versus reality

The brief asks for "the quality, immersion, world simulation, freedom and gameplay depth of modern AAA
open-world games such as Grand Theft Auto VI". Here is what that takes:

| Factor | AAA flagship (public industry figures, order of magnitude) | This project |
|---|---|---|
| Team | 1,000–2,000+ people across several studios | 1 AI agent session |
| Schedule | 5–10 years | One working session |
| Budget | Hundreds of millions to billions USD | — |
| Content | Hand-built city, thousands of unique assets, mocap, voice acting, licensed music | Procedural geometry, synthesized audio |
| Target hardware | Current-gen consoles / modern GPUs only | Everything from modern Linux to Windows 95 (requested) |

**Conclusion:** we cannot honestly deliver a game that matches GTA VI's fidelity. We *can* deliver an
original, fully playable open-world vertical slice with the same **systems** in miniature: a living city,
traffic, pedestrians, police with witnesses, missions, vehicles of every kind, a day/night cycle, weather
and an economy. We built that slice on an architecture that can grow and that runs on the widest
hardware range we could actually test. This repository is that slice.

## 2. Development environment inspected

| Item | Found |
|---|---|
| Repository | Empty (only a 5-byte README) |
| OS | Ubuntu 24.04 container, 4 CPU cores, 15 GB RAM, **no GPU** |
| Compilers | GCC 13.3, Clang, CMake, Ninja; mingw-w64 (x86 / x64) installed during the session |
| Graphics | Mesa 25.2 llvmpipe: software OpenGL 4.5 core / 4.5 compatibility / ES 3.2 under Xvfb |
| Libraries | SDL2 2.30 (installed via apt); SDL2 2.30.10 mingw dev package downloaded for Windows cross builds |
| Not available | Unreal Engine (needs an Epic account, about 100 GB of tooling and a GPU editor), Godot editor GUI, Windows/console hardware, Wine (installed, but it crashes in this container before running any program) |

## 3. What can be tested here

- **Linux x86_64 (OpenGL 3.3 and OpenGL 1.1):** built and run, and screenshots were captured through
  llvmpipe. Unit tests and the headless gameplay self-test pass.
- **Windows x64 and x86:** cross-compiled and linked into PE executables. They have **not been executed**,
  because Wine aborts in this sandbox.
- **Everything else** (XP/Vista/7 hardware, Win9x/2000, ARM64 Linux, the PS4) cannot be tested from this
  environment. It is documented as such in [PLATFORM_SUPPORT.md](../PLATFORM_SUPPORT.md).

## 4. Requested platforms: feasibility summary

| Platform | Feasible? | Route |
|---|---|---|
| Windows 10 / 11 | Yes | SDL2 + OpenGL 3.3 build (cross-compiles today) |
| Windows 8 / 8.1 / 7 | Yes, likely | Same binary; `--legacy` if drivers lack GL 3.3 |
| Windows Vista / XP | Possible, unverified | GL 1.1 renderer exists. Needs verification of the SDL2 and mingw runtime on XP, or an older toolchain |
| Windows 2000 / 98 / 95 | Only as a separate "Retro Edition" | Needs a raw Win32 + WGL backend, a C++98-capable toolchain that targets Win9x, a smaller world, and the existing GL 1.1 rendering path. Not implemented |
| Linux x86_64 (Ubuntu, Debian, Fedora, Arch, Mint …) | Yes | Native build, tested |
| Linux ARM64 | Likely | Portable C++ with no x86 intrinsics. Needs an ARM64 build machine to verify |
| Jailbroken PS4 | Not implemented | See [Compatibility/PS4_HOMEBREW.md](../Compatibility/PS4_HOMEBREW.md). Any route requires the console's security to have been bypassed, and GPU access goes through non-public system libraries. Per the brief's own rule, we do not ship this target |

## 5. Risks and mitigations

| Risk | Mitigation in this codebase |
|---|---|
| Scope explosion | A small but complete loop first (missions → crime → police → evasion → save) |
| Old hardware lacks shaders | A separate GL 1.1 renderer behind the same `Renderer` interface |
| No GPU to test on | A deterministic headless self-test, unit tests and software-rendered screenshots in CI |
| Asset pipeline cost | Fully procedural content today. The architecture keeps "box instances + materials" as the render contract, so mesh assets can be added as a new instance type |
| Licensing | No third-party assets or code beyond SDL2 (zlib license) and system OpenGL |
