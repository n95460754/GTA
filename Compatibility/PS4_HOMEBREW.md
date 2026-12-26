# PlayStation 4 (jailbroken)

## What works: PS4 Linux + the Arch package

A PS4 is an x86_64 AMD computer (8-core Jaguar CPU, GCN GPU). If your console **already runs a
PS4 Linux distribution** (the community distributions are Arch-based and ship Mesa with a driver for
the PS4 GPU), the game's normal Linux build is the PS4 version. Install the same Arch package:

```bash
sudo pacman -U nextgen-open-world-0.7.1-1-x86_64.pkg.tar.zst
```

Then start **Next Gen Open World** from the menu. If the screen stays black or the frame rate is low,
use the menu entry **Play with legacy graphics**, or start it with `nextgen-open-world --profile=low`.
A DualShock 4 works through the controller support (SDL GameController).

What was checked:
- The binary uses only instructions the Jaguar CPU has (x86-64 baseline, no AVX2), checked by disassembly.
- The Arch package was installed and run on Arch Linux (in a container, with software rendering).
- **Not tested on a real PS4.** No console was available, so GPU driver behaviour and speed are unknown.

We do not explain how to jailbreak a console or how to install Linux on it.

## What is not provided: a native PS4 `.pkg`

| Aspect | Situation |
|---|---|
| Toolchain | Open-source toolchains (e.g. OpenOrbis) can compile homebrew without Sony's SDK |
| Graphics | Native rendering needs Sony's proprietary GNM libraries or system shader-compiler modules loaded at runtime: not open source, so we do not use them |
| Testing | No console available: a `.pkg` would be shipped completely untested |

So a native `.pkg` would either depend on proprietary Sony code or be an untested file that might not
start. PS4 Linux avoids both: it uses open-source drivers and the same tested Linux build.
