# Unbuildable footprint texels

Part of [Building construction](../building-construction.md).

A path texture's channels are three pathing bits per texel: red no-walk, green no-fly, blue unbuildable
(`LoadTGA` keeps the file's BGRA order, so `color32_t.b` is red and `.r` is blue). `stamp_entity_obstacle()` in
`server/sv_routing.c` stamps all three into `pathmap.original`, and `G_EvaluateBuildPlacement()` refuses a building
whose sampled cells meet `UNBUILDABLE` there, so another building's blue texels block placement like terrain does.
Blue-only texels stay walkable and flyable. Until December 2026 the blue channel was never stamped and a Farm could
stand flush against a Town Hall; on `(2)PlunderIsle` a computer Human walled its hall's south side that way
([Farms That Wall In The Miners](../player-ai-setproduce.md)).

The retail textures (`War3.mpq`, read with `mpqtool -mpq War3.mpq cat PathTextures\16x16Simple.tga`):

| Texture | Used by | Shape |
|---|---|---|
| `16x16Simple.tga` | Town Hall, Keep, Castle, Great Hall, Stronghold, Fortress (`htow` `hkee` `hcas` `ogre` `ostr` `ofrt`) | 12x12 red and blue centre, 2-texel (64-unit) blue-only ring |
| `12x12Simple.tga` | Barracks, Arcane Sanctum, Arcane Vault, Graveyard, Altars and more (`hbar` `hars` `hvlt` `ugrv` ...) | 8x8 red and blue centre, 2-texel blue-only ring |
| `16x16Goldmine.tga` | Gold Mine, Entangled and Haunted Gold Mine (`ngol` `egol` `ugol`) | 8x8 red and blue centre, 4-texel (128-unit) blue-only ring |
| `4x4SimpleSolid.tga`, `8x8SimpleSolid.tga` | Farm, towers; Blacksmith, Gryphon Aviary (`hhou` `hgtw`; `hbla` `hgra` ...) | red and blue throughout, no ring |

(From `Units\UnitData.slk`'s `pathTex` column in `War3x.mpq`.)

**Evidence (1.29.2 Legacy under Wine, December 2026).** A probe map (PlunderIsle's script plus a function run one
second in) created a Town Hall on open, buildable ground and issued Peasant build orders, reading
`IssueBuildOrderById`'s result and the Farms standing 20 s later (written out with `PreloadGenEnd`):

| Farm centre from the hall's centre | Footprint against the hall | Order | Farm built |
|---|---|---|---|
| (0, -256), (-256, 0) | flush against the no-walk centre, over the 64-unit ring | `false` | no |
| (0, 320) | flush against the outside of the ring | `true` | at (0, 320) |
| (288, 0) | snaps outward | `true` | at (320, 0) |

So a building may not cover another building's blue texels and a hall always keeps a 64-unit walkable ring.
`IsTerrainPathable` reported neither no-walk nor unbuildable even inside the hall's centre: in 1.29.2 it reads
terrain pathing only, not building footprints. The same probe showed retail snapping a 4x4 building's centre up to
the next 64-unit line (ordered x 600 placed at 640, y -270 at -256), where `G_SnapBuildingPoint()` floors (600 to 576);
that snap difference is not fixed here.

**Reading, not checked.** World Editor's own pathing rebuild (`W3_ReadFootprint` in
`games/warcraft-3/common/w3_pathing.c`, which `maptool -pathing` matches cell for cell against retail `war3map.wpm`)
also turns blue texels into `UNBUILDABLE`, the same reading for doodads. `G_EvaluateBuildPlacement()` samples only the
placed building's own red texels (`G_PathCellUsed`), so a Town Hall may still be placed with its ring over a Farm.
Whether retail also checks the placed building's blue ring against what is already there is open: a second probe
ordering Town Halls with their ring over and flush against a Farm refused both, but its site stood about 1100 units
from another start's hall and mine, so the refusal may have another cause; the re-run on a more open site lost the
GPU device under Wine (DXVK `VK_ERROR_DEVICE_LOST`) before writing its results. The probe scripts are plain JASS
appended to a map's `war3map.j` and written with `maptool -script MAP -data War3.mpq -data War3x.mpq -j FILE -save
OUT`; retail starts one with `"Warcraft III.exe" -window -loadfile 'Z:\path\to\OUT.w3m'`, and `PreloadGenEnd` writes
to `Documents\Warcraft III\CustomMapData\` in the Wine prefix.

`games/warcraft-3/game/tests/t_unbuildable_ring.c` serves the two retail textures, stamps a Town Hall and checks the
ring's flags and walkability, and a Farm flush against each side of the centre (refused) and flush against each side
of the ring's outside (placed).
