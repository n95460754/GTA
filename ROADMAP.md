# Roadmap

Legend: ✅ done · 🟡 partial · ⬜ not started

## Phases from the brief

| # | Phase | Status | Notes |
|---|---|---|---|
| 1 | Research & architecture | ✅ | [Feasibility](Documentation/TECHNICAL_FEASIBILITY.md), [engine decision](Documentation/ENGINE_DECISION.md), [architecture](Documentation/ARCHITECTURE.md) |
| 2 | Engine & project foundation | ✅ | Tidewater engine, CMake, SDL2 platform layer, GL loader, two renderers |
| 3 | Player controller & camera | ✅ | 1st/3rd person, sprint/jump/swim, aiming, camera collision |
| 4 | Vehicles & physics | ✅ | 15 classes incl. bike, boat, helicopter; damage; collisions |
| 5 | Open-world environment | 🟡 | 12 districts, 2.8 km². Missing: elevation, highways/overpasses, enterable shops |
| 6 | NPC & traffic AI | 🟡 | Signals, lanes, routines by time/district, witnesses. Missing: lane changes, per-NPC schedules (home/work) |
| 7 | Missions & gameplay | 🟡 | 5 story missions + 2 side activities. Missing: cutscenes, more content |
| 8 | Graphics & audio | 🟡 | HDR/shadows/bloom/wet roads, synthesized audio + 3 radio stations. Missing: real meshes, skeletal animation, voice |
| 9 | Save system & UI | ✅ | Save/load, HUD, minimap, map, pause menu |
| 10 | Platform compatibility | 🟡 | Linux tested; Windows x64/x86 builds; legacy GL 1.1 renderer. Missing: real-hardware Windows tests, Win32 retro backend |
| 11 | Testing & optimization | 🟡 | 488 unit checks + headless self-test + screenshot capture. Missing: GPU profiling, CI pipeline |
| 12 | Packaging & installation | 🟡 | `cmake --install`, Windows folder build. Missing: AppImage, installer |

## Next milestones

### M1 — Verify on real hardware
- Run the Windows x64 build on Windows 10/11 and the x86 build on Windows 7 and XP. Record the results in
  PLATFORM_SUPPORT.md.
- Run on a physical Linux GPU (AMD/NVIDIA/Intel) and capture frame times per profile.
- Add GitHub Actions CI: Linux build + tests + self-test, Windows cross build, and screenshot artifacts
  via Xvfb.

### M2 — World depth
- Terrain elevation, highway ring with overpasses, tunnels.
- Enterable interiors for shops (reusing the penthouse approach).
- Per-NPC schedules (home → work → lunch → home) using persistent IDs.
- Lane changes and overtaking in traffic; buses that stop at bus stops.
- Fire trucks responding to vehicle fires.

### M3 — Content & presentation
- A mesh asset pipeline (glTF import into a new `MeshInstance` render contract) alongside boxes.
- Skeletal animation for characters; simple ragdolls.
- More story missions and a mission scripting format loaded from text files.
- Fixed-wing aircraft at the airport.
- Vehicle customization UI (colors, wheels).

### M4 — Platform expansion
- Vulkan backend for modern Linux/Windows.
- Raw Win32 + WGL platform backend and C++98 subset build for the Retro Edition (Win95/98/2000).
- Linux ARM64 build verification; AppImage packaging.
- A 30 fps battery-saver mode.
