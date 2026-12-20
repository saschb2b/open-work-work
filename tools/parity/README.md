# Parity harness

Tools for launching maps and keeping the reimplementation visually faithful to
the original game, including rendering regression checks.

## Linux retail comparison with Wine

`wc3.sh` launches retail or Open Work Work against the same installation and optional map, in a window. It records
the command, edition, map, source revision/dirty files, Wine version, and process output under `build/parity/logs/`.
Retail requires your own installed executable and archives. No disassembler or debugger is required.

The edition defaults to TFT and the destination defaults to the menu. The local `build/parity/wc3`
wrapper supplies `WC3DATA` and forwards all arguments to this script:

```bash
./build/parity/wc3 oww                    # TFT menu
./build/parity/wc3 oww --map=menu         # same destination
./build/parity/wc3 oww --map=elf1         # Maiev, Rise of the Naga
./build/parity/wc3 oww roc --map=elf1     # Tyrande, Enemies at the Gate
./build/parity/wc3 oww --map=elf1 --intro # normal cinematic timing
./build/parity/wc3 oww --list           # all maps with in-game names
./build/parity/wc3 oww --select         # searchable terminal picker
./build/parity/wc3 oww --map=roc-human2-interlude
./build/parity/wc3 oww --map=tft-undead7b
./build/parity/wc3 oww --map=tft-orc2-10  # Outland Arena
./build/parity/wc3 oww --select --maps-dir='/path/to/optional/maps'
```

All slugs are generated from installed map identifiers, not a compiled campaign list. Unqualified
slugs use the selected edition; `roc-` and `tft-` prefixes override it. `--list` and `--select`
show both editions. Type any words in the picker to search names, campaign, path, or slug;
use arrows/Page Up/Page Down to navigate, Enter to launch, Escape to cancel, and Ctrl-U to clear.
The picker uses a gold selection bar, cyan ROC labels, violet TFT labels, and a selected-map
detail area. It uses the terminal background, adapts its palette to 256/8-color terminals,
falls back to reverse-video selection without color, and switches to a compact layout in small windows.
The shared picker implementation is `map_picker.py`; game-specific catalogs own map discovery and aliases.
Optional `--maps-dir=PATH` folders are scanned recursively for `.w3m`/`.w3x` files and may be repeated.
Their `custom-<folder>-<map>` aliases appear alongside campaigns, using W3I/WTS names. Native loose
map paths are relative to the data directory (including `../` for external folders); retail receives
the same path relative to its installation. No map files are copied or modified.

Aliases enable native `skip_cutscene=1` to fast-forward into gameplay through the map's authored
script cleanup. This cvar also shortens later cinematic timing; use `--intro` to retain normal
timing, or set `skip_cutscene 0` in the console after the opening. Retail still requires manual Escape.
Custom `--map='Maps/My Map.w3x'` paths and legacy positional paths retain normal timing.
Unknown aliases and duplicate map/edition arguments fail explicitly. The wrapper is local and ignored
by Git; keep its installation path there, not in the shared script.

Run command-contract tests without opening a game: `make test-render-harness`.

### Catalog generation

`wc3_maps.py` reads `UI/CampaignStrings.txt` and `UI/CampaignStrings_exp.txt` with INI/CSV parsers.
Older tables use `TitleN`/`MissionN`/`FileN`; newer tables (including newer ROC tables) use CSV
`MissionN` rows containing title, name, path, and optional extra fields. Schema selection follows
the fields present, not the edition. Archive listfiles contribute unlisted campaign maps, and
`war3map.w3i`/`war3map.wts` supply their loading titles via the existing map-audit parser.
TFT's model-only finale and prerendered movies are not map destinations.

Archives are discovered case-insensitively in the installation root and `Frozen Throne/`, in
base/local/expansion/expansion-local/patch precedence. Some retail patch archives have no listfile;
the generator logs that limitation and follows literal next-map references plus the bonus campaign's
authored `udg_ZoneMapPath`, `udg_ZoneMapExt`, and `udg_ZoneMaps[]` table. This discovers the Orc bonus
submaps without guessing filenames. Windows-1252 legacy script/WTS decoding is reported explicitly.
The observed 1.27b installation yields 44 ROC + 53 TFT maps; other editions follow their own data.

