# Custom-Map Compatibility Sweep

How popular custom maps are run in bulk to find what breaks, what the 2026-12 sweep found and fixed, and what is
still open. The script and object-data contracts that individual maps rely on are in
[custom-map-script-contracts.md](custom-map-script-contracts.md); DotA-specific load work is in
[dota-map-playability.md](dota-map-playability.md).

## Running a sweep

Maps are never committed. Download them yourself (the in-game map browser or epicwar.com; see
[map-browser.md](../../map-browser.md)), put them under your data folder, and run the bounded map audit:

```
mkdir -p "$WC3DATA/Maps/Download/compat"            # copy the .w3m/.w3x files here
python3 tools/wc3_map_audit.py --data "$WC3DATA" --frames 3000 --timeout 300 \
  $(for m in "$WC3DATA"/Maps/Download/compat/*.w3?; do printf -- '--loose-map %q ' "$m"; done) \
  --output-dir build/custom-map-sweep
```

Each map gets its own writable home and port, runs with `-com_fast_forward` until `com_frame_limit`, and its log is
reduced to counted error lines in `build/custom-map-sweep/`. A clean run proves the map's script and data load and
run for that many server frames, not that the map plays as on retail.

The audit runs `+dedicated 1`, so it never loads a model or texture: `R_LoadModel`/`R_LoadTexture` lines only show in
a client run. For those, run each map with a hidden window and read its log:

```
build/bin/openwarcraft3 -data "$WC3DATA" -tft -com_fast_forward +set vid_hidden 1 +set skip_cutscene 1 \
  +set cl_camera_edge_scroll 0 +map 'Maps/Download/compat/<map>.w3x' +com_frame_limit 900 2>&1 | grep 'not found'
```

