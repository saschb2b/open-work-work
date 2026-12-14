# The minimap shows the playable area

The in-game minimap frame shows a map's **playable area**: the terrain of `war3map.w3e` less the four margins
`war3map.w3i` stores (left, right, bottom, top, in tiles). World Editor draws `war3mapMap.blp` over exactly that area
([the editor's minimap](../../editor/minimap.md)), and 1.29.2 lays everything world-placed over the same area,
aspect-fit and centred in the frame: fog, unit contacts, the camera box, pings and clicks. Outside that band (the
letterbox of a map that is not square) the picture shows as authored, with no fog over it.

See also [minimap markers](minimap-markers.md), [fog and cinematics](fog-and-cinematics.md) and
[alerts and minimap pings](alerts-and-minimap-pings.md).

## Scripted camera bounds

Maps without a script use the playable rectangle. On scripted maps, the generated `main` normally sets
the editor bounds before `InitBlizzard`. Until that call all four camera bounds are zero, while
`GetCameraMargin` still reports the map's insets. On a flat TFT map with no call, the initial playable area
and minimap cover just (-512,-256) to (512,256). Calling `SetCameraBounds` later changes the minimap but
leaves the rectangle already saved in `bj_mapInitialPlayableArea` alone.

For #1187, pack `tools/parity/probes/stationary-contacts.j` as described in its header. At 800×600 the
seven stationary Shades span 105 pixels horizontally. Unit dots use the lower 128-unit tile edge on each
axis, including negative positions. Moving every Shade by (+48,+48) leaves all seven dots where they were.
At (+96,+96), only the four starting halfway up a tile move up a row. The same holds after setting the
camera bounds to (−512,−256)..(512,256), when the horizontal span drops to 53 pixels.

When `SetCameraBounds` changes the camera limits, 1.29.2 keeps
each original `GetCameraMargin` inset and moves that edge of the minimap projection by the same amount.
The map picture stays fixed. Contacts, the camera outline, pings and inverse clicks use `R_MinimapWorld`.
The fog UVs express that same rectangle relative to the whole terrain, with the north edge first.

For #1106, pack `tools/parity/probes/minimap-bounds.j` onto `(4)Borderlands.w3m`. With
`tools/oww.py retail` at 800×600, use `tools/parity/probes/step-shots-driver.py` with
`STEP_READY=bounds-ready.txt STEP_SECONDS=3 STEP_COUNT=4` and a scratch `STEP_SHOTS` directory.
The target stays at (0,0). The left upper Barracks stays at (-1800,1800).

| Bounds in world units | Overlay rectangle (x, y, width, height) | Retail Barracks centre in pixels |
| --- | --- | --- |
| Original | -4480, -4480, 8960, 8960 | 50.5, 496.5 |
| ±6000 on both axes | -6512, -6256, 13024, 12512 | 58.5, 504 |
| (-2400,-1600) to (4000,2400) | -2912, -1856, 7424, 4512 | 30, 496.5 |
| Original restored | -4480, -4480, 8960, 8960 | 50.5, 496.5 |

`games/warcraft-3/game/g_minimap_bounds.c` publishes that rectangle through the optional
`CS_MINIMAP_WORLD` configstring. The value `default` restores the original projection during play.
`SV_QueuePendingConfigStrings` skips empty strings, so sending an empty reset left clients zoomed in. The client
copies the four world coordinates into `viewDef_t.minimapWorld`. Loading republishes the rectangle
from the saved camera bounds. Neither the W3I nor the authored map picture changes.

## Console inset

The Human console on `(4)Borderlands.w3m` uses a 223 by 221 opening at (15, 728) on a
1280 by 960 canvas (#1126). Scale both axes by the window height divided by 960 and centre
the classic canvas horizontally. `UI_WriteMinimapFrame` supplies this rectangle for the
picture, overlays and click mapping. Scripted camera bounds only change the world rectangle.

Set `WIDTH` and `HEIGHT` in `tools/parity/probes/minimap-inset.j`, pack it with `maptool -script`
and run `python3 tools/oww.py retail MAP --size WIDTHxHEIGHT --fullscreen --clicks inset-click.txt --result inset-result.txt`.
A selected Peasant reports each right-click's world point. The map spans −4480 to 4480 on both axes.
Divide 8960 by the change in world units per pixel to get each dimension, then use the order at
any known pixel to recover the origin. Two runs at each size agreed to 0.001 pixel. Individual
clicks on the border sometimes missed, so use the issued coordinates to fit the rectangle.

| Screen | Left, top | Width, height | Pixel | Ordered point |
| --- | --- | --- | --- | --- |
| 800×600 | 9.375, 455 | 139.375, 138.125 | 113, 558 | 2181.738, −2201.484 |
| 1280×720 | 171.25, 546 | 167.25, 165.75 | 212, 587 | −2296.921, 2263.652 |
| 1920×1080 | 256.875, 819 | 250.875, 248.625 | 443, 1005 | 2167.454, −2223.107 |

## How it was measured

Issue #509. `(2)BootyBay.w3m` (terrain 192x96 tiles from (-12544, -6400), margins 18 14 8 16, playable 160x72,
camera bounds 512 inside the playable area left and right, 256 at the bottom and top) with its `war3mapMap.blp`
replaced by one magenta 256x256 picture, melee start, run in 1.29.2 on a hidden 2560x1440 display (window 1920x1080),
framebuffer read with Xvfb `-fbdir` as in
[retail camera tracing](retail-camera-tracing.md#a-scripted-probe-on-a-hidden-display):

- The frame was 250 px. Fog darkened a band the frame's full width and 114 to 116 px high (115 of 256 is World
  Editor's `floor(72 * 256 / 160)` rows); above and below it the magenta stayed at full brightness.
- The band reaches the frame's left and right edges, so the edge is the playable area, not the camera bounds (those
  would have left about 6 px of bright magenta at each side), and not the whole terrain (a 2:1 band, 125 px).
- Gold mines near the map's sides sit at the frame's sides.

Writing the probe map: `maptool -imports` refuses to replace a map file (`W3_IMP_EXISTS`); a scratch program that
includes `tools/maptool.c` (with `main` renamed) opens the map with `W3Map_Open`, swaps `war3mapMap.blp`'s bytes for
`W3_WriteBLPJpeg` of a solid image and saves with `W3Map_Save`. 1.29.2 loads that map.

## Where the code is

- `games/warcraft-3/renderer/w3m/r_war3map_bounds.c` keeps the drawn map's `war3map.w3i` (`R_W3LoadMapInfo`, read at
  map load after `tr.world`): the flags (shore waves) and the margins. Margins the terrain cannot hold, or a map with
  no readable `war3map.w3i`, are logged and the minimap then spans the whole terrain.
- `R_MinimapWorld()` (declared in `renderer/r_game.h`, a game hook like `R_WorldSize`) is the playable area in world
  units. `renderer/r_draw.c` maps contacts, the camera box and pings (`R_MinimapPointForWorld`) and clicks
  (`R_TraceMinimap`) through it; points in the margin clamp to the frame's edge.
- `R_DrawMinimap` (`games/warcraft-3/renderer/r_game.c`) sizes the content rectangle from it and samples only the
  playable part of the fog grid (`R_W3MinimapFogUV`): the grid the game sends spans the whole terrain, and the
  margins' never-explored cells used to paint a black ring over the picture.
- `R_W3ParseMapInfo` skips the four game-version words of w3i format 28 and later (1.31+) before the strings.
- Tests: `tests/test_renderer_minimap_bounds.c` (`tools/oww.py test renderer-fow 'renderer_minimap.*'`).

## Never-explored ground

In the BootyBay probe never-explored ground was dimmed to 96 of 255, not black, because BootyBay (like every melee
map, and Legion TD Mega 3.44, whose "LEGION" banner lies inside its playable area) sets `war3map.w3i` flag `0x0010`,
"masked areas are partially visible". Explored-but-fogged ground keeps 192, not 96 as this page first assumed. Issue
#513 settled it with the same probe, flag set and cleared:
[the black mask and the dark mask](fog-and-cinematics.md#the-black-mask-and-the-dark-mask).

## Edge lines

1.29.2 draws a one-pixel line in `UI\MiscData.txt` `[Minimap]` `MinimapColorBorder` (60,60,70) along each long edge
of the band, across the whole frame: a wide map's top and bottom, a tall map's left and right (#1205). A square map
gets none, and neither does a nearly square one. Retail 1.29.2 shots (1280x800 PNG, the playable area's short/long
side ratio):

| Map | Playable cells | Ratio | Lines |
| --- | --- | --- | --- |
| BootyBay probe, `cmem.w3m` | 160x72 | 0.450 | top and bottom |
| Hero Line Wars 9.3, Map Tong Hop | 64x96 | 0.667 | sides |
| Battleships Crossfire 4.70 | 126x116 | 0.921 | top and bottom |
| Footman Frenzy 5.0 | 56x52 | 0.929 | top and bottom |
| Fight of Characters 9.1a | 84x88 | 0.955 | none |
| Cube Defense 5.2 | 120x116 | 0.967 | none |
| DotA 6.83c | 118x120 | 0.983 | none |

The lines sit at the exact ratio wherever they show (Battleships Crossfire's band is 123 of 134 px, 0.918).

**The cutoff is 121/128 (0.9453).** `tools/parity/probes/minimap-edge-cutoff.j` measured it (#1265). The probe
changes the area live: a live `SetCameraBounds` moves the minimap area with it, the camera margins kept (#1106). The
area is 9216 units wide, and every 3 s it takes another height. 1.29.2 drew the lines at 0.9452 and none at 0.9454,
both at 800×600 and at 1920×1080, so the cutoff is a ratio, not a pixel count. Only wide areas were swept.

The letterbox itself does not change at the cutoff. Fog and contacts stay in the band at every ratio, and only the
lines stop. At 800×600, 1.29.2 shows 3 light rows above and below the band from 0.944 to 0.96, with the grey lines on
rows 458 and 589 at 0.944.

The same probe map with `SetCameraBounds` to the whole world gives a 9216×8704 area (0.944), which 1.29.2 edges.

`R_DrawMinimapLetterbox` in `games/warcraft-3/renderer/r_game.c` draws the lines below `R_MINIMAP_EDGE_SQUARE`. Tests: `tests/test_renderer_minimap_border.inc`
(`tools/oww.py test renderer-model 'renderer_game.minimap_edges*'`). To find the lines in a shot, count pixels of
exactly (60,60,70) per row and column of the minimap.
