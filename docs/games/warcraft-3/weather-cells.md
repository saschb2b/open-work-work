# Warcraft III Weather Cells

How retail 1.29.2 turns one weather effect into particle emitters, reconstructed from the hash-checked
`Warcraft III.exe` (SHA-256 `3f2ed0120d80578bf07e4423296dade1adfb959d59a2d20a7584224559570eed`) and reproduced by
`games/warcraft-3/renderer/r_weather_cells.c` (issue #473). The weather lifecycle, `Weather.slk` and the particle
look are in [Weather](weather.md).

## The rule

1. **A grid of 512-unit cells** (`CWeatherArea`, the float at VA `0x010dd638` is `512.0`) is laid over the terrain
   from its minimum corner when a map loads (VA `0x00764160`): `int(span / 512) + 1` cells on each axis. The corner and
   extent are the terrain's vertex grid (`war3map.w3e`'s center offset and size).
2. **`AddWeatherEffect(rect, id)`** clamps the rectangle to that extent and covers every cell from
   `int((min - corner) / 512)` to `int((max - corner) / 512)` on each axis, both inclusive (VA `0x00763af0`,
   `0x00763cf0`). A cell emits over all of itself, even where the rectangle covers only a corner of it.
3. **One emitter per cell and category** (`CWeatherEmitter`, VA `0x00795670`). The category is the rawcode's first
   letter (VA `0x0076ea70`): `R` rain, `S` snow, `F`/`W` fog and wind, every other letter (`LRaa`, `LRma`, `MEds`)
   one shared slot. The first effect of a category to cover a cell creates the emitter with its own row, disabled;
   later effects of that category only add a reference.
4. **`EnableWeatherEffect`** switches, in each covered cell, only an emitter its own rawcode created (VA
   `0x00795ad0`). **`RemoveWeatherEffect`** drops one reference from such an emitter and destroys it at zero (VA
   `0x007959b0`); it leaves an emitter of another rawcode untouched, reference included. So an emitter outlives its
   creator while another effect of the category still covers the cell.
5. **The cell shares its rate.** Each enabled emitter in a cell runs at `emrate / n`, `n` the cell's enabled emitters
   (VA `0x00795b50`, `0x00796370`). `emrate` is per second (VA `0x0097d170`).
6. **Position:** a particle spawns anywhere over its cell (`width`, `length` = the cell, VA `0x007963f0`,
   `0x0097f1c0`), at the row's `height` above the mean height of the cell's terrain vertices (VA `0x007963a0`,
   `0x00738d60`: 5 x 5 vertices for a 512 cell).
7. **`particles` is never read.** `CWeatherDB` reads 44 columns (`effectID` plus the table at VA `0x00eb11f0`) and
   `particles` is not one of them. In every shipped row it is `emrate * lifespan * 20`, World Editor metadata.
8. **Only visible cells update.** Prologue01's `RLhr` rectangle (-7424,-3840)-(-3840,-256) covers 64 cells of its
   grid (corner -8192,-4096); the density trace saw 23 emitting, about 1.85K live particles, which is 23 cells at
   `100 * 0.9` each less what was dying.

Sheep Tag v8.0 shows rules 3 and 4: `CreateRegions` adds `LRaa` over the pen and then `LRma` over the whole map.
Both are "other" category, so in the pen's cells `LRaa` owns the slot and `LRma`'s enable finds nothing of its own
there: the pen shows `LRaa`'s white rays, the rest of the map `LRma`'s blue ones.

## Open Work Work

`r_weather.c` keeps a `weatherGrid_t` (`r_weather_local.h`) laid over `R_W3TerrainExtent` and replays each
snapshot's changes on it in `R_WeatherSync`: removals, rawcode and rectangle changes, enable switches, then new
effects joining in handle order (handles count up on the server; snapshot order follows reusable slots).
`R_WeatherEmit` runs the enabled emitters of the cells inside the camera window that pass the camera frustum; the
shared particle pool (`MAX_PARTICLES`) is the only cap.

Not reproduced:

- Retail's exact visibility test is not traced: the frustum check against the cell from its ground to its highest
  emitter is ours.
- An effect removed before a client saw it, or a reload, cannot replay the history rule 4 depends on: such a client
  rebuilds ownership from the effects still alive, in handle order.
- Retail clamps an emitter's frame step to 0.5 s (VA `0x0097d170`); emission here follows the whole frame time.
- Retail rotates each emitter by `angx`/`angy` through a matrix (VA `0x007963f0`, `0x009982d0`, `0x00998330`,
  `0x00997570`) that also tilts the spawn plane; the direction here uses the conventional rotation, and `LRaa`'s rays
  lean differently from retail's (see [Deliberate Gaps](weather.md#deliberate-gaps)).
- `lati` and `long` are both drawn from `[-x, x]` in retail (VA `0x0097f1c0`); with `long=180`, every shipped row's
  value, that is the full circle the cone here already uses.

## Reproduce

Import a copy of the executable into Ghidra 12 (JDK 21) with default auto-analysis, about 10 minutes headless, then
open the project in the GUI and go to the addresses above:

```sh
export JAVA_HOME=path/to/jdk-21
path/to/ghidra_12.1.3_PUBLIC/support/analyzeHeadless /tmp/ghidra proj -import /tmp/war3.exe -max-cpu 12
```

The strings `.?AVCWeatherEmitter@@`, `.PAVCWeatherArea@@` and `TerrainArt\Weather` lead to the classes; the JASS
natives register at VA `0x004a0a5a` (`AddWeatherEffect` → `0x00763af0`, `RemoveWeatherEffect` → `0x00764850`,
`EnableWeatherEffect` → `0x00764be0`).

The regression tests are `tests/test_mdx_ui_weather_cells.inc` (`tools/oww.py test mdx-ui 'mdx_ui.wc3_weather*'`).
