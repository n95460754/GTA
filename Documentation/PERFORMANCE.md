# Performance profiles

| Profile | Draw distance | LOD | Shadows | Bloom | Render scale | Traffic | Peds | Point lights | Renderer |
|---|---|---|---|---|---|---|---|---|---|
| Ultra | 1500 m | 650 m | 4096² | yes | 1.0 | 60 | 80 | 32 | GL 3.3 |
| High (default) | 1100 m | 420 m | 2048² | yes | 1.0 | 45 | 60 | 24 | GL 3.3 |
| Medium | 750 m | 300 m | 1536² | yes | 0.85 | 30 | 40 | 16 | GL 3.3 |
| Low | 480 m | 200 m | off | no | 0.7 | 18 | 24 | 8 | GL 3.3 |
| Legacy | 380 m | 150 m | off | no | — | 10 | 12 | 0 | GL 1.1 |

**Dynamic resolution** (on by default in Ultra to Low) lowers the 3D render scale to 0.55× when the frame
time exceeds the target by more than 15%, and raises it again when there is headroom. The HUD always
renders at native resolution.

## Measured numbers

These were measured in a headless container: Mesa **llvmpipe software rendering** on 4 CPU cores, no GPU,
1280×720, night rain driving scene. They include simulation time. They are useful as relative
numbers between profiles. They do not show GPU performance: any discrete GPU from the last decade is
dramatically faster.

| Profile | ms / frame (software) | Draw calls | Instances drawn |
|---|---|---|---|
| Ultra | 113 | 214 | 11,591 |
| High | 90 | 196 | 9,069 |
| Medium | 67 | 138 | 6,584 |
| Low | 26 | 50 | 2,214 |
| Legacy (GL 1.1) | 10 | 56 | 1,970 |

Simulation alone: the headless self-test simulates about 143 s of gameplay (8,575 fixed steps with about 30
cars and 35 pedestrians) in well under a second on the same CPU.

Reproduce with `./Tools/benchmark.sh`.

## Memory

- Static city: about 43k instances × 64 B ≈ 2.8 MB of GPU buffer (GL 3.3). The legacy path expands this to
  CPU vertex arrays, about 30 MB at full detail (the Legacy profile generates fewer props).
- Collision: about 8k AABBs in a 25 m spatial hash.
- No textures except a 96×48 font atlas, so texture streaming is not needed today. If texture assets are
  added later, the chunk system is where streaming would hook in.

## Battery

The game has no frame cap beyond vsync (on by default). On laptops, Low with vsync is the
battery-friendly choice. A dedicated "battery" option (30 fps cap) is on the roadmap.
