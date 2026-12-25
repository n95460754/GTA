# NEXT GEN OPEN WORLD — Solmar Bay

An original open-world action-adventure prototype set in **Solmar Bay**, a fictional coastal city in the
fictional US state of **Coralina**. It runs on **Tidewater**, a small custom C++17 engine written for this
project, with a modern OpenGL 3.3 renderer and a separate OpenGL 1.1 legacy renderer.

All code, the city, the characters, the missions, the font and the music are original and generated
procedurally. The project contains no third-party game assets.

![Ocean Strip at night](Documentation/screenshots/02_ocean_strip_night.jpg)

| | |
|---|---|
| ![Day](Documentation/screenshots/01_ocean_strip_day.jpg) | ![Storm](Documentation/screenshots/03_storm_wet_roads.jpg) |
| ![Chase](Documentation/screenshots/04_police_chase_searchlight.jpg) | ![Helicopter](Documentation/screenshots/05_helicopter_over_downtown.jpg) |
| ![Penthouse](Documentation/screenshots/07_penthouse_interior.jpg) | ![Legacy renderer](Documentation/screenshots/08_legacy_gl11_renderer.jpg) |

All screenshots were rendered by the game itself (`--screenshot`) on Mesa's **software** rasterizer
(llvmpipe) inside a headless Linux container. No GPU was used.

## What is actually playable today

| Area | Implemented |
|---|---|
| World | 2.8 × 2.8 km procedural map: 12 districts (Downtown, Ocean Strip, Solmar Beach, Palmetto Heights, Sunset Grove, Port Ravello, Ironside, Airport, Sawgrass Marsh, Cypress Hollow, Gator Point, Keystone Isle), road graph with signals, causeway bridge to the island, ~43,000 static objects, 1,700 street lamps |
| Rendering (GL 3.3) | HDR, ACES tonemapping, bloom, sun shadow map with PCF, day/night cycle, volumetric-looking fog, wet roads with reflections in rain, animated water with fresnel, procedural lit windows, neon, 32 dynamic point lights, helicopter searchlight, LOD + frustum culling per city block, dynamic resolution |
| Rendering (GL 1.1) | Fixed-function vertex-array renderer with per-vertex lighting and GL fog, for old hardware |
| Player | Third and first person, walk, run, sprint with stamina, jump, swim, fall damage, pistol with ammo, aiming |
| Vehicles | 15 classes: compact, sedan, sports, muscle, SUV, pickup, van, box truck, bus, taxi, police, ambulance, motorcycle, speedboat, helicopter. Grip/drift physics, handbrake, damage, dents, smoke, fire, explosions, sinking, working head/tail/brake lights, sirens, first-person car interior |
| NPCs | Pedestrian types (residents, office workers, tourists, joggers, party-goers, shopkeepers, police) that depend on district and time of day. They walk sidewalks, cross at signals, chat, open umbrellas in rain, dodge, flee and cower |
| Traffic | Lane following on the road graph, traffic lights, safe distances, yielding to sirens, honking, district-specific vehicle mix, parked cars on driveways |
| Police | Original 5-star heat system. Crimes are only reported if a witness survives a phone call or police see the crime. Police search the last known position, which shows as a search circle, and lose you when you stay out of sight. Response escalates from patrols to pursuit, armed response, a helicopter with a searchlight and roadblocks. Includes traffic enforcement (red lights, speeding), crime-scene investigation and arrests |
| Emergency services | Ambulances drive to bodies and clear the scene |
| Missions | 5 story missions (dialogue, timed checkpoint races, stealing a vehicle, losing the cops, a boat run), plus taxi fares and the repeatable Runway Sprint |
| Economy | Clothing store (8 outfits), diner and restaurant (healing), gun shop (ammo and armor), garage (repair, respray, engine upgrades), gas stations, hospital, a free motel save point, and a $5,000 penthouse you can buy, with a real interior on top of a 132 m tower |
| Audio | Fully synthesized: engine, rotor and boat sounds, sirens with panning, rain, wind, ocean, gunshots, crashes, explosions, horns, thunder, and 3 original generative radio stations |
| UI | HUD, rotating minimap, full-screen map, pause menu with live quality switching, controls screen, district and radio notifications, subtitles, speech bubbles |
| Save | Plain-text versioned save file (F5 / F9 / motel / penthouse bed) |
| Input | Keyboard and mouse, plus SDL game controllers |