The generated catalog is `build/parity/campaign-maps.json`. Archive, optional-map, tool, and generator
file timestamps/sizes invalidate the cache; `--refresh` forces regeneration. The first generation
extracts nested metadata and can take a minute. Later listing/selection uses the cache. Python 3 with
`curses` and a built `mpqtool` are required; no extra Python packages are needed. `WC3_MAP_CATALOG`
selects an explicit catalog for fixtures or a separately generated catalog (its freshness is then
the caller's responsibility). Missing maps, unreadable metadata, and alias collisions fail visibly.
See [MPQ decoding](../../docs/fs-loading-architecture.md) and
[vendored dependencies](../../docs/vendored-dependencies.md) for PKWARE support.

```bash
export WC3DATA='/path/to/Warcraft III'
# TFT Night Elf 1 (Maiev), as distinct from ROC Night Elf 1 (Tyrande):
tools/parity/wc3.sh retail tft 'Maps/FrozenThrone/Campaign/NightElfX01.w3x'
tools/parity/wc3.sh oww tft 'Maps/FrozenThrone/Campaign/NightElfX01.w3x'
# Reign of Chaos:
tools/parity/wc3.sh retail roc 'Maps/Campaign/NightElf01.w3m'
tools/parity/wc3.sh oww roc 'Maps/Campaign/NightElf01.w3m'
# Omit the map to use the menus; print commands without launching:
WC3_DRY_RUN=1 tools/parity/wc3.sh retail tft
```

Build the native executable first with `make BUILD=release FFMPEG=1 openwarcraft3`. `WC3_BINARY` can select a
different build. Install Wine with your distribution's package manager (Arch/CachyOS: `sudo pacman -S wine gst-plugins-good`).
Wine's AVI demuxer may also need `gst-plugins-good`; a `Missing decoder: Audio Video Interleave` log means movie
playback cannot be used as evidence yet. Use a consistent retail patch and locale for each comparison.

The default prefix is `${XDG_DATA_HOME:-$HOME/.local/share}/open-work-work/wine-wc3`, separate from `~/.wine`.
`WINEPREFIX` and `WINE` override the prefix and runner. Modern Wine can run the 32-bit game in its default
64-bit/WoW64 prefix; do not force `WINEARCH=win32` on a WoW64-only distribution build.
See the upstream [Wine manual](https://man.archlinux.org/man/wine.1.en) for prefix and argument semantics.
The launcher targets the classic `war3.exe` installation layout (locally exercised with 1.27b), uses `-classic`
for ROC, and passes archive-relative map paths to `-loadfile`. It does not install games, alter archives, or
unlock campaign progress. Retail can write its normal settings, saves, and replays in the installation/prefix.

On CachyOS with Wine 11.17, Warcraft III 1.27b build 7085 reached NightElfX01's loading screen and
`PRESS ANY KEY TO CONTINUE` using the default renderer after installing the AVI plugin. The initial run with
forced OpenGL and missing AVI support crashed in `Game.dll`; that run is not a valid reference result. The
launcher therefore leaves the renderer at its default. `WC3_RENDERER=opengl` explicitly opts into the alternate
path for separate compatibility testing. A successful loading screen proves startup/map loading, not audio or
gameplay fidelity. Warcraft's own crash reports are under
`$WINEPREFIX/drive_c/users/<user>/AppData/Local/Temp/BlizzardError/<timestamp>/Crash.txt`.

For bark comparisons, record both runs with desktop audio and perform the same short sequence after skipping
the intro: select one unit, wait for speech to finish, issue one ground move, then repeat moves while it speaks.
Repeat with a mixed selection, changing the focused subgroup, and with an attack order. Record speaker, response
category, overlap/interruption, and order acceptance separately. Keep sound/music volume, camera position,
selection, and elapsed time comparable; random line identity need not match. Save a retail game just after the
intro for fast manual repetition, and keep native/retail saves separate.

The logs capture diagnostics, not audio. Use OBS or your desktop recorder for audible evidence. When an observed
difference becomes understood, encode it in a fixture-backed regression; do not replace the automated tests with
repeated manual launches. Existing sound-path regressions and known limits are documented in
[WC3 sounds](../../games/warcraft-3/sounds.md).

## Scenario scripts

The files in `scenarios/` are input scripts for `tools/oww.py shot --do-file` (the language is in
[running the game](../../docs/running-the-game.md#input-scripts)). Menu steps address frames by name through the
`uidump` and `click` console commands ([UI authoring](../../docs/ui-authoring.md#console-diagnostics-uidump-and-click)):
`uiwait` polls the frame table instead of sleeping for a guessed time, so a step does not depend on layout,
resolution or aspect. Run one in an empty `--home`, as its first line says:

```bash
tools/oww.py shot menu --roc --home "$(mktemp -d)" --do-file tools/parity/scenarios/menu-custom-game.txt
```

| Scenario | Start | Checks |
|----------|-------|--------|
| `menu-custom-game.txt` | `menu` | main menu, Single Player (a new profile), custom game, map list, back |
| `options-round-trip.txt` | `menu` | Video, Sound and Gameplay panels lay out their controls; Cancel returns |
| `map-start.txt` | `'Maps/(2)Harrow.w3m' --roc` | the map's start reaches `G_ClientBegin`, a shot of the opening view |

All scenarios use frame names and English engine log lines only, so they do not depend on the data's language or
on which maps are installed. A LAN host and guest are `tools/lan_pair.py`'s ([LAN map transfer](../../docs/architecture/network.md#lan-map-transfer-protocol-27)).
`make test-oww-input` checks the scripts' runner against a fake game and needs neither a display nor game data.

## `render_golden.sh` — golden-image regression test

Renders each model in `golden_manifest.txt` to a **deterministic** PNG via
`mdxtool -o` (fixed frame + seeded particle RNG → byte-stable output) and
compares it to a committed reference in `golden/` with `imgdiff`. Fails if any
render drifts beyond the mean-pixel-difference threshold.

```sh
make test-render-golden        # compare against golden/ (exit non-zero on drift)
make update-render-golden      # regenerate golden/ after an intentional change
# or directly:
tools/parity/render_golden.sh [--update] [--threshold 2.0] [--data <dir>]
```

This requires a display/GL (mdxtool opens a window), so it is **opt-in** and not
part of `make test` (CI is headless).

Run it as `tools/oww.py build test-render-golden`: `oww.py build` hands make the data folder named in `$WC3DATA` or
`.wc3data` as `WC3DATA=` (`make_data_args`). Plain `make` uses game.mk's own default, `data/Warcraft III` in the
checkout, and in a worktree without it every render fails with "Can't add archive" (#2320). The same holds for
`make run` and the map audits.

The references until #2320 were captured with a 2x viewport: each held the bottom-left quarter of the frame, blown
up, so the four renders other than the logo failed against today's whole frames (mean differences 3.6 to 33). They
were re-captured after a look at each pair: the same models and frames, now whole.

### Manifest format

`name | mpq | model | extra mdxtool args` — one render per line. Pick models
self-contained in one archive that exercise distinct renderer paths (flipbook
water, team color, particles, geometry). Glue scenes need `--use-model-camera`;
units use the default fitted orbit camera.

When a comparison fails, the offending render and an amplified diff are written
to `tools/parity/_last_fail_<name>.png` / `_last_fail_<name>.diff.png` for
inspection.

## Pieces

- `mdxtool -o <png> [--frame <ms>] [--seed <n>]` — deterministic clean render to
  PNG (in `tools/mdxtool.c`).
- `imgdiff a b [--threshold m] [--pixel-tol t] [--diff out.png]` — image compare
  (in `tools/imgdiff.c`; standalone, stb-only).
- `golden/` — committed reference PNGs (regenerate with `--update`).
- `probes/` — JASS probes spliced into a copy of a melee map to measure retail 1.29.2 (`ai-hero-cost.j`: what a
  computer pays for its Hero, [player-ai-hero-cost.md](../../docs/games/warcraft-3/player-ai-hero-cost.md#measured-in-1292);
  `ai-tavern-awaken.j`: whether a computer awakens its dead Hero at a Tavern,
  [player-ai.md](../../docs/games/warcraft-3/player-ai.md#hero-revival-and-new-heroes);
  `ai-cast-friends.j`: how creep casters weigh their own units,
  [ai-spell-casting.md](../../docs/games/warcraft-3/ai-spell-casting.md#an-area-of-enemies-ai_cast_enemy_area);
  `routes.j`: routes, group spread and tight corners on Lost Temple and Echo Isles, in both engines;
  `shore-waves.py`, `shore-waves.j`: lakes with every kind of shore, to film the waves,
  [terrain-tiles-and-water.md](../../docs/games/warcraft-3/terrain-tiles-and-water.md#shore-waves-measured);
  `water-depths.py`, `input-water-depths.j`, `input-water-cliffs.j`: the ground, shadows and rings under ten depths of
  water, [terrain-tiles-and-water.md](../../docs/games/warcraft-3/terrain-tiles-and-water.md#shadows-and-rings-on-water);
  `shadow-strength.py`, `input-shadow-strength.j`, `input-shadow-anchor.j`, `input-shadow-trees.j`: how dark shadows are
  and which cells those of buildings and destructables cover, [ground-shadows.md](../../docs/games/warcraft-3/ground-shadows.md#measured-in-1292);
  `no-shadow.py`, `input-no-shadow.j`: which units have no shadow, and an Ancient's while it uproots, the same page;
  `portrait-fade.py`, `portrait-fade.j`: the tint of invisible, melded, banished and other faded units and portraits,
  [unit-vertex-color.md](../../docs/games/warcraft-3/unit-vertex-color.md#faded-units-and-their-portraits);
  `model-versions.py`, `model-versions.j`: which model file each edition loads for unit types with versions,
  [unit-model-versions.md](../../docs/games/warcraft-3/unit-model-versions.md#measured-in-1292);
  `xy-quads.py`, `xy-quads.j`: which way a flat particle is turned,
  [mdx-materials.md](../../docs/games/warcraft-3/mdx-materials.md#flat-particles);
  `world-layers.py`, `world-layers.j`: in which order the world draws blended layers, particles, ribbons and weather,
  with `world-pivots.py` for animated parts and `world-overlap.j` for a picture of units,
  [mdx-materials.md](../../docs/games/warcraft-3/mdx-materials.md#the-world-view);
  `emitter-spread.py`, `emitter-spread.j`: where an emitter sends its particles,
  [mdx-materials.md](../../docs/games/warcraft-3/mdx-materials.md#line-emitters);
  `hero-effects-*.j`: every melee and Tavern Hero ability at each level in four areas at once, with the spell events,
  damage, heals, buffs, stuns and summons of each unit, written by `hero-effects-gen.py` and `hero-effects-geo.py`,
  run on both engines by `hero-effects-run.py` and compared by `hero-effects-cmp.py`).
- `probes/input-probe.py SCENE.j SCRIPT.txt` — plays one **input** probe on both engines: the scene (a JASS file with
  `Probe_Start`, spliced with `probes/input-lib.j`) builds units, and the input script (the verbs of
  [running-the-game.md](../../docs/running-the-game.md#input-scripts) plus `hold`/`release` for Shift, Ctrl and Alt;
  `console sN` runs the scene's stage N) clicks and presses keys. The lib logs the selection, the camera, a watched
  unit's order and the resources as rows; retail's script waits for the probe's `input-ready.txt` (retail takes
  minutes to load, which `oww.py parity` does not wait for), shots of both go to `build/parity/<scene>/shots-*`.
  `probes/input-diff.py SCENE` lines the shots up by region. Scenes: `input-sel-grid` (what a click hits),
  `input-sel`, `input-groups`, `input-queue`, `input-smart` (right-click and rally resolution), `input-cards` (one
  command card per unit type), `input-revive-card` (full producer cards with dead Heroes,
  [command-card-layout.md](../../docs/games/warcraft-3/command-card-layout.md#measured-cards)), `input-keys` (`input-keychange.py` lists the keys that did something in one engine only), `input-tips`,
  `input-hud`, `input-stats`, `input-alerts`, `input-cooldown`, `input-ground`, `input-menu-keys` (F9 to F12 in an open
  window; with `input-menu-options.txt` the Options pages' ways back), `input-menu-grey` (the HUD under an open window),
  `input-bone-limits` (models on more bones than one mesh can hold,
  [mdx-materials.md](../../docs/games/warcraft-3/mdx-materials.md#light-on-scaled-and-bent-bones)).
  The input scenes run from Player 0's seat. Only that player writes the files because camera and selection
  observations can give each player a different row count. A shared JASS `exitwhen` would end the loop at the
  shortest count. In `input-local-rows`, check that both the live and final files show `HOST`, the timestamped
  `end` row and then `done S end`. The last marker alone only means the writer finished.
  On a machine without GE-Proton set `OWW_FFMPEG` to an ffmpeg with x11grab and put wineserver on `PATH`.
- `route_probe.py build|oww|compare` — splices `probes/routes.j` into your own stock melee maps
  (`build/parity/routes/`), plays them headless in Open Work Work with a private user folder, and compares a retail
  trace with ours per scene and unit: arrival, path length, end point, the widest gap between the paths and a group's
  spread ([route-traces.md](../../docs/games/warcraft-3/route-traces.md);
  `tests/test_route_probe.py`).
- `crowd_metrics.py` — reads the trace of `probes/crowd-melee.j` (two blobs of 24 Footmen fighting on Lost Temple) from
  `build/parity/crowd-melee/comparison.json` and prints, for retail and Open Work Work, how often the units reverse,
  how far they walk and how many get to swing ([crowd-melee.md](../../docs/games/warcraft-3/crowd-melee.md);
  `tests/test_crowd_metrics.py`).
  `probes/group-attack-spread.j` beside it: where 12 Footmen given one `GroupPointOrder` "attack", then "move", stand
  10 s later (the mean distance from the point is in `comparison.json`'s rows). `probes/crowd-melee-all.j` is
  `crowd-melee.j` with all 24 of each block ordered (two orders of 12); `crowd_metrics.py` reads it the same way.
  `probes/acquire-walk-in-player.j`: how far a player's standing Footman reaches when it acquires a walker.
