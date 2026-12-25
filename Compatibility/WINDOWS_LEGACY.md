# Legacy Windows (7, Vista, XP)

## What exists
- `Engine/Render/RendererLegacyGL.cpp`: a renderer that uses only OpenGL 1.1 entry points (vertex/normal/
  color arrays, `GL_LIGHT0`, `glFog`, `GL_ALPHA` textures). No shaders, VBOs or FBOs. Tested on Mesa
  llvmpipe through a compatibility context.
- Automatic fallback: if a GL 3.3 core context cannot be created, `PlatformSDL` creates a default context
  and the game selects the legacy renderer.
- The `Legacy` quality profile uses smaller draw distances, fewer props, 10 cars, 12 pedestrians, no dynamic
  lights, shadows or post-processing.
- A 32-bit build: `Build/windows-x86/NextGenOpenWorld.exe` (PE32, subsystem version 5.x).

## Open questions (must be verified on real machines)
| Question | Why it matters | How to verify |
|---|---|---|
| Does SDL2 2.30 still start on XP SP3? | Newer SDL2 releases may use Vista+ APIs | Run the x86 build on XP; if it fails, rebuild against an older SDL2 (2.0.x LTS-era) |
| Does the mingw-w64 posix-thread runtime (winpthreads, statically linked) load on XP? | `std::thread` is used for city generation | Use the `win32` thread model plus a single-threaded generation fallback |
| Driver GL version on XP-era GPUs | GL 1.1 is guaranteed; 1.3+ isn't | Already handled: the legacy renderer needs only 1.1 |

## Recommended settings
`NextGenOpenWorld.exe --profile=legacy` (or `--legacy`), 1024×768 window.
