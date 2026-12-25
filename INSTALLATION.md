# Installation

## Linux

From source (recommended today):

```bash
./Build/build_linux.sh
sudo cmake --install Build/linux --prefix /usr/local   # installs /usr/local/bin/NextGenOpenWorld
NextGenOpenWorld
```

Runtime dependencies are `libSDL2-2.0.so.0` and `libGL.so.1`, which come with any desktop distro.

A distribution-independent AppImage/Flatpak is on the roadmap. It has not been produced yet.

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
