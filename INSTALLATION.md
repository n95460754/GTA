# Installation

## Linux

**Debian / Ubuntu / Mint** (glibc 2.34 or newer):
```bash
sudo apt install ./nextgen-open-world_0.7.0_amd64.deb
```
**Arch / Manjaro / EndeavourOS:**
```bash
sudo pacman -U nextgen-open-world-0.7.0-1-x86_64.pkg.tar.zst
```
Both install `/usr/bin/nextgen-open-world`, the assets in `/usr/share/nextgen-open-world`, and an
app-menu entry with an icon. Uninstall with `sudo apt remove nextgen-open-world` or
`sudo pacman -R nextgen-open-world`.

Tested: the `.deb` was installed, run and removed on Ubuntu 24.04. The Arch package was installed with
`pacman -U` and run on Arch Linux (December 2026 bootstrap, `sdl2-compat`, Mesa 26). The `PKGBUILD` was
built with `makepkg`. All of these tests used software rendering, without a GPU.

## Android

1. Copy `NextGenOpenWorld-0.7.0.apk` to the phone (or download it there) and open it.
2. Allow installing from that source when Android asks ("Install unknown apps").
3. Start **Next Gen Open World**. The first start takes a few seconds longer: the textures and 3D
   models are unpacked from the APK once.

Requirements: Android 7.0+, OpenGL ES 3.0 with half-float render targets (all common Adreno, Mali,
PowerVR and Xclipse GPUs), arm64 or x86_64.

The APK is signed with a self-made key (it is not from Google Play), so Play Protect may show a warning.

## PlayStation 4

See [Compatibility/PS4_HOMEBREW.md](Compatibility/PS4_HOMEBREW.md): on PS4 Linux use the Arch package.

## Windows

1. Build (see [BUILDING.md](BUILDING.md)) or take the `Build/windows-x64` folder from a release.
2. Keep `NextGenOpenWorld.exe` and `SDL2.dll` in the same folder.
3. Double-click `NextGenOpenWorld.exe`. On old GPUs, or if the window stays black, create a shortcut with
   `--legacy` appended to the target.

> The Windows executables are cross-compiled and link correctly, but **have not yet been run on Windows**.

## Where files are stored

| OS | Saves and settings |
|---|---|
| Linux | `~/.local/share/NextGenOpenWorld/SolmarBay/` |
| Windows | `%APPDATA%\NextGenOpenWorld\SolmarBay\` |

Files: `settings.ini` (quality profile, volume, mouse) and `save1.sav` (plain text, versioned).

## Uninstall

Delete the program folder (Windows) or `/usr/local/bin/NextGenOpenWorld` (Linux), plus the data folder
above.
