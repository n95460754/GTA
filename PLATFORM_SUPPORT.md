# Platform support matrix

Status legend: **Tested** = built and run in this repo's environment · **Builds** = compiles and links,
not executed · **Planned** = design exists, not implemented · **Not shipped** = deliberately not implemented.

| Platform | Arch | Target / build | Renderer | Status | Evidence / notes |
|---|---|---|---|---|---|
| Ubuntu 24.04 | x86_64 | `Build/build_linux.sh` | GL 3.3 + GL 1.1 | **Tested** | Unit tests (488 checks), headless self-test, screenshots of 8 scenes on Mesa llvmpipe. Not yet run on a physical GPU |
| Debian / Fedora / Arch / Mint / other glibc distros | x86_64 | same CMake build | GL 3.3 / 1.1 | Expected to work | Only depends on SDL2, OpenGL and a C++17 compiler. Not tested on those distros |
| Linux | ARM64 | same CMake build | GL 3.3 / ES-class GPUs via Mesa | Planned | No architecture-specific code. Needs an ARM64 machine to verify |
| Windows 11 / 10 | x64 | MSVC (CI) or mingw-w64 cross build | GL 3.3 | **Logic tested** | GitHub Actions builds natively with MSVC 19.52 on Windows Server 2025 and runs all 488 unit checks plus the 150 s gameplay self-test: all pass. The rendered window has not been tested on a Windows GPU yet |
| Windows 8.1 / 8 / 7 | x64 / x86 | same | GL 3.3, or `--legacy` | **Builds** | Same binary. If the GPU driver has no GL 3.3, the platform layer falls back to GL 1.1 automatically |
| Windows Vista / XP | x86 | 32-bit build (`Build/windows-x86`) | GL 1.1 (`--profile=legacy`) | Builds, compatibility unverified | The exe header allows NT 5.x. Unknown: whether SDL 2.30 and the mingw-w64 runtime still load on XP. See [Compatibility/WINDOWS_LEGACY.md](Compatibility/WINDOWS_LEGACY.md) |
| Windows 2000 / 98 / 95 | x86 | "Retro Edition" | GL 1.1 / software | Planned | Needs a raw Win32 platform backend and a Win9x-capable toolchain. See [Compatibility/RETRO_EDITION.md](Compatibility/RETRO_EDITION.md) |
| Android 7.0+ (phones, tablets, Android TV) | arm64-v8a, x86_64 | OpenGL ES 3 | `.apk` | **Built and verified, not run on a device** | APK signature and contents verified; the GLES 3 renderer and touch controls were tested on desktop Mesa; no emulator here (no KVM) |
| PlayStation 4 (jailbroken, PS4 Linux) | x86_64 (Jaguar) | OpenGL (Mesa) | Arch `.pkg.tar.zst` | **Same as Arch Linux, not run on a PS4** | No AVX2 in the binary; see [Compatibility/PS4_HOMEBREW.md](Compatibility/PS4_HOMEBREW.md) |

## Graphics API fallback chain

1. Request an OpenGL **3.3 core** context: modern renderer (HDR, shadows, bloom).
2. If that fails, request a default (**1.1-compatible**) context: legacy renderer, chosen automatically.
3. `--legacy` / `--profile=legacy` forces step 2 on any machine.

Vulkan and Direct3D backends are not implemented. The `Renderer` interface was designed so they can be
added (see [ROADMAP.md](ROADMAP.md)).

## Minimum specs (estimates, not measured on real hardware)

| Edition | CPU | RAM | GPU |
|---|---|---|---|
| Modern (High) | 4 cores, 2015+ | 4 GB | OpenGL 3.3 GPU with 1 GB VRAM |
| Modern (Low) | 2 cores | 2 GB | OpenGL 3.3 integrated graphics |
| Legacy | 2 GHz single core | 1 GB | Any OpenGL 1.1 driver (performance depends on hardware T&L) |
