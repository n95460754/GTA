# Contributing

## Ground rules

1. **Originality.** Don't add copyrighted game assets, names, maps, music or code from other games.
   Everything in the repo is original or procedurally generated.
2. **Never break the loop.** Before you open a PR, run:
   ```bash
   ./Build/build_linux.sh && ./Build/linux/ngow_tests && ./Build/linux/NextGenOpenWorld --selftest
   ```
3. **Keep the simulation headless.** Code in `AI/`, `Missions/`, `Physics/`, `Vehicles/` (physics part),
   `World/` and `Game/World*` must not call GL, SDL or OS APIs.
4. **Be honest about platforms.** Only mark a platform as tested in PLATFORM_SUPPORT.md if you actually ran
   it, and record what you ran it on.
5. **Stability over features.** A new system ships with at least one unit test or a self-test step.

## Code style

- C++17, 4-space indent, `camelCase` functions, `PascalCase` types, trailing `_` for private members.
- No exceptions or RTTI in hot paths. Avoid allocations per frame where practical.
- Keep headers light. Use forward declarations where possible.
- Every file starts with a one-line comment saying what it is for.

## Adding things

- **A district:** add an enum value in `World/City.h`, classify it in `City::classify()`, write a
  `genXxx()` builder in `City.cpp`, and add colors in `UI/Hud.cpp:mapColor`.
- **A vehicle:** add a `VehicleClass`, a row in `kSpecs` (Vehicle.cpp), and visuals in
  `buildVehicleVisual`.
- **A mission:** append a `MissionDef` in `MissionSystem::build()` using the existing objective types.
- **A renderer backend:** implement `Renderer` (Engine/Render/Renderer.h) and select it in
  `Game::initPlatform`.

## Screenshots

`./Tools/capture_screenshots.sh` renders every scene preset through Xvfb into `Build/screenshots/`.
Attach before/after images to visual PRs.
