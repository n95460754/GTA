# Installation

## Linux

**Debian / Ubuntu / Mint** (glibc 2.34 or newer):
```bash
sudo apt install ./nextgen-open-world_0.6.0_amd64.deb
```
**Arch / Manjaro / EndeavourOS:**
```bash
sudo pacman -U nextgen-open-world-0.6.0-1-x86_64.pkg.tar.zst
```
Both install `/usr/bin/nextgen-open-world`, the assets in `/usr/share/nextgen-open-world`, and an
app-menu entry with an icon. Uninstall with `sudo apt remove nextgen-open-world` or
`sudo pacman -R nextgen-open-world`.

Tested: the `.deb` was installed, run and removed on Ubuntu 24.04. The Arch package was installed with
`pacman -U` and run on Arch Linux (December 2026 bootstrap, `sdl2-compat`, Mesa 26). The `PKGBUILD` was
built with `makepkg`. All of these tests used software rendering, without a GPU.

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
