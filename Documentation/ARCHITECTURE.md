# Architecture

```
                 +-------------------------------------------------------------+
                 |                        Game (Game/)                         |
                 |  main loop · fixed 60 Hz simulation · input mapping ·       |
                 |  player controller · camera · interactions · save/load      |
                 +------+--------------+---------------+---------------+-------+
                        |              |               |               |
              +---------v--+   +-------v------+  +-----v------+  +-----v------+
              |  World     |   |  Renderer    |  |  Audio     |  |  UI / HUD  |
              | (state)    |   | (interface)  |  | (synth)    |  | (2D tris)  |
              +-----+------+   +--+--------+--+  +-----+------+  +------------+
                    |             |        |           |
     +--------------+------+   GL 3.3   GL 1.1     Platform (interface)
     |  Systems (free funcs) |   backend  backend       |
     |  Traffic · Peds ·     |                      SDL2 backend (Win/Linux)
     |  Police · Missions ·  |                      [planned: raw Win32 for Win9x]
     |  Vehicle physics      |
     +----------+------------+
                |
     +----------v-----------+    +-------------------+
     |  City (World/)        |--->| StaticWorld       |
     |  districts, roads,    |    | (Physics/) AABB   |
     |  POIs, instances,     |    | spatial hash, ray |
     |  chunks (LOD)         |    | casts, LOS        |
     +-----------------------+    +-------------------+
```

## Key design rules

1. **The simulation never touches graphics or OS APIs.** `World` plus the system functions form a pure C++
   layer. This lets `--selftest` and `ngow_tests` run the whole game headless.
2. **One render contract:** oriented boxes (`BoxInstance`, 64 bytes: a 3×4 transform plus color and a
   material code). Each backend interprets the material code: procedural windows, road markings, water,
   emissive neon, glass, paint and so on. The GL 3.3 backend draws them instanced. The GL 1.1 backend bakes
   them into vertex arrays on the CPU.
3. **Chunked static world.** Each 100 m city cell is a chunk with "major" instances (buildings, roads) first
   and "detail" instances (props) after. Distance LOD draws only the major range, frustum culling works per
   chunk, and shadows draw only nearby chunks.
4. **Fixed timestep** (1/60 s) with up to 5 catch-up steps. Pressed-once inputs apply to the first step only.
5. **Stable entity storage.** `vehicles` and `peds` vectors reserve their capacity up front and reuse slots,
   so indices and references stay valid during a frame.
6. **Deterministic generation.** The city derives entirely from a seed with per-cell hashed RNGs. Generation
   runs in parallel over rows using `std::thread`, and the output is identical regardless of thread count.
   A unit test verifies this.

## Threads

| Thread | Work |
|---|---|
| Main | input, simulation, render submission |
| Audio (SDL callback) | synthesis and mixing; parameters are exchanged under a mutex once per frame |
| Workers (startup) | parallel city generation |

## Rendering pipeline (GL 3.3)

1. Shadow pass: a 170 m radius ortho map that follows the camera, texel-snapped. Static chunks near the
   camera plus dynamic instances.
2. Sky: a full-screen triangle with gradient, sun, moon, stars and FBM clouds, rendered to HDR RGBA16F.
3. Instanced boxes: material shading, 3×3 PCF shadows, up to 32 point lights, a spotlight, wetness,
   reflections and exponential fog.
4. Bloom: bright pass, then 3 × separable Gaussian blur at half resolution.
5. Composite: exposure, ACES, saturation, gamma, vignette and dither, upscaled from the dynamic-resolution
   target.
6. HUD: textured triangles with the 5×7 font atlas.

## Wanted system data flow

```
crime event --> reportCrime(pos, heat)
                  |-- police with line of sight ---------------> heat now
                  |-- pedestrians with LOS --> witnessTimer --> (still alive?) --> heat
                  '-- nobody saw it, violent --> investigation (patrol visits the scene)
heat -> stars (1/3/6/10/16) -> dispatch quota, armed response (3+), helicopter (3+), roadblocks (4+)
seen by police?  yes: lastKnown = player, unseen = 0
                 no:  search radius grows; unseen > 8 + 5*stars --> evaded
```
