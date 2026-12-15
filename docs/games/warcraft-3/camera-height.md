# Camera height

What ground the game camera's target stands on. 1.29.2's `GetCameraTargetPositionZ` with a zero Z offset is not the
ground under the target (`GetLocationZ`) but a smoothed copy of it, so a camera moved along a cliff or over a bump
rises and falls gently instead of by the cliff's height. Measured in [#1233](https://github.com/saschb2b/open-work-work/issues/1233).

## The rule

1. **Block means.** The map is cut into blocks of 4 by 4 cells (512 units) from its first vertex. A block's value is
   the mean of its 16 cells' corner means, so a vertex inside a block counts 1/16 of it, one on a block's border half
   that to each block, a block corner a quarter.
2. **Between block centres, bilinear.** The block values sit at the block centres (vertex 4k + 2 on each axis).
3. **Nine samples.** The camera's ground at (x, y) is that bilinear map read at (x, y) and at the eight points
   (x ± 500, y), (x, y ± 500), (x ± 500, y ± 500), weighted 1 at the target and the diagonals, 1.5 on the axes, the
   sum divided by 11.

The ±500 offset, 12 units short of a block, is why the camera's height bends within 12 units of each block centre
line; without it the rule would be plain bilinear between block centres, which a point between two centres disproves.

## Where it lives

| File | Role |
|---|---|
| `games/warcraft-3/common/w3_camera_height.h` | `W3_CameraHeight(map, x, y)`: the rule above, header-only, read from the vertices at each call (about 900 vertex reads) |
| `games/warcraft-3/common/world_w3.c` | `CM_GetCameraHeightAtPoint`: the game's copy, on `world.map` |
| `games/warcraft-3/game/core/g_main.c`, `core/g_camera_origin.h`, `api/api_camera.h` | `G_MakeServerOrigin`, `G_MakeCameraOrigin`, the orient and `CameraSetupApply` paths compose the target from it. `GetCameraTargetPositionZ` reports it |
| `games/warcraft-3/renderer/w3m/r_war3map.c` | `R_W3CameraHeightAtPoint`: the client draws the camera on the same function of the drawn vertices, plus terrain deformation offsets |

`CM_GetHeightAtPoint` stays the exact ground. `GetLocationZ` and new [point effects](ability-and-item-effects.md#jass-effect-handles)
also check the nearest corner for water.

On Lost Temple at `(1280, -6848)`, the 1.29.2 camera's target Z is 670.360. Open Work Work sent 669.961 in its
snapshots but rendered 690.921, because the client subtracted the exact ground at the target and added the smoothed
ground. This extra 20.96 units framed the Footman, Priest and Archer scenes about six pixels lower and one percent
narrower at 1024×768. Flat terrain made both height queries agree, so the effect disappeared there. Client prediction
and interpolation now use the camera-height query for both ends of a movement. [#2096](https://github.com/saschb2b/open-work-work/issues/2096)

Before #1233 the game used the exact ground and the renderer a box blur of radius 4 cells with 4 taps a side; on
Element TD's terrain the box blur missed retail by 28 units on average and the exact ground by up to its cliffs'
whole height.

## How it was measured

- `tools/parity/probes/camera-height-bump.py build/camh nodes` packs a flat 128-cell map with 49 single vertices
  raised by 512, each at a different offset to the block grid, and reads `GetCameraTargetPositionZ` at every block
  centre within 8 cells of a bump: the weight of a vertex at each offset, identical across all 49 bumps.
- `... lines` reads 81 points a quarter cell apart across one bump on three rows: what lies between block centres.
  A further run every 2 units around a centre showed the bend's 12-unit width.
- 153 points on Element TD 3.0's cliffs (lines of vertices and random points) match the rule to 0.0003 RMS, the
  rounding of `R2S`. A fine `GetLocationZ` grid there confirmed that retail's ground is the bilinear vertex height
  on cliff cells too.
- Reading 0.05 s and 0.95 s after `SetCameraPosition` gives the same value: no smoothing over time.

`t_camera_height.c` asserts retail's values for a bump on a block corner and on a block centre.

## Not measured

- A map whose cells are not a multiple of 4: the part blocks at its top and right edges read the edge vertices
  repeated.
- How the rule reads beyond the outermost block centres (here: the edge block's value).
- Whether the camera follows a terrain deformation (the renderer adds the deformation at the point) or water.

## See also

- [Retail camera tracing](retail-camera-tracing.md)
- [Client camera architecture](../../architecture/client.md)
- [Camera zoom](camera-zoom.md)
