# Retail Weather Cells

How Warcraft III 1.29.2 turns one weather effect (`AddWeatherEffect(rect, id)`) into particle emitters, traced
statically in the hash-verified `Warcraft III.exe`
(`3f2ed0120d80578bf07e4423296dade1adfb959d59a2d20a7584224559570eed`). Open Work Work reproduces it in
`games/warcraft-3/renderer/r_weather.c` and `r_weather_cells.c` (issue #473). The rest of the weather path is in
[Weather](weather.md).

## The rule

1. **The terrain is a grid of 512-unit cells.** When the map loads, the weather manager (`0x007638b0`) copies the
   terrain's corner extent from the terrain object (`+0xc4`, written at `0x00734f5b` from the first and the last W3E
   vertex) and builds `floor(extent / 512) + 1` cells a side (`0x00764160`; the 512 is the float at `0x010dd638`,
   never written). Cell `(x, y)` spans `min + 512 * (x, y)` to `+512`; the last row and column reach past the map.
2. **An effect covers every cell its rectangle touches.** `AddWeatherEffect` (`0x00763af0`) clamps the rectangle
   into the grid, then visits every cell from the one holding its minimum corner to the one holding its maximum
   corner, both inclusive (`0x00763cf0`, `cvttss2si` of `(corner - min) / 512`). A rectangle wholly outside the map
   is clamped onto the edge cells.
3. **A cell has at most one emitter per category, owned by the first effect of that category.** The cell's
   `AddEffect` (`0x00795670`) looks for an emitter whose category (`+0x1e0`) matches; if there is one it only raises
   that emitter's reference count (`+0x1d8`), otherwise it builds a `CWeatherEmitter` (`0x00795c50`, 0x230 bytes)
   for the effect's row. The category is the first letter of the rawcode (`0x0076ea70`): `R` rain 0, `S` snow 1,
   `F` and `W` 2, every other letter (`L` rays of light, `M` Dalaran shield) -1, one shared slot.
4. **The emitter covers its whole cell.** It takes the cell's rectangle (`0x007963d0`), sets its width and length
   to the cell's extent and stands at the cell's centre (`0x007963f0`), not at the effect's rectangle. The row's
   `angx` and `angy` [tilt it](weather.md#size-and-motion-in-1292) about that centre.
5. **It stands at the cell's mean ground height plus the row's `height`.** `0x00738d60` averages the heights of
   the terrain vertices inside the cell, both edges included (5 x 5 for a whole cell); `0x007963a0` adds the row's
   `height` column.
6. **A cell's enabled emitters share the rate.** Emitters start disabled (`0x0097e5c0(0)`, bit 1 of `+0x194`).
   After every add, remove and enable, `0x00795b50` counts the cell's enabled emitters `n` and sets each one's rate
   (`+0xa8`) to `emrate * (1 / n)` (`0x00796370`). The emitter update then accrues that rate per second
   (`ParticleEmitter_Update`, `0x0097d170`, [rate semantics](weather.md#retail-rain-emission-density)).
7. **Enable and remove find the emitter by rawcode** (`+0x1dc`; `0x00795ad0`, `0x007959b0`), not by category.
8. **Only visible cells emit.** Each cell keeps a visibility flag (`+0x24`, `0x00795be0`); emitters of a cell
   that is not in view do not emit.
9. **`particles` is not read.** The game's `CWeatherDB` column list (`name`, `texDir`, `texFile`, `alphaMode`,
   `height`, ... `useFog`, `version`, 44 names beside `"emrate"` at `0x00eb12f4`) has no `particles`; it is
   World Editor data.

## What it explains

- **Sheep Tag v8.0** (`CreateRegions`): `LRaa` over `gg_rct_Fence_Zone` (-672, -1408 to 128, -544), then `LRaa`
  is enabled, then `RAlr` over the south and `LRma` over the whole map. `LRaa` and `LRma` share category -1, so the
  pen's cells keep `LRaa`'s emitters at the full 2 a second each and `LRma` adds none there; every other cell gets
  an `LRma` emitter at 0.9 a second. One emitter for the whole pen gave about 3 live rays.
- **Prologue01**: `Starting_Area_Rain` (-7424, -3840 to -3840, -256) on terrain corners (-8192, -4096), 129 x 97
  vertices, covers cells x 1..8, y 0..7: 64 `RLhr` emitters. The density trace saw 23 of them emitting, the cells
  the opening camera shows (rule 8).

## Open Work Work

| Retail | Open Work Work |
|---|---|
| Grid from the terrain corners | `R_WeatherGrid`: `tr.world->center` to `+ (width - 1, height - 1) * 128` |
| Cells an effect covers | `R_WeatherCellRange` |
| First effect of a category owns a cell | `R_WeatherSync` replays the effects on each cell's `weatherEmitter_t`s (`R_WeatherApply`): new effects join in handle order (creation order), the first of a category makes the emitter, later ones add a reference |
| Emitter covers its cell | `R_WeatherSpawn` places particles anywhere on a plane of `R_WeatherCellRect`'s size, tilted by `R_WeatherTurn` |
| Mean vertex height | `R_WeatherCellHeight`, cached per cell until the map or the grid changes |
| `emrate / n` among enabled emitters | `R_WeatherEmitCell`; a disabled emitter keeps its category |
| Enable and remove by rawcode | `R_WeatherApply` enables and drops references only on an emitter of the effect's own rawcode, so an emitter outlives its creator while effects of another rawcode hold it, drawing the creator's row |
| Fractional credit per emitter | `weatherEmitter_t.accum`, from zero for a new emitter |
| Visible cells emit | Cells inside the camera-local window (`R_WeatherEmissionBounds`) whose box from ground to highest emitter meets the camera frustum (`R_WeatherCellVisible`) |
| No `particles` cap | No cap; a full shared particle pool stops the frame's spawns |

Not reproduced:

- The client sees the effects' states, not the script's calls. An effect added and removed between two snapshots,
  or a reload, loses the history an emitter's owner and reference count depend on: such a client rebuilds the cells
  from the effects alive, in handle order. A change of rawcode or rectangle under one handle is replayed as a removal
  and a new effect.
- Retail's per-cell visibility flag (`+0x24`, `0x00795be0`) is not traced; the frustum test against the cell's box
  stands in for it.

## Tests

`tests/test_mdx_ui_weather_cells.inc` (`make test-mdx-ui`): emission per overlapped cell, whole-cell coverage,
first owner of a category, the rate split and the disabled owner, and the mean vertex height;
`tests/test_mdx_ui_weather_emitters.inc`: an emitter outliving its creator, enabling by rawcode, and only cells in
view emitting.

## Reproduce the trace

```sh
objdump -d -M intel --no-show-raw-insn "$WC3DATA/Warcraft III.exe" > war3.asm
grep -n "0xeb70c4" war3.asm          # CWeatherEmitter vtable stores: its constructor 0x795c50 and destructor
grep -n "call   0x795670" war3.asm   # the one caller, 0x763cf0, walks an effect's cells
grep -n "call   0x795580" war3.asm   # CWeatherArea per cell, built in 0x764160
```

The RTTI names `.?AVCWeatherEmitter@@`, `.PAVCWeatherArea@@` and `.?AVCWeatherDB@@` are in `.data`; the
complete-object locators lead to the vtables above.