Each missing model or texture is reported once per run. After the asset-sentinel fix the ones left are real files
that are not there: `Doodads\Terrain\LOSBlocker\IntentionallyLeftBlank.mdx` (retail's own `unitUI.slk` names it and
no archive holds it), `UI\Widgets\*` template art (see [loading-and-assets.md](loading-and-assets.md#asset-names-are-data)),
and map-specific names such as `DruidHut.mdx`, `white.blp` or `origin.mdx`.

Read the counted lines from the top:

- `JASS runtime error: unimplemented native: X`: register `X` in `api/api_module.c`.
- `... registry is full` / `cell out of range`: a fixed-size game registry is too small for the map (see the open gaps below).
- A crash (`rc=3221225477` on Windows, signal 11 on Linux): run the map alone under `gdb`, then reproduce the
  construct in `games/warcraft-3/game/tests/t_custom_maps.c` before fixing anything.
- `unknown keyword 'X' at line N`: the script parser stopped; the map runs no triggers at all.

## Maps in the 2026-12 sweep

37 of epicwar.com's most-downloaded maps, by epicwar map ID: Wintermaul DV 4 (1), TreeTag TFI 5.13 (1007), Pyramid
Escape 1.39 (10336), DotA Allstars 6.61c (105639), Uther Party Ultima-X (109209), Bleach vs One Piece 2.08b (114029),
Green TD MegaPro 11.6 (12211), Gaias Retaliation 1.1e (133721), Footman War 4.9 (136), Troll and Elves 3.0 (153458),
Pokemon Defense Final (153487), Footmen Frenzy 9.0 (15434), Burbenog TD hybrid (164), Euro Risk 6.2 (1665), Green
Circle TD Mega 10.5 (179039), Sheep Tag AI Kilroy 2.0 (18052), Angel Arena 3.3 (20072), Legion TD Mega 3.44 (202849),
Vampirism Fire 5.09 (205868), Warlock 0.99c (223346), DotA 6.78c (230066), Kodo Tag X-Treme 2.0 (30939), Dark Deeds 6
(419), Island Defense 2.8.5c (46638), X Hero Siege 3.12 (496), Enfos Team Survival 3002 (537), Hero Line Wars 9.3
(550), Tower Survival 2.0d (58750), Wintermaul Wars XII (72), Castle Fight 1.12 (74404), Element TD 3.0 (7519), Run
Kitty Run 3 1.9 (755), JDay 1.99b (8240), Custom Hero Survival 1.21 (84237), Legend of the Dragon (87069),
BattleShips Allstars 2.90F (944), Line Tower Wars 7 1.1 (95).

## Fixed

Each fix has a regression test in `wc3_custom_maps` (`games/warcraft-3/game/tests/t_custom_maps.c`) that recreates
the construct without the map.

| Symptom (map) | Cause | Fix | Test |
| --- | --- | --- | --- |
| Script stops parsing, no triggers run (Legion TD Mega 3.44) | A UTF-8 byte order mark pasted into the middle of `war3map.j`, before a `function` keyword. Retail reads it as space. | `skip_space` in `jass/jlex.c` skips BOMs anywhere; the parser error now names the token and line. | `byte_order_mark_between_functions_reads_as_space` |
| Crash after 8 s (Vampirism Fire 5.09) | `local player p = GetLocalPlayer()` yields `null` here (see gaps), and `DisplayTextToPlayer(p, ...)` dereferenced it. Retail natives ignore null handles. | Null guards in the trigger, camera-setup, cine-filter, sound and text-to-player natives. | `natives_ignore_null_handles` |
| `unimplemented native: IsUnitIdType` (Element TD 3.0, Burbenog TD) | Not registered. | Reads the unit type's data: hero from the rawcode's capital letter, structure from `isbldg`, flying/ground from `movetp`, and the classification words (`Mechanical`, `Undead`, `Peon`, `TownHall`, `Ancient`, ...) from the `type` list. `IsHeroUnitId` uses the same hero rule. | `is_unit_id_type_reads_the_unit_type_data` |
| `unimplemented native: MultiboardGetTitleText` 106x (Bleach vs One Piece), `MultiboardClear` (Troll and Elves) | Not registered. | Title read-back, and Clear sets the row and column counts to 0. | `multiboard_title_reads_back_and_clear_empties_the_board` |
| `UnitSetConstructionProgress` not registered (Legion TD Mega 3.44, after its BOM was fixed) | Not registered. | `G_SetConstructionProgress` sets the site's progress as a share of its build time and completes it at 100%. | `construction_progress_follows_the_script` |
| `unimplemented native: TriggerSyncStart` (Troll and Elves) | Not registered. | No-ops: one authoritative script has nothing to wait for. | `trigger_sync_calls_return_at_once` |
| `RegionAddRect rejected rectangle: MAX_REGION_SIZE (16) reached` 79x (DotA 6.61c and 6.78c) | Regions held at most 16 rectangles; DotA builds its regions from dozens. | Regions keep a growing list of areas; `RegionClearRect`/`RegionClearCell` append a clearing area, and the last area that covers a point decides. Cells snap to the 32-unit grid. Save version 161. | `regions_take_any_number_of_rectangles_clears_and_cells`, `wc3_save.region_areas_round_trip` |
| `M_LoadPathTex: not found: PathTextures\4x4SimpleSolid.blp` 32x (Footman War), 4x (TreeTag); those buildings had no footprint | The maps author the pathing texture (`upat`) as `.blp`; War3.mpq and War3x.mpq hold only the `.tga`, which retail reads: its own `UI/WorldEditData.txt` names `PathTextures\16x16Simple.blp` and `12x12Simple.blp` the same way. | `W3_PathTextureTga` (`games/warcraft-3/common/asset_names.h`): a missing `.blp` pathing texture is read from its `.tga`, by the game (`M_LoadPathTex`) and by the map previews' pathing (`W3_PathFoot`). | `pathing_texture_named_blp_reads_the_tga_and_none_reads_nothing` |
| `M_LoadPathTex: not found: none` 21x (Island Defense), 2x (BattleShips); `R_LoadModel: not found: none.mdx`, `.mdx`, `" .mdx"`, `_.mdx` once per map (Island Defense, Green Circle TD, DotA 6.61c, Hero Line Wars, Custom Hero Survival, Legion TD, Burbenog TD) | Retail's own "no asset" spellings: an empty cell, `_`, `-` and `none` (`Doodads.slk` pathTex, `DestructableData.slk` shadow). Maps reuse them with an extension or a space for dummy units' models (`.mdl`, `" .mdl"`, `none.mdl`) and missile art (`_.mdl`). Five places in the code kept their own partial list. | One rule, `W3_AssetPath`: the name before its extension, spaces trimmed, names nothing; a directory makes it a path. The game skips such pathing textures, shadows, art and replaceable textures where it reads them. Units keep their model slot, so a dummy unit stays a unit; the WC3 renderer (`R_GameNamesNoAsset`) loads that model as a silent, cached empty model. A real missing file still logs once. | `no_asset_spellings_name_nothing`, `renderer_model.no_asset_model_names_load_as_cached_empty_models` |
| `AddSpecialEffect("", x, y)` gave a null effect (DotA 6.78c's bird effect for non-allies); `AddSpecialEffect(".mdl", ...)` was freed a frame later (Castle Fight), so the map's `DestroyEffect` six seconds later missed | Retail returns a live effect that shows nothing; maps rely on it to keep one handle per player. | A persistent effect that names no asset lives, without a model, until `DestroyEffect`; a one-shot one is not created. | `special_effect_without_a_model_lives_until_destroyed` |
| `CL_ParseFrame: invalid terrain-mask RLE 1920x1024` 10x in 900 client frames, no Blight shown (Gaias Retaliation 1.1e) | The map is 480x256 tiles (`war3map.w3e` has 481x257 corners), so its 32-unit Blight grid is 1920x1024 cells. The payloads were valid; the client capped grids at 1024x1024 cells and refused the header. Only a client run shows it: the audit runs `+dedicated 1`. | `TERRAIN_MASK_MAX_CELLS` is 2048x2048, which holds a 480x480-tile map, and `G_BlightInit` refuses a larger grid with the same limit. No other sweep map is over 1024x1024 (Troll and Elves is exactly 256x256 tiles). | `blight_grid_of_a_480_tile_map_reaches_the_client`, `net.terrain_mask_takes_grids_of_480_tile_maps` |

## Open gaps

Seen in the sweep and not yet fixed. Each line names the map that shows it.

- **`GetLocalPlayer()` outside an `if` condition or a call.** The lexer expands `GetLocalPlayer` per player only
  inside those two places; `local player p = GetLocalPlayer()` and `set g = GetLocalPlayer()` give `null`
  (Vampirism Fire). Natives now ignore the null, so the map runs, but the local-player branch does nothing.
- **Leaderboard registry (32).** Sheep Tag recreates its leaderboard with `CreateLeaderboardBJ` on every rescue and
  never destroys the old one. Retail keeps them all (one is shown per player); here creation fails after 32. The
  registry is a fixed, index-saved array in `level_locals_t`, so growing it changes the save layout.
- **Multiboard size (24 rows x 12 columns).** DotA 6.78c asks for `1+(K2O+K3O)*2` columns and Warlock for 31, so
  `MultiboardGetItem` reports `cell out of range` for the cells beyond. Cells are inline in `gmultiboard_s`; lifting
  the cap needs per-board cell storage in the game, the save format and `UI_WriteMultiboard`, and a check of the HUD
  layer payload budget.
- **Long scripts time out.** DotA Allstars 6.61c and Legend of the Dragon do not reach 3000 frames in 300 s; DotA
  6.61c also ends 116 threads at the loop iteration limit. Dark Deeds, JDay, Legend of the Dragon and Gaias
  Retaliation overflow the 4096-entry event queue.
- **Audio.** MP3 files imported with a `.wav` name and WAV files with unusual channel counts fail to read (Bleach vs
  One Piece).
- **Loading screens.** `LoadingScreen*.tga` (Pyramid Escape) and the map's `war3mapMap.blp` preview (Uther Party) log
  `not found`; the lookup path for map-imported loading screens has not been checked against retail.
