# Warcraft III Weather

## Contract

Warcraft III weather is a map/JASS-owned presentation effect.  The authoritative
visual definition is `TerrainArt\Weather.slk`; a weather rawcode such as `RAhr`
selects one SLK row.  It is not an MDX model entity and it does not change
pathfinding, fog-of-war simulation, combat, or unit state.

A map's weather has one source, its script: JASS `AddWeatherEffect(rect, id)`
makes a disabled handle, which becomes visible after
`EnableWeatherEffect(handle, true)` and is destroyed by
`RemoveWeatherEffect(handle)`. Creating a weather effect and turning it on are
separate operations, as in GUI triggers.

### Script Weather Only

World Editor stores the map's weather twice: in its own files, and in the
`war3map.j` it generates from them.

| Authored in | World Editor writes into `war3map.j` | The game reads the file |
|---|---|---|
| `war3map.w3i` global weather (TFT format 25+) | `main`: `set we = AddWeatherEffect( Rect(...), 'RAlr' )`, `call EnableWeatherEffect( we, true )` | yes, but not its weather |
| `war3map.w3r` region weather | `CreateRegions`: the same two lines over `gg_rct_<name>` | no |

Retail 1.29.2 draws only the weather the script creates (issue #430):

- `Warcraft III.exe` names the map files it opens by extension (`.w3e`,
  `.w3i`, `.doo`, `.wpm`, `.shd`, `.mmp`, `.wts`, the object files); `.w3r`,
  `.w3c`, `.w3s`, `.wtg` and `.wct` appear only in `World Editor.exe`
  (`strings -n 3 'Warcraft III.exe' | grep -x '\.w3.'`).
- A copy of `(2)EchoIsles.w3x` whose `main` names `LRaa` while its
  `war3map.w3i` still names `RAlr` drew `LRaa` and no `RAlr`-coloured draw in a
  6 s capture ([alphaMode 1](#alphamode-1-additive)).

So the game starts no weather from `war3map.w3i` or `war3map.w3r`; until
issue #430 it started both as well, and stock `(2)EchoIsles.w3x` ran two `RAlr`
effects. A map with no script has no `main` and no weather; the game already
plays nothing of such a map (its units are the script's too). The map editor
keeps the script's weather lines in step with Map Properties and the region
dialog (`W3_MainEnv`, `W3_JassRegions` in `games/warcraft-3/common/`,
[map script](../../editor/map-script.md)).

## Data Flow

```text
            JASS weather natives (war3map.j)
                         |
                         v
games/warcraft-3/game/world/g_weather.c
  stable level weather registry
                         |
                         | generic reliable GameCommand payload
                         v
client/cl_parse.c -> refExport_t.GameCommand
                         |
                         v
games/warcraft-3/renderer/r_weather.c
                         |
                         +-> TerrainArt\\Weather.slk typed row
                         +-> map-scoped texDir\\texFile.blp texture
                         +-> shared cparticle_t pool
                         v
                    alpha pass
```

The shared client does not interpret `wc3_weather`; it forwards opaque game
commands through the selected renderer callback.  This follows the game-boundary
rule in `docs/architecture/server-selected-effects.md`.

## W3R Weather Fields

A region's weather is the `weather_id` of its version-5 `war3map.w3r` record.
Only the map editor reads the file (`games/warcraft-3/common/w3_regions.c`,
[regions and cameras](../../editor/regions-and-cameras.md)); the game does not
([Script Weather Only](#script-weather-only)). A v5 disk record is:

```text
float left, bottom, right, top
cstring name
int region_id
fourcc weather_id
cstring ambient_sound
byte blue, green, red, alpha/reserved
```

Format reference: ChiefOfGxBxL/WC3MapSpecification `Regions/5.md`.

## Weather.slk

The renderer owns a typed `Weather.slk` schema because these rows are
presentation data, not gameplay unit metadata.  It first tries the map-scoped
`TerrainArt\Weather.slk`, then falls back to the base game file.  This preserves
map-import overrides without adding WC3 paths to shared renderer code.

`texFile` is the Warcraft texture basename rather than a filename with an extension; the renderer appends `.blp` after combining it with `texDir`.

The schema includes:

- `effectID`, `texDir`, `texFile`;
- `alphaMode`, `useFog`;
- `height`, `angx`, `angy`;
- `emrate`, `lifespan`, `particles`;
- `veloc`, `accel`, `var`;
- `texr`, `texc`;
- `head`, `tail`, `taillen`;
- `lati`, `long`, `midTime`;
- start/mid/end RGB, alpha, and scale;
- head/tail UV stage fields;
- `AmbientSound`, `version`.

`particles` is World Editor data only: the game's own `CWeatherDB` column table
(`Warcraft III.exe` 1.29.2, the name list beside `"emrate"` at VA `0x00eb12f4`)
holds 44 columns from `name` to `version` and has no `particles`. Open Work
Work parses it with the rest of the row and caps nothing with it.

Representative shipped rain (`RAhr`) uses `rainTail`, a negative velocity, a
short lifespan, and `tail=1`; do not hard-code those values.  Community extracts
of Blizzard's `Weather.slk` document the column names and shipped values; the
map's SLK remains authoritative at runtime.

## Particle Rendering

`r_weather.c` emits from retail's 512-unit weather cells
([Retail Weather Cells](#retail-weather-cells)): each cell an effect's
rectangle touches gets an emitter that covers the whole cell and accrues the
authored `emrate` per second, shared among the cell's enabled emitters.
`r_weather_cells.c` holds the grid, the categories, each cell's emitter height
and each cell's emitters, which keep the creating effect's row, rawcode and
reference count between frames. Only cells inside a camera-local world window
and the camera frustum emit, so map-wide weather does not allocate particles
across the entire map.

A cell's emitter is a plane as large as the cell. It stands over the cell's middle at its emitter height plus the
authored `height`, and `angy` turns it about the y axis before `angx` turns it about the x axis. The other motion
columns act on the particles that leave that plane upright ([measured](#size-and-motion-in-1292)): `veloc` is the
signed speed, `var` a share of it to either side, `lati` the spread, `long` the turn of the plane it spreads in, and
`accel` a pull straight down. Weather uses renderer-local xorshift state rather than gameplay RNG.

The shared particle representation has an optional generic world-space `tail`
vector.  A zero vector keeps the camera-facing billboard path.  A non-zero
vector renders a camera-facing quad from `position - tail` to `position`; WC3
weather sets that vector from `velocity * taillen`.  `head=1`, `tail=1` now
creates both primitives from the same spawned weather particle state instead of
discarding the authored head.

Start/mid/end RGB/alpha and scale reuse the shared particle interpolation.
Weather also supplies separate head/tail `hUV*` / `tUV*` atlas-frame curves,
interpolated across the same authored `midTime`; ordinary shared particles keep
the existing full-lifetime atlas animation unless they opt into that curve.

Open Work Work multiplies weather texture and particle color and blends by the
row's `alphaMode`, as retail traces show it: `0` is ordinary source-alpha
blending (`BLEND_MODE_BLEND`), `1` is alpha-weighted additive (`BLEND_MODE_ADD`,
`GL_SRC_ALPHA, GL_ONE`). Retail also applies a `4/255` alpha-test cutoff to
both that Open Work Work does not currently reproduce. See
[Retail Weather Alpha](#retail-weather-alpha) for the evidence, parity gap, and
reproducible probe. No shipped row has another `alphaMode`; such a value is
untraced, keeps mode 0's blend and is reported once when the row resolves.

Weather draws over every model and effect of the view, whatever their priority planes
([measured](mdx-materials.md#the-world-view) with snow); its particles have the plane `WEATHER_PRIORITY`.

### Size and motion in 1.29.2

Measured with `tools/parity/probes/weather-rows.py`, a map whose own `Weather.slk` holds the shipped rows and twelve
rows with one column changed each, over black ground (issue #3163):

| Column | 1.29.2 | Ours before |
|---|---|---|
| `scale` | Half the width: a row at 100 draws 200 units across. Along the path a tail is `veloc * taillen` long | The whole width, and never more than 15.9 |
| `angx`, `angy` | The whole emitter tilts with the direction, `angy` first. A negative speed drifts to +y for a positive `angx` and to -x for a positive `angy` | Only the direction turned, `angx` first |
| `var` | A share of the speed: 0.5 gives 0.5 to 1.5 times `veloc` | Half of it added to the speed in units |
| `accel` | Pulls down, whatever the path | Along the path |
| `lati`, `long` | Up to `lati` to both sides of the plane's upright, in a plane turned up to `long` about it. At `long` 0 the particles spread along x only; every shipped row has 180, a full cone | A full cone, `long` unread |

The size of the rectangle changes nothing but [the cells it touches](weather-cells.md): dungeon fog, wind and snow over
100 x 100 fill one 512-unit cell, as over the whole map they fill all of them.

## Retail Weather Alpha

| `alphaMode` | Retail blend (traced) | Shipped rows | Open Work Work |
|---:|---|---|---|
| 0 | `GL_SRC_ALPHA`, `GL_ONE_MINUS_SRC_ALPHA` | `RLhr`, `RLlr`, `SNbs`, `SNhs`, `SNls` | `BLEND_MODE_BLEND` |
| 1 | `GL_SRC_ALPHA`, `GL_ONE` | `RAhr`, `RAlr`, `MEds`, `FD*`, `LRaa`, `LRma`, `WNcw`, `WOcw`, `WOlw` | `BLEND_MODE_ADD` |

Both modes draw with `GL_MODULATE` and the same `GL_GEQUAL 4/255` alpha test;
only the destination blend factor differs. Mode 1's textures (`RaysOfLight`,
`CloudSingleFlat`, `clouds8x8`) are light shapes on black: added, the black
adds nothing, where source-alpha blending showed it as dark streaks
(issue #420). `RLhr` was traced as the mode-0 row, `RAlr`, `LRaa` and `FDwh` as
mode-1 rows ([alphaMode 1](#alphamode-1-additive)).

### Confirmed Prologue01 path

The evidence chain starts in the retail map. `Prologue01.w3m` is in
`War3Local.mpq`; its `war3map.j` creates and enables `RLhr` over
`Starting_Area_Rain` near map initialization. The `War3.mpq`
`TerrainArt\\Weather.slk` row authors `alphaMode=0`, white RGB, and
`alphaStart=alphaMid=alphaEnd=150`. That row names
`ReplaceableTextures\\Weather\\rainTail.blp`, a 32x16 BLP1 image whose source
header declares an 8-bit alpha channel.

A read-only Frida trace of the retail OpenGL draw path observed the rain batch
with these values:

| State at the draw | Observed value | Meaning |
|---|---:|---|
| Vertex color | `(255, 255, 255, 150)` | White particle color, authored alpha 150/255 (about 0.588) |
| Texture environment | `GL_MODULATE` (`8448`) | Texture RGBA modulates the vertex RGBA |
| Texture | 32x16, `GL_TEXTURE_ALPHA_SIZE=4` | The bound rain-sized texture reports 4-bit internal alpha precision |
| Alpha test | enabled, `GL_GEQUAL` (`518`), ref `0.0156863` | Fragment alpha must be at least 4/255 to pass |
| Blend | enabled, `GL_SRC_ALPHA` (`770`), `GL_ONE_MINUS_SRC_ALPHA` (`771`) | Standard source-alpha compositing |
| Primitive batch | `GL_TRIANGLES`, 468 or 474 indices | Repeated weather draw observed during the cinematic |

For this mode-0 rain path, the effective fragment alpha is the modulated texture
alpha times the particle vertex alpha: `A = A_texture * (150/255)`. The alpha
test discards fragments where `A < 4/255`. Passing fragments use ordinary
source-alpha compositing: `C_out = C_src * A + C_dst * (1-A)`. The white vertex
RGB leaves the sampled texture RGB unchanged under modulation. The 4-bit
precision is the OpenGL texture object's reported internal alpha size; the BLP
source itself declares 8-bit alpha. The trace records the bound texture object
and its dimensions, not its asset path. Prologue01's active opening effect and
the row's texture dimensions and vertex alpha make the draw a rain-matching
candidate, but the probe does not independently recover or prove the texture
filename.

The controlled Prologue01 scene and matching row data make this a strong
correlation with `RLhr` (`alphaMode=0`), but the draw probe does not recover a
texture filename and dimensions plus vertex alpha are not unique identifiers.
Treat the GL state as observed on the rain-matching batch, not as a definitive
asset-to-draw link. Open Work Work's weather path multiplies texture and vertex
color and uses the same source-alpha blend factors for mode 0, but it does not
apply the observed `4/255` alpha test. In the implementation,
[`R_WeatherSpawn`](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/renderer/r_weather.c)
selects the blend from `weather_blends[alphaMode]`; the shared
[particle shader](https://github.com/saschb2b/open-work-work/blob/main/renderer/r_particles.c)
discards only for its separate alpha-key mode. The missing `4/255` cutoff is a
confirmed parity gap for both modes.

### alphaMode 1 additive

Stock `(2)EchoIsles.w3x` (TFT `Maps\FrozenThrone`) enables `RAlr` (Ashenvale
light rain) over the whole map in `main`. Its row authors `alphaMode=1`,
RGB `100,150,150`, alpha `255` and the same 32x16 `rainTail.blp` as `RLhr`, so
the two rows differ in `alphaMode` and colour only. The same probe on the
unmodified map, then on two copies whose `main` names `LRaa` (rays of light,
64x64 `RaysOfLight.blp`, a tail row) and `FDwh` (white dungeon fog, 64x64
`CloudSingleFlat.blp`, a head row) instead of `RAlr`, observed:

| Row | Vertex colour at the draw | Texture | Blend | Env, alpha test |
|---|---|---|---|---|
| `RAlr` | `(100,150,150,255)` | 32x16, 4-bit alpha | `770`, `1` | `8448`, `518` ref `0.0156863` |
| `LRaa` | `(255,255,255,a)`, `a` from 12 to 219 | 64x64, 4-bit alpha | `770`, `1` | `8448`, `518` ref `0.0156863` |
| `FDwh` | `(255,255,255,a)`, `a` from 2 to 29 | 64x64, 4-bit alpha | `770`, `1` | `8448`, `518` ref `0.0156863` |

`1` is `GL_ONE`: `C_out = C_src * A + C_dst`. All three draws bound GL texture
name 1086, the name the weather texture took in each run, with the 36-byte
particle vertex stride; the vertex alphas follow the rows' authored ramps
(`LRaa` 25, 255, 0; `FDwh` 0, 32, 0). The 64x64 filter also caught texture name
31 with stride 0 and constant alpha 255, blended `770`, `771`: static geometry
present in every run, not weather. In the `LRaa` copy, whose `war3map.w3i`
still names `RAlr`, no `RAlr`-coloured draw appeared in 6 s: retail draws only
the weather `war3map.j` creates.

The traces ran on this setup: GE-Proton 11-17's `wine` with a fresh prefix,
Xvfb, the pinned Frida 17.19.0 pair and the hash-checked `Warcraft III.exe`,
started with `-window -graphicsapi OpenGL2 -loadfile`. Each copy is the stock
map's `war3map.j` with the rawcode in `main` replaced, saved by
`build/bin/maptool -script MAP -data War3.mpq -data War3x.mpq -j EDITED.j -save OUT.w3x`.

### Reproduce the trace

The controller refuses to attach unless the `--exe` file has SHA-256
`3f2ed0120d80578bf07e4423296dade1adfb959d59a2d20a7584224559570eed`; it then
attaches to the `Warcraft III.exe` process on the Frida endpoint. Run the game
from that same file. The setup needs the matching Frida 17.19.0 client/server
pair, Wine, and Xvfb. The trace used Frida's x86_64 Wine server with an ia32
game process. To recreate the client/server install, download
`frida-server-17.19.0-windows-x86_64.exe.xz` from the
[official 17.19.0 release](https://github.com/frida/frida/releases/tag/17.19.0),
then run:

```sh
FRIDA_TOOLS="$HOME/.local/share/open-work-work/tools"
python3 -m venv "$FRIDA_TOOLS/frida-venv"
"$FRIDA_TOOLS/frida-venv/bin/python" -m pip install 'frida==17.19.0'
mkdir -p "$FRIDA_TOOLS/frida"
xz -dc frida-server-17.19.0-windows-x86_64.exe.xz > "$FRIDA_TOOLS/frida/server.exe"
```

Extract the original map without rebuilding or modifying its MPQ:

```sh
WC3DATA="$PWD/data/warcraft-3"
build/bin/mpqtool -mpq "$WC3DATA/War3Local.mpq" cat Maps/Campaign/Prologue01.w3m > /tmp/Prologue01.w3m
build/bin/mpqtool -mpq /tmp/Prologue01.w3m cat war3map.j | rg -n -C2 'Starting_Area_Rain|AddWeatherEffect'
sha256sum "$WC3DATA/Warcraft III.exe"
build/bin/mpqtool -mpq "$WC3DATA/War3.mpq" cat TerrainArt/Weather.slk | rg -n -A45 'Y1;K"effectID"|Y13;K"RLhr"'
build/bin/mpqtool -mpq "$WC3DATA/War3.mpq" imginfo ReplaceableTextures/Weather/rainTail.blp
```

The map script identifies the active opening effect; the SLK row supplies its
authored color/alpha and texture path; `imginfo` confirms the source BLP
dimensions and alpha bits. This separates authored source data from the
runtime GL state observed by the probe.

Use the matching Frida 17.19.0 client/server pair. The server path below is the
local tool installation used for this trace. If display `:97` is not already
running, start Xvfb in its own terminal and leave it running:

```sh
Xvfb :97 -screen 0 1280x720x24 -nolisten tcp
```

```sh
export WINEPREFIX="$HOME/.local/share/open-work-work/wine-wc3"
export DISPLAY=:97
DISPLAY=:97 WAYLAND_DISPLAY= WINEDEBUG=-all \
  wine "$HOME/.local/share/open-work-work/tools/frida/server.exe" --listen=127.0.0.1:27043
```

In another terminal on that display, launch the extracted map:

```sh
export WINEPREFIX="$HOME/.local/share/open-work-work/wine-wc3"
export DISPLAY=:97
WC3DATA="$PWD/data/warcraft-3"
DISPLAY=:97 WAYLAND_DISPLAY= WINEDEBUG=-all wine "$WC3DATA/Warcraft III.exe" -window -graphicsapi OpenGL2 \
  -loadfile "$(winepath -w /tmp/Prologue01.w3m)"
```

Dismiss the chapter screen (send Escape to the focused game with
`xdotool key --clearmodifiers Escape` if needed) and wait until the opening
rain is visible. Attach for a bounded 10-second capture; the game remains
running after the probe detaches:

```sh
WC3DATA="$PWD/data/warcraft-3"
"$HOME/.local/share/open-work-work/tools/frida-venv/bin/python" \
  tools/frida/trace_wc3_weather_alpha.py --exe "$WC3DATA/Warcraft III.exe" \
  --seconds 10 --output /tmp/wc3-weather-alpha.jsonl
```

The probe hooks `opengl32.dll`'s `glColorPointer` and `glDrawElements`, then
queries the current texture dimensions/alpha size, texture environment, alpha
test, and blend state at draws whose texture has the `--texture` size (default
`32x16`) and whose client-side vertex colours include `--color` (default
`255,255,255,150`; `R,G,B` without alpha matches any alpha). A `weather-draw`
JSONL row should report `colorArray.sample` containing `[255,255,255,150]`,
`textureEnvMode=8448`, `blendSrc=770`, `blendDst=771`,
`alphaTestFunc=518`, and `alphaTestRef` near `0.0156863`. The script is
read-only and does not call game functions or change OpenGL state.

For the mode-1 traces, run the probe on the EchoIsles copies with
`--texture 32x16 --color 100,150,150,255` (`RAlr`) and
`--texture 64x64 --color 255,255,255` (`LRaa`, `FDwh`), and keep the rows with
the particle stride 36.

The GL enum values are recorded numerically so the output is machine-readable:
`8448=GL_MODULATE`, `770=GL_SRC_ALPHA`, `771=GL_ONE_MINUS_SRC_ALPHA`, and
`518=GL_GEQUAL`.

## Retail Rain Emission Density

Undead01's JASS in `Maps/Campaign/Undead01.w3m` (inside `War3Local.mpq`)
enables `RLlr` (Lordaeron light rain). The base `War3.mpq` row has `emrate=40`,
`lifespan=1.1`, `particles=880`, `alphaMode=0`, `alphaStart/Mid/End=150`,
`head=0`, and `tail=1`. Prologue01's opening uses `RLhr`, whose row has
`emrate=100`, `lifespan=0.9`, and `particles=1800`.

These commands inspect the installed source data without relying on an
extracted working-tree file:

```sh
build/bin/mpqtool -mpq "data/warcraft-3/War3Local.mpq" cat Maps/Campaign/Undead01.w3m > /tmp/Undead01.w3m
build/bin/mpqtool -mpq /tmp/Undead01.w3m cat war3map.j | rg -n "RLlr|SetSkyModel"
build/bin/mpqtool -mpq "data/warcraft-3/War3.mpq" cat TerrainArt/Weather.slk | rg -n "RLlr"
```

The `particles / (emrate * lifespan) = 20` relationship in shipped rain rows
initially suggested that retail applied `emrate` once per 50 ms tick. Retail
executable analysis and a live trace resolve the rate semantics: each emitter
accumulates `emrate` as a per-second rate. The aggregate rate of a map's whole
weather effect also depends on how many emitters retail creates for its region.

In the hash-verified retail executable
(`3f2ed0120d80578bf07e4423296dade1adfb959d59a2d20a7584224559570eed`), the
generic emitter update at VA `0x0097d170` loads the rate from `this + 0xa8`,
multiplies it by the clamped frame delta, and adds that amount to the fractional
emission accumulator at `this + 8`. The helper at VA `0x009794b0` supplies
`1.0`, so it adds no tick-rate scale. The update then emits the accumulated
whole particles and keeps the fractional remainder. The weather-specific
particle initializer is at VA `0x0097f1c0`.

A read-only Frida trace of the unmodified Prologue01 scene hooked that
initializer and observed 23 active weather emitter objects with rate `100`.
Their initializer argument was `0.025` seconds, matching the update's frame
delta: each emitter accrues `100 * 0.025 = 2.5` particle credits per update,
which is 100 particles per second per emitter. The sampled live counts were
mostly 80 or 81 per emitter. Sequential per-object sums were 1,845 and 1,858 in
two captures; these are non-atomic reads, not proof of the exact global cap.
The roughly 1.85K live-particle total is consistent with the row's
`particles=1800` value. The 20x row ratio therefore should not be read as an
engine tick rate; Prologue01 has many concurrent weather emitters. Emitter
count and placement are retail's 512-unit cells
([Retail Weather Cells](#retail-weather-cells)): `Starting_Area_Rain` covers 64
cells, of which the 23 the opening camera shows were emitting.

### Reproduce the density trace

Launch the hash-verified retail executable on the unmodified Prologue01 map and
reach the opening rain scene using the setup in [Reproduce the alpha
trace](#reproduce-the-trace). Then attach the read-only rate probe:

```sh
WC3DATA="$PWD/data/warcraft-3"
"$HOME/.local/share/open-work-work/tools/frida-venv/bin/python" \
  tools/frida/trace_wc3_weather_density.py --exe "$WC3DATA/Warcraft III.exe" \
  --seconds 10 --rate 100 --output /tmp/wc3-weather-density.jsonl
```

The controller checks the executable SHA-256 and bounds the capture. The probe
hooks the weather initializer at RVA `0x57f1c0`; each matching JSONL row reports
the emitter's rate at `this + 0xa8`, frame delta, and live count. The companion
Ghidra check is the rate-times-delta sequence in `ParticleEmitter_Update` at
VA `0x0097d170`.

This confirms the rate semantics for `RLhr` and the shared retail weather
emitter path. It strongly supports the same interpretation for `RLlr`, though
that row has not had its own runtime capture. Nominal single-emitter rates are
100 * 0.9 = 90 live particles for `RLhr` and 40 * 1.1 = 44 for `RLlr`, before
emitter multiplicity; retail reads no effect-wide limit.

`RLlr` also authors `alphaMode=0` and alpha 150. The live alpha trace above used
Prologue01's `RLhr`; the `RLlr` row has not had a separate runtime capture.

The shipped `RLlr` row has `head=0,tail=1`; the renderer draws its tail
primitive. Rows with both flags clear have no authored primitive and are
skipped with a diagnostic instead of being silently converted to a head.

**Implementation status:** Open Work Work emits the authored per-second
`emrate` from each of retail's weather cells and caps nothing with `particles`
([Retail Weather Cells](#retail-weather-cells)). Do not restore a fixed ×20
multiplier or a per-effect cap. An `RLlr` runtime capture remains outstanding.

## Retail Weather Cells

Retail 1.29.2 tiles the terrain into 512-unit cells. Every cell an effect's
rectangle touches gets one emitter per weather category (the rawcode's first
letter: `R`, `S`, `F`/`W`, everything else together), owned by the first effect
of that category the script added over the cell. The emitter covers its whole
cell at the cell's mean vertex height plus the row's `height`, and the cell's
enabled emitters share the rate, `emrate / n` each. The trace, its addresses and
what Open Work Work does not reproduce are in
[Retail Weather Cells](weather-cells.md).

## Lifecycle And Networking

`level.weather_effects[]` owns stable weather handles for the map lifetime.
JASS gets light handles to those slots; renderer objects are not JASS objects.
Each `svc_frame` carries the complete registered weather set in its game-owned
datagram. The client caches that set in `client_state` and passes it through
`viewDef`; the renderer reconciles its particle runtime while rendering, so
packet loss and reconnects converge without a renderer command API.

Weather starts disabled until `EnableWeatherEffect(..., true)`; World Editor's
script enables each effect it creates.

The fixed weather registry and `next_weather_id` are part of WC3 save format
version 10.  `weathereffect` JASS values snapshot as stable registry-slot
indexes, and load/reconnect replays the restored authoritative set to the
renderer.  See [Save/Load](save-load.md).

Disabling/removing stops new emission.  Already-spawned cosmetic particles are
allowed to expire by their authored lifespan rather than being converted into
networked state.

### Client datagram tint packing

`G_WriteClientDatagram` carries weather, lightning, full entity RGBA tints,
then any pending terrain/blight mask in that order. Tint entries are six-byte
(entity number, RGBA) records; recipients who lack vision of an explicitly tinted
entity do not receive its colour. For owner/shared-vision recipients, the same
path also transmits Shadow Meld, permanent/ghost invisibility, and hero
dissipation presentation alpha without mutating authoritative vertex colours.
A lightning beam goes to a recipient who sees one of its ends: its attached unit as the snapshot sees it, or its point
(`G_LightningInDatagram`, `world/g_effect_sight.c`); a beam between units in fog is left out (#2204,
[fog leaks](../../architecture/fog-leaks.md)). Each datagram lists every beam it sends, so a left-out beam is gone on
the client and comes back with the next datagram that carries it.

The server evaluates each entity's presentation tint **once** per datagram,
staging eligible entries directly into the outgoing buffer after the weather
and admitted lightning sections. It reserves the terrain mask's minimum bytes
before staging. If the full list overflows, `G_StageTints` retries just the camp markers without evaluating
unit colours again. The entire visible camp set must fit. Otherwise the writer omits the tint section.
This keeps a pending terrain section's priority. In DotA 6.83c the full snapshot needed 13676 bytes
against 8192 available, turning every camp disc grey (#1096).
An untinted non-fading entity without an invisibility or Shadow Meld candidate
skips the expensive player-specific FoW and detector checks entirely. This
change does not alter the datagram wire format, protocol version, or save state.

## Deliberate Gaps

The initial renderer intentionally does **not** guess behavior that was not
confirmed strongly enough:

- `AmbientSound` is parsed but weather ambient audio is not yet wired through
  `AmbienceSounds.slk`;
- the camera-local window and a frustum test of each cell stand in for
  retail's untraced per-cell visibility flag;
  the exact retail camera footprint and weather-rectangle edge behavior are not
  claimed yet;
- overlapping weather effects are independently composited; retail edge/fade
  quirks have not been claimed.

These are compatibility follow-ups, not reasons to put guesses into the current
renderer.

## Verification

In-engine tests in `games/warcraft-3/game/tests/t_api.c` cover:

- JASS add/enable preserving rawcode and rectangle;
- JASS remove releasing the runtime slot;
- weather light-handle save-codec identity and a full save/load round trip of
  rawcode, rectangle, enable state, handle ID, and JASS global identity.

`process_map_launch.weather_*` (`games/warcraft-3/tests/test_map_launch_weather.c`,
in `make test-wc3-map-launch`) launches `Maps/Launch-weather.w3x`
(`tools/wc3fixturegen.py ... weather`), EchoIsles' shape: `war3map.w3i` names
`RAlr`, `war3map.w3r` a region with `RLlr`, and the script creates both as
World Editor writes them. Each runs once, enabled.

For visual verification, use a map with shipped heavy/light rain and test:

1. global map weather;
2. a rectangular weather region while panning across its edge;
3. JASS create -> enable -> disable -> re-enable -> remove;
4. a map-imported `TerrainArt\Weather.slk`/rain texture override;
5. different frame rates to confirm emission speed/density remains stable;
6. a custom `Weather.slk` row with non-zero `var`/`lati` and distinct head/tail
   UV stages, including `head=1,tail=1`, to confirm the two primitives share
   motion while selecting their independent atlas curves.

The renderer-level `test-mdx-ui` suite directly exercises weather emission,
alpha, tail geometry, and rejection of a row with neither primitive flag;
`tests/test_mdx_ui_weather_blend.inc` holds the traced `alphaMode` blends,
`tests/test_mdx_ui_weather_size.inc` the [sizes and the motion](#size-and-motion-in-1292) and
`tests/test_mdx_ui_weather_cells.inc` the [weather cells](weather-cells.md).

`tools/parity/probes/weather-rows.py` builds the map of `input-weather-rows.j`, which shows every shipped row over a
small, a middling and a map-sized rectangle and then the changed rows from straight above:

```sh
python3 tools/parity/probes/weather-rows.py build/weather
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-weather-rows.j \
    tools/parity/probes/input-weather-rows.txt --stock "$PWD/build/weather/weather-rows.w3x" --side both
```
For a picture, `(2)EchoIsles.w3x` with `RAlr` replaced by `LRaa` in `main`
shows the rays as light shafts that brighten the ground.

Do not add weather debug logging to do this; use the authored-map cases above
as the acceptance checks.

## See Also

- [SLK Spreadsheet Format](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/file-formats/slk.md)
- [JASS Native Coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md)
- [Server-Selected Presentation Effects](../../architecture/server-selected-effects.md)
- [Ability, Buff, And Item Presentation Effects](ability-and-item-effects.md)
- [Save/Load](save-load.md)
