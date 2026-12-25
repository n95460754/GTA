# Assets

Today **every asset is generated procedurally at runtime**:

| Asset type | Source |
|---|---|
| City, buildings, props, vehicles, characters | `World/City.cpp`, `Vehicles/Vehicle.cpp`, `Characters/Character.cpp` (boxes + material codes) |
| Materials (windows, road markings, water, neon, glass…) | Shaders in `Engine/Render/ShadersGL33.h` |
| Font | Hand-authored 5×7 bitmap font in `Engine/Render/Font5x7.h` |
| Music (3 radio stations) and all sound effects | Synthesized in `Audio/Audio.cpp` |
| Dialogue | `Missions/Missions.cpp`, `Characters/Character.cpp` |

Policy for future assets:
- Only original work or assets under licenses that allow redistribution (CC0, CC-BY with attribution in
  `Assets/CREDITS.md`).
- No assets, names or music from existing commercial games.
- Mesh assets should be glTF 2.0, under `Assets/Meshes/<category>/`.
