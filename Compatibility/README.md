# Compatibility targets

The project ships **one codebase** with **separate compatibility targets**. Each target is a build
configuration plus a quality profile, not a fork.

| Target | Build | Renderer | Profile | Document |
|---|---|---|---|---|
| Modern Windows/Linux | x64, C++17, SDL2 | OpenGL 3.3 core | Ultra → Low | — |
| Legacy Windows (7 / Vista / XP) | x86 or x64, SDL2 | OpenGL 1.1 fixed function | Legacy | [WINDOWS_LEGACY.md](WINDOWS_LEGACY.md) |
| Retro Edition (2000 / 98 / 95) | x86, planned Win32 backend | OpenGL 1.1 / software | Retro (smaller world) | [RETRO_EDITION.md](RETRO_EDITION.md) |
| Linux distributions | native, glibc | GL 3.3 / GL 1.1 | any | [LINUX.md](LINUX.md) |
| PS4 homebrew | — | — | — | [PS4_HOMEBREW.md](PS4_HOMEBREW.md) |
