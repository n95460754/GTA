# Engine decision record

**Status:** accepted · **Decision:** a custom C++ engine ("Tidewater") for this project. Unreal Engine 5 is
the recommended path *only* for a future, separately staffed "flagship" fork that targets modern hardware.

## Options evaluated

| Criterion | Unreal Engine 5 | Godot 4 | Custom C++ (Tidewater) |
|---|---|---|---|
| Out-of-the-box AAA visuals (Nanite, Lumen, virtual shadow maps) | **Excellent** | Good (Forward+) | Must be built by hand |
| Open-world tooling (World Partition, streaming, PCG) | **Excellent** | Limited | Must be built (we have chunked streaming/LOD) |
| Windows 7 / 8 | Dropped in UE5 (Windows 10+) | Godot 4 needs Vulkan or GL 3.3; Win 7 is best effort | **Yes** (GL 3.3 or GL 1.1) |
| Windows XP / Vista | No | No (Godot 3.x at most, unofficially) | **Possible** (GL 1.1 path) |
| Windows 95 / 98 / 2000 | No | No | **Only** a custom engine can attempt it |
| Linux | Yes (Vulkan) | Yes | Yes |
| Jailbroken PS4 homebrew | No (needs Sony's SDK and an NDA) | No official route | Portable C++ is the only realistic starting point |
| Build size / dependencies | 100+ GB toolchain, editor needs a GPU | ~100 MB editor | CMake + SDL2 + OpenGL, ~1 MB executable |
| Usable in *this* environment (no GPU, no Epic account) | **No** | Headless export only; no editor | **Yes**, fully built and tested |
| Licensing | 5% royalty above a revenue threshold | MIT | Ours |

## Rationale

1. The platform list, from Windows 95 to modern Linux, rules out both off-the-shelf engines for most
   targets. A single codebase that degrades gracefully needs a renderer abstraction with a fixed-function
   backend, and only a custom engine provides that.
2. This environment has no GPU and cannot run the Unreal Editor. Choosing UE5 would have produced
   documentation and no game. The brief forbids that ("do not create a fake demonstration").
3. A custom engine keeps every system testable headless: physics, AI, police, missions and save files are
   plain C++ over a `World` struct.

## What the custom engine gives up, and how we limit the damage

- **Visual ceiling.** There is no Nanite or Lumen. We use a stylized procedural art direction plus HDR,
  bloom, shadows, fog and wet reflections, which reads well at low cost.
- **Tooling.** There is no editor. Content is procedural and data-driven (missions and the city generator
  are data plus code).
- **Future flagship.** If the project gets a real team and drops pre-Windows-10 targets, the game logic
  (AI, wanted system, missions) is engine-agnostic C++ and could be ported into UE5 as a gameplay module,
  with UE5 handling rendering and content.