### What it is not (yet)

This is not a GTA VI–class production. The art style is deliberately **stylized**: everything is built from
procedural boxes. There are no scanned assets, skeletal animation, cloth, ragdolls or voice acting.
[ROADMAP.md](ROADMAP.md) lists what a full production would add, and
[Documentation/TECHNICAL_FEASIBILITY.md](Documentation/TECHNICAL_FEASIBILITY.md) explains why.

## Quick start (Linux)

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev libgl1-mesa-dev
./Build/build_linux.sh
./Build/linux/NextGenOpenWorld
```

On Windows, see [BUILDING.md](BUILDING.md). The cross-compiled `.exe` builds and links, but it has **not**
been run on real Windows yet. See [PLATFORM_SUPPORT.md](PLATFORM_SUPPORT.md).

## Controls

| Action | Keyboard / Mouse | Gamepad |
|---|---|---|
| Move / drive | WASD (arrows also steer) | Left stick, RT/LT |
| Look | Mouse | Right stick |
| Sprint / jump | Shift / Space | A |
| Enter / exit vehicle | F | Y |
| Interact / skip dialogue | E | X |
| Shoot / aim | LMB / RMB | RT / LT |
| Handbrake / horn | Space / Q | RB / L3 |
| Helicopter up / down | Space / Ctrl | A / B |
| Camera 1st/3rd person | V | R3 |
| Radio station | R | D-pad right |
| Taxi job (in a taxi) | T | — |
| Map / pause | M / Esc | Back / Start |
| Quick save / load / stats | F5 / F9 / F3 | — |

## Testing

```bash
./Build/linux/ngow_tests                    # 479 unit checks
./Build/linux/NextGenOpenWorld --selftest   # headless 150 s gameplay simulation
./Tools/capture_screenshots.sh              # renders every scene to PNG (needs xvfb-run)
```

## Repository layout

```
Engine/      core math, renderer abstraction, GL 3.3 + GL 1.1 backends, bitmap font
Platform/    platform abstraction + SDL2 backend (window, GL context, input, audio device)
Physics/     static collision world (spatial hash, circle push-out, ray casts, line of sight)
World/       procedural city generator, districts, roads, POIs, day/night and weather
Vehicles/    vehicle specs, physics, damage, visuals and interiors
Characters/  humanoid builder, outfits, NPC dialogue lines
AI/          traffic, pedestrians, police / wanted system / emergency services
Missions/    data-driven missions and side activities
Audio/       procedural audio engine and generative radio
UI/          2D drawing, HUD, minimap, map, menus
Game/        game loop, player controller, camera, interactions, save/load, settings, main()
Tests/       unit tests
Tools/       test, screenshot and benchmark scripts
Build/       build scripts and cross-compilation toolchains
Assets/      asset policy (everything is procedural today)
Compatibility/  per-platform notes (legacy Windows, retro edition, Linux, PS4 homebrew)
Documentation/  feasibility, engine decision, architecture, performance, game design
```

## Documentation

[BUILDING](BUILDING.md) · [INSTALLATION](INSTALLATION.md) · [PLATFORM_SUPPORT](PLATFORM_SUPPORT.md) ·
[ROADMAP](ROADMAP.md) · [CONTRIBUTING](CONTRIBUTING.md) ·
[Feasibility](Documentation/TECHNICAL_FEASIBILITY.md) · [Engine decision](Documentation/ENGINE_DECISION.md) ·
[Architecture](Documentation/ARCHITECTURE.md) · [Performance](Documentation/PERFORMANCE.md) ·
[Game design](Documentation/GAME_DESIGN.md)
