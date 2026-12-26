# Linux

- **Tested:** Ubuntu 24.04 x86_64 with GCC 13 and SDL2 2.30, on Mesa llvmpipe (software) under Xvfb.
- **Dependencies:** SDL2, libGL (Mesa or vendor), a C++17 compiler. No other libraries.
- **Distributions:** any glibc distro with SDL2 ≥ 2.0.10 should work (Debian 11+, Fedora 34+, Arch, Mint 20+).
  Package names are listed in BUILDING.md.
- **Wayland:** SDL2 picks the native backend; set `SDL_VIDEODRIVER=x11` if you see context issues.
- **ARM64:** no architecture-specific code. Build natively on ARM64 with the same commands (unverified).
- **Distribution-independent build:** planned as an AppImage (`linuxdeploy`) bundling SDL2.
- **Vulkan:** not implemented. The renderer interface allows adding a Vulkan backend (see ROADMAP).
