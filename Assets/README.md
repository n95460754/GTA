# Assets

Geometry, music and sound are generated procedurally. Surfaces use **photo-scanned PBR textures**
(color + normal + roughness, 1024², 12 materials) from [Poly Haven](https://polyhaven.com), released as
**CC0 / public domain**. They live in `Assets/Textures/`, are listed in
[Textures/CREDITS.md](Textures/CREDITS.md) and can be re-downloaded with `Tools/fetch_textures.py`.
If the folder is missing, the game falls back to procedural materials.

Props near the player use **photo-scanned 3D models** from Poly Haven (CC0), converted to the engine's
`.mesh` format by `Tools/fetch_models.py`. See [Models/CREDITS.md](Models/CREDITS.md). The legacy GL 1.1
renderer draws them as simple boxes.

Procedural parts:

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
