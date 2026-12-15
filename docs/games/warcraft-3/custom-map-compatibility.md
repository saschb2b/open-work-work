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
- `... registry is full`: a fixed-size game registry is too small for the map (see the open gaps below).
- `MultiboardGetItem: cell out of range`: the script asked for a cell outside the size it gave the board; boards
  have no size limit of their own ([multiboards](multiboard-and-texttag.md#size-and-storage)).
- A crash (`rc=3221225477` on Windows, signal 11 on Linux): run the map alone under `gdb`, then reproduce the
  construct in a `wc3_custom_maps` test (the [Fixed](#fixed) section names their files) before fixing anything.
- `unknown keyword 'X' at line N`: the script parser stopped; the map runs no triggers at all.

The audit runs `+dedicated 1`, which never decodes a sound, so it cannot show audio failures. Those need a
hidden-window client run, where `CL_RegisterSounds` loads every sound configstring at map start (`-tft` for `.w3x`,
nothing for `.w3m`):

```
build/bin/openwarcraft3 -data "$WC3DATA" -tft -com_fast_forward +set vid_hidden 1 +set cl_camera_edge_scroll 0 \
  +set skip_cutscene 1 +map 'Maps/Download/compat/Castle Fight v1.12.w3x' +com_frame_limit 600 2>&1 | grep '^\[sound\]'
```

To see what a map's audio file really is, `mpqtool -mpq <map> cat <file> | head -c 64 | xxd` shows its header:
`RIFF....WAVEfmt ` with the fmt tag at byte 20, `ID3`, or an MPEG frame sync `ff fb`/`ff f3`.

## Profiling a slow map

When a map times out, profile it before guessing. `perf` needs Linux; on Windows, run the CI image privileged with
the data folder mounted read-only, and build with frame pointers so call chains resolve:

```
docker run -d --privileged --name oww-prof -v "$WC3DATA:/data:ro" open-work-work-ci sleep infinity
git ls-files -z --cached --others --exclude-standard | tar --null -T - -cf - | docker exec -i oww-prof bash -c \
  "mkdir -p /w && cd /w && tar -xf - && sed -i 's/^\tCFLAGS += -O2$/\tCFLAGS += -O2 -g -fno-omit-frame-pointer/' \
   Makefile && make -j12 BUILD=release build"
docker exec oww-prof bash -c 'cd /w && P=$(ls /usr/lib/linux-tools/*/perf | head -1) && \
  LD_LIBRARY_PATH=build/lib timeout 600 $P record -F 499 -g -o map.data -- build/bin/openwarcraft3 -data /data \
  -tft +dedicated 1 +set com_fast_forward 1 +set skip_cutscene 1 +map "Maps/Download/compat/<map>.w3x" \
  +com_frame_limit 1200 && $P report -i map.data --no-children --stdio --sort dso,symbol -g caller,0.5,callee'
```

The image is `tools/ci/Dockerfile` (`docker build -t open-work-work-ci tools/ci`); install `linux-tools-generic` in
it for `perf`. What the 2026-12 profiles found is in the Fixed table: a cubic Hero XP sum, a thread list walked per
queued action, an uncached ability-override scan and Legend of the Dragon's Hero levels running past its XP table,
none of them in the interpreter itself. The same five-map audit (3000 frames, 300 s limit, five at once) before and
after: Legend of the Dragon over 300 s to 63 s, Dark Deeds 60 to 32 s, JDay 54 to 26 s, Gaias Retaliation 164 to
131 s, with no dropped event; with the return bug supported as well, DotA 6.61c goes from over 300 s (126
threads ended at the loop limit) to 42 s with none. What is left in DotA's profile is the interpreter: unresolved
`libc.so.6` addresses under `VM_EvalCall`, `eval_IF` and `jass_set_value`, string compares from looking functions
and variables up by name on every call.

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

Each fix has a regression test in `wc3_custom_maps`, or in the suite the test name gives, that recreates the construct
without the map: `games/warcraft-3/game/tests/t_custom_maps.c`, with how scripts run and their per-player values in
`t_custom_maps_jass.c`, unit data in `t_custom_maps_units.c` and the naval maps in `t_custom_maps_naval.c`.

| Symptom (map) | Cause | Fix | Test |
| --- | --- | --- | --- |
| Script stops parsing, no triggers run (Legion TD Mega 3.44) | A UTF-8 byte order mark pasted into the middle of `war3map.j`, before a `function` keyword. Retail reads it as space. | `skip_space` in `jass/jlex.c` skips BOMs anywhere; the parser error now names the token and line. | `byte_order_mark_between_functions_reads_as_space` |
| Crash after 8 s (Vampirism Fire 5.09) | `local player p = GetLocalPlayer()` yielded `null`, and `DisplayTextToPlayer(p, ...)` dereferenced it. Retail natives ignore null handles. | Null guards in the trigger, camera-setup, cine-filter, sound and text-to-player natives. | `natives_ignore_null_handles` |
| Tips, vote and timer messages reach nobody (Vampirism Fire 5.09); stored local-player id is null (DotA 6.61c, 6.78c); a local-player `if` never takes its `elseif`/`else` (DotA, Legion TD, Island Defense, Troll and Elves, Castle Fight) | `GetLocalPlayer()` was expanded per player only inside an `if` condition or a `call` statement, so a stored value was `null` and the chain stopped at its first condition. | Per-player values: `GetLocalPlayer()` in the shared context holds one lane per player, natives given one run per player, and an `if` on one runs its chain per player ([jass-local-player.md](jass-local-player.md)). JASS snapshot version 12. | `stored_local_player_values_differ_per_player`, `local_player_if_takes_its_elseif_and_else`, `nested_local_player_if_keeps_the_players_context`, `per_player_values_survive_a_save_across_a_wait` |
| `unimplemented native: IsUnitIdType` (Element TD 3.0, Burbenog TD) | Not registered. | Reads the unit type's data: hero from the rawcode's capital letter, structure from `isbldg`, flying/ground from `movetp`, and the classification words (`Mechanical`, `Undead`, `Peon`, `TownHall`, `Ancient`, ...) from the `type` list. `IsHeroUnitId` uses the same hero rule. | `is_unit_id_type_reads_the_unit_type_data` |
| `unimplemented native: MultiboardGetTitleText` 106x (Bleach vs One Piece), `MultiboardClear` (Troll and Elves) | Not registered. | Title read-back, and Clear sets the row and column counts to 0. | `multiboard_title_reads_back_and_clear_empties_the_board` |
| `UnitSetConstructionProgress` not registered (Legion TD Mega 3.44, after its BOM was fixed) | Not registered. | `G_SetConstructionProgress` sets the site's progress as a share of its build time and completes it at 100%. | `construction_progress_follows_the_script` |
| `unimplemented native: GetDestructableName` (Plunder Isle order probe, #1222) | Not registered; the trigger stopped at the call. | `G_DestructableName` (`g_main.c`), shared with the hover name: a `WESTRING_` key resolves through `WorldEditStrings` without its quotes, a map's own name is kept, no name or a null destructable gives `""`. Retail gave `Summer Tree Wall`. | `wc3_destructable_name.resolves_world_edit_strings_and_keeps_map_names` |
| `unimplemented native: TriggerSyncStart` (Troll and Elves) | Not registered. | No-ops: one authoritative script has nothing to wait for. | `trigger_sync_calls_return_at_once` |
| `RegionAddRect rejected rectangle: MAX_REGION_SIZE (16) reached` 79x (DotA 6.61c and 6.78c) | Regions held at most 16 rectangles; DotA builds its regions from dozens. | Regions keep a growing list of areas; `RegionClearRect`/`RegionClearCell` append a clearing area, and the last area that covers a point decides. Cells snap to the 32-unit grid. Save version 161. | `regions_take_any_number_of_rectangles_clears_and_cells`, `wc3_save.region_areas_round_trip` |
| `M_LoadPathTex: not found: PathTextures\4x4SimpleSolid.blp` 32x (Footman War), 4x (TreeTag); those buildings had no footprint | The maps author the pathing texture (`upat`) as `.blp`; War3.mpq and War3x.mpq hold only the `.tga`, which retail reads: its own `UI/WorldEditData.txt` names `PathTextures\16x16Simple.blp` and `12x12Simple.blp` the same way. | `W3_PathTextureTga` (`games/warcraft-3/common/asset_names.h`): a missing `.blp` pathing texture is read from its `.tga`, by the game (`M_LoadPathTex`) and by the map previews' pathing (`W3_PathFoot`). | `pathing_texture_named_blp_reads_the_tga_and_none_reads_nothing` |
| `M_LoadPathTex: not found: none` 21x (Island Defense), 2x (BattleShips); `R_LoadModel: not found: none.mdx`, `.mdx`, `" .mdx"`, `_.mdx` once per map (Island Defense, Green Circle TD, DotA 6.61c, Hero Line Wars, Custom Hero Survival, Legion TD, Burbenog TD) | Retail's own "no asset" spellings: an empty cell, `_`, `-` and `none` (`Doodads.slk` pathTex, `DestructableData.slk` shadow). Maps reuse them with an extension or a space for dummy units' models (`.mdl`, `" .mdl"`, `none.mdl`) and missile art (`_.mdl`). Five places in the code kept their own partial list. | One rule, `W3_AssetPath`: the name before its extension, spaces trimmed, names nothing; a directory makes it a path. The game skips such pathing textures, shadows, art and replaceable textures where it reads them. Units keep their model slot, so a dummy unit stays a unit; the WC3 renderer (`R_GameNamesNoAsset`) loads that model as a silent, cached empty model. A real missing file still logs once. | `no_asset_spellings_name_nothing`, `renderer_model.no_asset_model_names_load_as_cached_empty_models` |
| `AddSpecialEffect("", x, y)` gave a null effect (DotA 6.78c's bird effect for non-allies); `AddSpecialEffect(".mdl", ...)` was freed a frame later (Castle Fight), so the map's `DestroyEffect` six seconds later missed | Retail returns a live effect that shows nothing; maps rely on it to keep one handle per player. | A persistent effect that names no asset lives, without a model, until `DestroyEffect`; a one-shot one is not created. | `special_effect_without_a_model_lives_until_destroyed` |
| Imported sounds silent: `alarm4.wav: not PCM format` (Castle Fight 1.12) and `Intheend.mp3: not PCM format` (Run Kitty Run 3), each followed by a misleading `unsupported WAV channels=0`; `S_FindSfx: out of sfx slots` 157x (Bleach vs One Piece) and 462x (Legion TD Mega) | Both files are RIFF/WAVE with fmt tag 0x55: MPEG Layer III frames, as Windows' ACM encoder writes them. The loader read only PCM, and picked MP3 by the `.mp3` extension, so MP3 frames named `.wav` failed too. The "channel count" was the PCM parser giving up with 0; no map in the sweep has a WAV with more than two channels. The client's sound table also stopped at Quake 2's 512 paths, and these maps register about 670 and 970. | `sound/s_sound.c` picks the codec from the content: RIFF/WAVE (PCM 8/16/24/32-bit, float, extensible, IMA ADPCM, MP3 frames; any channel count, averaged) or else minimp3, which finds the frame sync. The RIFF walk is bounded by the file; other formats log once with file, tag, channels and bits. The sound table grows. See [sound](https://github.com/saschb2b/open-work-work/blob/dev/architecture/sound.md). | `make test-sound`: `codec_follows_content_not_extension`, `wav_downmixes_any_channel_count`, `wav_reads_wide_float_and_extensible_pcm`, `ima_adpcm_wav_decodes_blocks`, `truncated_and_unsupported_wavs_are_bounded`, `sfx_table_grows_with_registered_paths` |
| `CreateLeaderboard: leaderboard registry is full` 122x in 3000 frames (Sheep Tag AI Kilroy 2.0) | The map rebuilds its board with `CreateLeaderboardBJ` on every rescue and destroys none; the registry was a fixed array of 32 in `level_locals_t`. | Boards are heap blocks in a growing list (`level.leaderboards`, `G_EnsureLeaderboards`), so a handle never moves; `DestroyLeaderboard` frees the slot for the next board. Each player is shown the board last set for it, as `CreateLeaderboardBJ` (`PlayerSetLeaderboard`, then `LeaderboardDisplay`) does on retail. Save version 162. | `leaderboards_have_no_count_limit`, `wc3_save.leaderboard_registry_round_trips_any_number_of_boards`, `wc3_save.leaderboard_assignment_to_a_missing_board_is_rejected` |
| `CL_ParseFrame: invalid terrain-mask RLE 1920x1024` 10x in 900 client frames, no Blight shown (Gaias Retaliation 1.1e) | The map is 480x256 tiles (`war3map.w3e` has 481x257 corners), so its 32-unit Blight grid is 1920x1024 cells. The payloads were valid; the client capped grids at 1024x1024 cells and refused the header. Only a client run shows it: the audit runs `+dedicated 1`. | `TERRAIN_MASK_MAX_CELLS` is 2048x2048, which holds a 480x480-tile map, and `G_BlightInit` refuses a larger grid with the same limit. No other sweep map is over 1024x1024 (Troll and Elves is exactly 256x256 tiles). | `blight_grid_of_a_480_tile_map_reaches_the_client`, `net.terrain_mask_takes_grids_of_480_tile_maps` |
| `R_LoadTexture: not found: ...\war3mapMap.blp` and the placeholder as the game's minimap (Uther Party) | The map ships a zero-byte `war3mapMap.blp` (its lobby picture is `war3mapPreview.tga`). The game's minimap and the menu preview took any member that opened. Separately, the map browser showed a preview the W3I hides; only Custom Game and LAN checked the flag. | `wc3_map_picture` (`common/minimap_render.h`) takes the first picture with any bytes, logging an empty one, for the map-info screens, the loading screen's melee preview and the game's minimap; `UI_FindMapPreviewTexture` applies the W3I hide flag for every screen. See [map pictures](loading-and-assets.md#map-imported-loading-screens-and-map-pictures). | `menu_fdf.map_preview_skips_empty_pictures_and_honours_the_hide_flag`, `renderer_terrain.map_minimap_skips_an_empty_war3mapmap` |
| New footmen stand at their barracks instead of walking to the rally point (Footmen Frenzy 9.0, 5.0, 5.4, Ultimate Footmen Frenzy) | The map's "Units Move to Rally Point" picks the player's buildings with `IsUnitType(u, UNIT_TYPE_TOWNHALL)` and orders new units to its rally. `IsUnitType` answered the classification types (`TOWNHALL`, `PEON`, `SAPPER`, `ANCIENT`, `GIANT`, `UNDEAD`, `MECHANICAL`, `SUMMONED`, `TAUREN`) only from `UnitAddType`, never from the unit's `type` list. | `G_UnitHasClassification` reads the `type` list (UnitBalance in TFT, UnitData in ROC) like `IsUnitIdType`, with `UnitAddType` and `UnitRemoveType` overriding it per unit. Save version 166 stores the removed set. | `is_unit_type_reads_the_unit_classification`, `wc3_save.removed_unit_classification_round_trips` |
| A dead Hero is never offered for revival, and a right-click with the Barracks selected places no rally flag (Footmen Frenzy 9.0 AI, which removes the Tavern and marks its Barracks and their upgrades `urev=1`) | `urev` (Revive) is a bool in `UnitMetaData.slk`, stored as an int in `war3map.w3u`, and goes to the profile's text field; the int was dropped, so no Barracks could revive, and, as reviving is what gives this Barracks its rally point, none had a Rally either. With that fixed, the map's Hero `U005` (a custom Crypt Lord) still got no button: the button read its Art from a `[U005]` txt section, which a custom unit does not have. | Int and bool edits reach text fields as their decimal text ([object data the game skips](#object-data-the-game-skips)); the revive and awaken buttons read the Hero's profile Art, which a custom unit copies from its base. | `wc3_map_revive_building.*`, `wc3_map_rally_building.*` |
| Computer players never attack (Footmen Frenzy 9.0 AI, Footman Frenzy 5.0 AI, and the AI of any map without gold mines) | `common.ai` finds enemy bases and its own towns through `GetEnemyBase`/`GetTownUnitCount`, which the engine counted as units with a gold drop-off. FF's town is a barracks typed `TownHall` with no drop-off, so the AI found no enemy base and kept its army home. 1.29.2's data agrees with the classification: every race's hall is `TownHall` in `UnitBalance.slk`, the Necropolis and Tree of Life return no gold, and `common.ai` asks `TownHasHall` and `TownHasMine` separately. | `G_BotTown` counts living, finished units with the `TownHall` classification; gold-mine ownership still goes by the nearest drop-off. See [player AI](player-ai.md#towns-are-town-halls). | `wc3_bot.enemy_base_is_a_town_hall_without_resource_return` |
| `MultiboardGetItem: cell out of range` 302x in 3000 frames (DotA 6.78c), Warlock 0.99c's 31-column board | Boards held at most 24 rows x 12 columns inline. DotA's stats board is `21+max(K2O,K3O)+1` (+2) rows by `1+(K2O+K3O)*2` columns, up to 29 x 21; Warlock's is 31 columns by players+1 rows. Retail documents no limit: the 1.29.2 World Editor GUI stops at 32 rows and 28 columns (`TriggerData.txt`), and JASS goes past it. | Each board owns one block of exactly rows x cols cells (`G_ResizeMultiboard`, which keeps the cells both sizes share); the HUD strides by the board's own column count, empty cells write no frame, and a board too big for one layout layer draws its first cells and says so once. Save version 163. | `multiboard_takes_the_sizes_maps_ask_for`, `wc3_multiboard.large_board_reaches_the_client_within_the_layer`, `wc3_multiboard.board_beyond_the_layer_budget_keeps_frames_inside_the_table`, `wc3_save.large_multiboard_round_trips` |
| Line Tower Wars 7 1.1 (95): towers built from the Farm never fire, and creeps with their attack turned off attack and break the maze | Map edits to a unit's weapons (`uaen`, `ua1b`, `ua1g`, `ua1r`, `ua1c`, ...) were never applied: the weapons table was the one unit table without a map override, and `G_UnitWeapons` read the base unit's row. Target lists (`ua1g`, `ua2g`) arrive as text, like `targs1` in the SLK, but were mapped to the number. | `AddMapUnitWeaponsOverride` builds the weapons row like the other unit tables, and `G_UnitWeapons` reads it first; `ua1g`/`ua2g` go to the text and get the same mask as the SLK. The rows are rebuilt from the map, not saved. | `map_weapon_edits_give_and_take_attacks` |
| A builder's command card is empty and no tower can be built (Wintermaul DV 4, GREEN TD, Legion TD) | Build and train buttons read Art and Buttonpos from the stock unit text, which has no section for a map's own unit, so every custom tower and trainee was dropped; a map's icon (`uico`) or button place (`ubpx`, `ubpy`) for a stock unit never showed. Then the towers covered each other: Wintermaul's Fire Minion builds six towers on two stock bases, four on the Watch Tower's cell, and the build menu wrote each at its Buttonpos, so two of six showed. | The buttons read the unit's profile, which holds the base unit's text with the map's edits; `Buttonpos` is one `buttonPos` pair that `ubpx` and `ubpy` write. The build menu spreads buttons that share a cell as every card does ([command card layout](command-card-layout.md), `G_ResolveCommandButtonCollisions`): the first keeps its cell, each later one takes the first free cell after its own, and Cancel's cell stays free. | `build_buttons_of_custom_units_show_their_icons`, `build_menu_moves_towers_that_share_a_button_place` |
| Legion TD Mega 3.44's Race Picker shows one race and Random instead of ten races | Its `Upgrade=` list names ten races, all at `Buttonpos=0,0`, and it has no `Trains` list. Colliding buttons were spread only on producers with a `Trains` list, so the races covered each other. 1.29.2 shows all ten, row by row from the top left, then Random at 2,2 and Next Page at 3,2 where they are authored. | Every card spreads colliding buttons ([command card layout](command-card-layout.md), `G_ResolveCommandButtonCollisions`): the first keeps its cell, each later one takes the first free cell after its own, row by row. | `wc3_upgrade_button_collisions.*` |
| At a defeat only the loser reads `%s wurde besiegt.` (Wintermaul DV 4, GREEN TD MegaPro 11.6) | `DisplayTimedTextFromPlayer`, which `CustomDefeatBJ` uses for `PLAYER_DEFEATED`, showed its text to its player argument and left `%s` in it. | Every player is shown the text (or the one machine of a `GetLocalPlayer` branch), with the player's name for the first `%s`, as on retail ([end-game lifecycle](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#player-result--end-game-lifecycle)). | `text_from_player_shows_everyone_the_players_name` |
| `unknown function: MultiboardSetItemsValue` (UltiFootsSE .66b): the script stopped there, so the kill board stayed empty | `MultiboardSetItemsValue`, `MultiboardSetItemsValueColor` and `MultiboardSetItemsIcon` were not registered (their sisters `...Style` and `...Width` were). | Each sets every cell of the board, like its one-item form. | `multiboard_sets_every_item_at_once` |
| No level ever starts (Wintermaul DV 4): after the difficulty choice no wave spawns and no level timer appears | Wintermaul starts each level when the creep player's food used "becomes Less than or equal to 0": it kills a 10-food placeholder unit two seconds in, and later the last creep of a wave dying or leaking does the same. `TriggerRegisterPlayerStateEvent` was a stub that registered nothing, and `GetEventPlayerState` returned null. | The event fires when the state enters the limit (retail `TriggerStrings.txt`: "becomes"), checked at the start of every frame against the state the subscription last saw (`event_t.limit_seen`, from registration on). Save version 167. See [trigger context](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#trigger-context-contract). | `player_state_event_fires_when_the_state_becomes_the_limit`, `wc3_save.player_state_event_baseline_round_trips` |
| Castle Fight v1.12's lane walls are not built; DotA 6.78c takes every point for unwalkable | `SetTerrainPathable` did nothing and `IsTerrainPathable` answered true everywhere. | `SetTerrainPathable` sets or clears the type's bit in the map's own 32-unit pathing cell and rebakes movement; `IsTerrainPathable` answers true where the type may not pass, as retail does ([terrain pathing](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#terrain-pathing)). The edits are saved (save version 168). | `terrain_pathable_edits_the_cell_and_answers_true_where_blocked`, `wc3_save.terrain_pathing_edits_round_trip` |
| Empty slots and the neutral players get barracks that spawn footmen (Footmen Frenzy 5.4); the hero taverns die five seconds in (Footmen Frenzy 9.0's leave check kills the units of every player in `GetPlayersAll()` whose slot is not playing) | `ForceEnumPlayers`, which fills `GetPlayersAll()`, took all sixteen players. 1.29.2's (`0x490840`, enumerator `0x5019d0`) walks players 0-23 and skips a player whose slot state (the player's `+0x2d0`, which `GetPlayerSlotState` at `0x494980` returns) is empty, so neutrals and empty slots are out and a player who left stays in. | `ForceEnumPlayers` and `ForceEnumPlayersCounted` take the playable players whose slot is not empty (`G_ForcePlayerExists` in `api_misc.h`). | `force_enum_players_takes_the_players_in_the_game` |
| Started with `+map` or the editor's test-play, every User slot plays: Element TD 3.0's board lists Players 1 to 8 and builds all eight lanes, X Hero Siege sends eight players' waves | With no lobby, every W3I User slot kept `kPlayerTypeHuman`, so `GetPlayerSlotState` said PLAYING for slots nobody held. In 1.29.2 Element TD's "Setup Players" lists only WorldEdit. | `G_ResolveMapPlayers` (`g_spawn.c`) leaves extra users empty on fixed maps. [Direct launches](../../running-the-game.md#command-conventions) with adjustable settings add one computer. | `process_map_launch.direct*`, `wc3_direct_opponent.*`, `wc3_custom_opponent.*` |
| The defeated player is shown "Victory!" (Footmen Frenzy 9.0, two teams): ten seconds after the winners' `CustomVictoryBJ` every team was declared the winner | `GetPlayerSlotState` said `PLAYER_SLOT_STATE_LEFT` for every player `RemovePlayer` removed, so the map's leave check took the winners out of `GetPlayersAll()`, and its win check, which wants every other player out of that force, then held for every team. 1.29.2's `RemovePlayer` (`0x4bfe20`) writes LEFT only for a result other than victory. | A winner stays `PLAYER_SLOT_STATE_PLAYING`; defeat, tie and neutral leave ([victory and defeat](architecture/ui-flow.md#victory-defeat-handoff)). | `a_winner_keeps_playing_so_the_leave_check_spares_it`, `wc3_jass_map.victory_publishes_event` |
| Tree Tag 6.94's Status board lists the empty slots as "Open" | `GetPlayerName` answered the slot's lobby label ("Open", "Closed"), or the W3I name, or an empty string for a player the map does not list. 1.29.2 (a two-player probe under `-loadfile`, and Tree Tag's board) answers "Player 3" for an empty slot even when the W3I names it ("Tony"), "Player 25" for Neutral Hostile, and the name for a human, a computer ("Computer (Normal)") or a player who left. | `G_InitMapPlayer` (`g_spawn.c`) names a player the W3I does not list, or whose slot is empty (`kPlayerTypeNone`: the lobby's Open and Closed, a `+map` launch's extra User slots), GlobalStrings' `PLAYER`, a space and the player number + 1; `SetPlayerName` still renames it. A W3I Neutral or Rescuable slot keeps its W3I name: retail's is not measured. | `process_map_launch.names_of_empty_slots_are_player_and_their_number` |
| `WC3 event queue overflow` 16782x per event type (Legend of the Dragon), 4953x (Dark Deeds 6), 2384x (JDay 1.99b) | Retail runs a trigger inside the call that caused its event. Here events wait in a ring drained once per frame, and bursts of thousands (Heroes raised to level 2900, 4400 units made in one frame, stacked unit-in-range pairs) passed its 4096 entries. | The ring grows (`G_ReserveEventQueue`); the save layout is unchanged. See [the event queue grows](trigger-events.md#the-event-queue-grows). | `event_burst_past_the_queue_size_reaches_every_trigger`, `wc3_game.event_queue_grows_without_overwriting_pending_events` |
| Legend of the Dragon never left map init in 600 s | It raises `MaxHeroLevel` and sets Heroes to level 2900 at init. Hero XP was summed by replaying `NeedHeroXP`'s formula for every index and every level, cubic in the level (24 s for one Hero). Then each queued trigger action appended its thread by walking every live thread. | `G_HeroWalkXP` sums the table in one walk; the VM keeps the thread list's tail (`coroutine_tail`). | `hero_raised_to_level_2900_gets_the_formula_xp_at_once`, `threads_queued_behind_a_sleeping_thread_all_run` |
| Legend of the Dragon logged `CreateTextTag: texttag registry is full` 22818x and stayed slow after the two fixes above | Its `war3mapMisc.txt` sets `MaxHeroLevel=9000` and `NeedHeroXP=120` on the stock formula, so the cumulative XP passes `UINT32_MAX` near level 630. Every later level then needs the same saturated XP, and the level read back from it was 9000: each `SetHeroLevel(u, 2000..2900)` at init made 18,000 level events, and the `E00Q` Hero's victory trigger (`GetHeroLevel >= 4000`, which floats a text tag for 5 s) fired for thousands of them. | `G_HeroSetLevel` gives the Hero the level the script asked for (up to `MaxHeroLevel`), also when its XP can no longer grow; XP alone still reads its level from the table. | `set_hero_level_past_the_xp_range_sets_that_level` |
| A quarter of DotA 6.61c's frame time in `G_AbilityData` | The scan over the map's W3A overrides (hundreds in DotA) ran before the rawcode cache on every call. | The cache holds the override with the row (`AbilityDataEntry`) and has 1024 entries; adding an override bumps its generation. | `wc3_slk.map_w3a_applies_levels_and_data_a` |
| DotA Allstars 6.61c ended 103 threads at the loop iteration limit and stopped before frame 3000 in 300 s; `I2S` got a handle (`invalid native argument: expected jasstype_integer (I2S in D11)`) | The map predates patch 1.24 and uses the return bug: `H2I` (`returns integer`, `return h`) gives a handle's id, and `I2G`-style functions give the handle back. The VM returned the handle unchanged, so arithmetic read 0, `ReleaseGroup` never found its group, the 120-group pool ran dry and its taker spun past the limit on every call. The loop guard exposed the missing handle conversion. Changing the iteration limit would still leave the pool empty. | `jass_doreturn` turns a returned handle into its `GetHandleId` id and an id back into its handle, a deliberate superset of 1.29.2, which refuses such scripts (owner decision, 2026-12-06), so DotA 6.61c and JDay 1.99b play; the loop-limit error names its function. JASS snapshot version 13, save version 169. See [the JASS contracts](custom-map-script-contracts.md#jass). | `return_bug_turns_a_handle_into_its_id`, `wc3_save.return_bug_handle_ids_round_trip`, `wc3_jass_map.endless_loop_ends_the_thread_with_a_runtime_error` |
| No hero can be picked (X Hero Siege 3.12 to 10.0.2, F-Day): double-clicking a hero does nothing | The heroes belong to Player 9 and each player's `TriggerRegisterPlayerSelectionEventBJ` trigger waits for two selections of the same hero within 0.3 s ("Double click a hero to select him"). Player-unit selection events matched the selected unit's owner, so Player 1's trigger never fired, and a click on the already-selected hero published nothing. | Selection events carry the selecting player (`gameEvent_t.player`, which the dispatcher matches and `GetTriggerPlayer()` returns), and a click on a selected unit selects it again. See [selection events](selection-and-control.md#jass-selection-events). | `double_click_picks_a_hero_another_player_owns`, `wc3_api.client_selection_publishes_selection_events_once_per_delta` |
| Leaked creeps stand next to the King and the King does not hit them (Legion TD Mega 3.44), so no lane is ever cleared | The King (`h00K`) and the wave creeps author their weapon targets as `enemies` or `enemies,vulnerable`: who, but no unit type. `ParseWeaponTargetMask` read a list without a type as "attacks nothing". Retail admits every type then, as spells already did here. | A list that names a target but no type gets ground, air, structure and ward; `_` and `none` still attack nothing. | `weapon_targets_without_a_type_attack_every_unit_type` (`t_custom_maps_td.c`) |
| Selling a tower removes the Sell unit and leaves the tower (Line Tower War 25.1, 18276) | The map sells by training its Sell unit in the tower; its `EVENT_PLAYER_UNIT_TRAIN_FINISH` trigger removes `GetTriggerUnit()` and `GetTrainedUnit()` and refunds the trigger unit's point value. The finish event named the new unit as the triggering unit, as if it had trained itself, and the producer's own `EVENT_UNIT_TRAIN_FINISH` was never sent. | `s_train.c` publishes both finish events on the producer with the new unit as source, as it already did for the start events, so `GetTriggerUnit` is the tower and `GetTrainedUnit` the Sell unit. | `train_finish_names_the_trainer` |
| No train-cancel trigger ever runs (found by reading `s_train.c` after the Line Tower Wars sell fix; none of the four Line Tower Wars maps registers one) | The cancel events were published on the queued unit, and the cancel frees it at once, so the event queue dropped them. | Both cancel events are published on the producer with the cancelled rawcode as the event value, which `GetTrainedUnitType` reads. | `train_cancel_names_the_trainer_and_the_type` |
| Legion TD Mega 3.44 crashes (segfault in `G_FreeEdict` from `G_RunEntities`) about 190 s into level 1 | `RemoveUnit` hides a unit and queues its free for the end of the tick. When another path freed a queued unit first, `G_CancelDeferredFree` swapped the last entry in and shrank the count, but `FOR_LOOP` had kept the old count as its bound: when the freed unit was the last entry, its stale copy past the new end matched again and again, dropping the other queued removals until the count wrapped and the swap read far outside the array. | The loop reads the count on every pass and steps on only past entries it keeps. | `wc3_deferred_free.*` |
| The host gets no builder and is defeated as soon as the vote ends (Element TD 3.0); the board lists only Players 2 to 8 | "Setup Players" gives a builder to every playing user `p` for whom `IsPlayerAlly(p, Player(0))` holds. The native read the alliance table, which has no entry for a player and itself, so the host was not its own ally (and `IsPlayerEnemy(p, p)` was true). | A player is its own ally and never its own enemy, as `G_PlayerTreatsPlayerAsAlly` already said inside the game. | `a_player_is_its_own_ally` |
| The game freezes after a team is defeated, when a player queues research (Footmen Frenzy 9.0); before that, units and queued research vanish | Once a team has left `GetPlayersAll()`, its trigger ("Players 1 to 3" ... "Players 10 to 12") calls `RemoveUnit` on the team's three preplaced shops (`gg_unit_n00R_0071` ...) every five seconds. A JASS unit handle held the raw edict pointer, so once `G_Spawn` gave a shop's slot to something else, each call removed that: another player's unit, then a queued research. The research left its slot without leaving the Necropolis' queue; the next research spawned in that slot was linked after itself, and `G_ClearTrainingQueueFood` walked that loop forever on the server thread. | A handle to a removed unit, item or destructable stays a handle to the removed object and natives given it do nothing ([the contract](custom-map-script-contracts.md#jass)). A queue entry freed by any path leaves its producer's queue first, and a queue walk longer than `MAX_BUILD_QUEUE` stops and logs `production queue of entity N ... chain is corrupt`. | `wc3_stale_handle.*` (`t_stale_handle.c`) |
| Castle Fight v1.14b's wall trees and gates (20000 hit points in the map) die like stock trees; `Map object data: bhps edit stored as type 2 does not fit its field` | `DestructableMetaData.slk` types `bhps` (HP) as `unreal` and World Editor stores the edit as a real, but `DestructableData_t.maxHealth` was an integer, so every real edit was dropped. | `maxHealth` is a float, read from the SLK and the edit as a real. | `wc3_destructable_hp_edit.unreal_hit_points_edit_reaches_the_row` |
| The host starts Cube Defense 5.2 with 0 gold while every other player gets 10 | The difficulty button gives gold through `ForForce(GetPlayersAllies(Player(0)), ...)`. `ForceEnumAllies` and `ForceEnumEnemies` still read the alliance table, which has no entry for a player and itself, so Player 0 was not among its own allies (and was among its own enemies). | Both use `G_PlayerTreatsPlayerAsAlly`, as `IsPlayerAlly`, `IsPlayerEnemy` and `IsUnitAlly` do. | `allies_include_the_player_and_enemies_exclude_it` |
| A lone captain earns 2 gold a second instead of 5 (BattleShips PRO 1.187: 205 gold in 1.29.2 and 200 here at the vote) | The map counts its human players with `ForForce(GetPlayersAllies(Player(0)), ...)` and `GetPlayerController(...) == MAP_CONTROL_USER`, and pays by that count. `ForceEnumAllies` and `ForceEnumEnemies` walked every player of the map, so the empty user slots of the captain's team were counted. 1.29.2 walks the players `ForceEnumPlayers` walks (no empty slot, no neutral) and runs the filter on each before the alliance test: `force-enum-empty-slots.j` gave `GetPlayersEnemies(Player(0))` no member and ran both filters twice with two players in the game. | Both walk `G_ForcePlayerExists`, filter first. | `wc3_force_enum_slots.allies_and_enemies_skip_empty_slots_and_neutrals` |

Not engine bugs: `R_LoadTexture: not found: LoadingScreenTL.tga` (and `TR`, `BL`, `BR`; Pyramid Escape) and
`not found: FullScreen.blp` (GREEN TD MegaPro). The loading-screen models these maps name in their `w3i` load from
the map, but the textures the models name are in neither the map (every hash entry of its table is accounted for)
nor the game's archives, so retail cannot load them either. The lookup order itself matches retail; see
[map-imported loading screens](loading-and-assets.md#map-imported-loading-screens-and-map-pictures).

## Object data the game skips

A map's object-data files edit the game's tables. `G_SetMapUnitOverrides` and `G_SetMapAbilityOverrides`
(`games/warcraft-3/game/core/g_metadata.c`) apply them through the `UnitsMetaData` field table and
`ApplyMapObjectTypedField`, which converts the type the file stores (int, real, unreal or string) to the field's.
An int or bool (stored as an int) that goes to a text field becomes its decimal text, the way the txt and SLK files
hold it (`Revive=1`): `urev` (Revive), `uspe` (special), `urqc` (Requirescount), `ulfi`/`ulfo` (looping sound fades)
and the destructables' `btxi` (texID). These used to be dropped, so Footmen Frenzy's Barracks, marked `urev=1`,
offered no Revive Hero. An edit that still does not fit keeps the base value and is logged on stderr as
`Map object data: <id> edit stored as type <n> does not fit its field`. These edits are still lost, found by
comparing 1.29.2's `*MetaData.slk` with the field table and checked against the W3U files of four Line Tower Wars
maps:

- **Units (`war3map.w3u`).** Every field has a table entry, but some edits are dropped:
  - The splash target lists `ua1p`/`ua2p` are text in the file and go to a number. The stock column `splashTargs1`
    has the same problem: it is read as a number (0), so splash falls back to the attack's own targets.
  - `udaa` (default active ability) is text and goes to a rawcode, and `uarm` (armor sound) is text and goes to a
    number.
  - The launch offsets `ulpx`/`ulpy`/`ulpz` go to UnitData's ROC columns, while TFT reads UnitWeapons' `launchX`
    first, so on TFT the stock value wins.
- **Items (`war3map.w3t`).** `iarm` (armor sound) is text and goes to a number. Texts go through `MapItemModString`.
- **Destructables (`war3map.w3b`).** 24 of 52 fields have no entry: `bsuf`, `btsp`, `blit`, `bflo` (fatLOS),
  `buch`, `bcpd`, `bclh` (cliff height), `bfxr` (fixed rotation), `bcpr`, `bfra`/`bfvi` (fog radius and
  visibility), `bsmm`, `bmmr`/`bmmg`/`bmmb`, `bumm` (minimap colour), `bbut`/`bret`/`breg`/`brel` (build and repair
  time, gold and lumber repair cost), `busr`, `bgse`/`bgsc` (selectable, selection circle) and `bgpm` (portrait
  model). The tint `bvcr`/`bvcg`/`bvcb` (TFT's `colorR`/`colorG`/`colorB`, white where Reign of Chaos has no
  column) applies at spawn through `G_InitializeAuthoredVertexColor` and reaches the client in the entity tints of
  the game datagram (`wc3_destructable_tint.*`; Castle Fight v1.14b's red "Lava" lane walls).
- **Doodads (`war3map.w3d`).** Only `dfil` (model) and `dvar` (variations) apply; the other 33 fields do not,
  among them `dmas`/`dmis` (scale), `dvr1`/`dvg1`/`dvb1` (tint), `dptx` (pathing texture), `dwlk` (walkable) and
  `dshd` (shadow).
- **Abilities (`war3map.w3a`).** `alev`, `arlv`, `alsk`, `apri`, `atar`, `amcs`, `acas`, `adur`, `ahdu`, `acdn`,
  `aare`, `aran`, the `UnitID` fields and numeric `DataA`-`DataI` apply. The 50 profile fields (AbilityMetaData's
  `slk` Profile rows: names, tooltips, icons, art, missile and lightning art, attachment points, hotkeys, button
  positions, requirements, orders, sounds) are read by `G_MapAbilityText` (`g_ability_map.c`), and a custom
  ability's field the map leaves alone is its base's. Not applied: `abuf` (buffs), `aeff` (effects), `aher`,
  `aite`, `arac`, `achd` and text `Data` fields (order strings, unit lists). A level the map adds with `alev`
  (`G_SetMapAbilityOverrides`, `g_metadata.c`) takes the row's own AbilityData.slk column wherever the map sets no
  value of its own: levels 1 to 4 their column, an empty one included, and level 5 and up the fourth column
  (#1460). Footman Frenzy v5.0 AI raises the Firelord's Summon Lava Spawn (`ANlm`, three levels, a stock fourth
  column of `Cool4` 35 and `Dur4` 60) to six and sets only Data B per level; 1.29.2's levels 4 to 6 had a 35 s
  cooldown. Death Coil (creep) (`ACdc`, one level) raised to four cast its levels 2 to 4 with no mana, no cooldown
  and no damage. Both measured on 1.29.2 (`ffl.j` on Footman Frenzy's own object data, `lvl.j`; not committed).
  Tests `wc3_map_ability_levels.*`, `wc3_summon_from_attack.a_maps_added_levels_keep_the_cooldown`.
- **Buffs (`war3map.w3h`).** `MapBuffText` reads the tooltips and the art, attachment and sound fields. Not read:
  `flig` (lightning), `fmsp`/`fmac`/`fmho` (missile speed, arc, homing), `feff` (is effect), `frac`, `fspd`, and
  the editor-only `fnam`/`fnsf`.
- **Upgrades (`war3map.w3q`).** Read ([map upgrades](research-and-upgrades.md#map-upgrades-war3mapw3q)): levels,
  costs, times, effects, class, race, and the per-level names, tooltips, icons, hotkeys and requirements. Not read:
  `glob` (global).

## Open gaps

Seen in the sweep and not yet fixed. Each line names the map that shows it.

- **Per-player text on shared objects.** DotA 6.61c and 6.78c title their multiboard with each player's own
  kills and deaths (`MultiboardSetTitleText(mb, s)` with `s` built from `GetPlayerId(GetLocalPlayer())`). Retail
  keeps one title per machine; the one board here keeps the last player's (logged once, `JASS: MultiboardSetTitleText
  got a per-player argument`). Multiboard titles and cells, leaderboard labels and texttag text need per-player
  storage; see the limits in [jass-local-player.md](jass-local-player.md#accepted-limits).
- **Events wait for the frame.** Retail runs a trigger inside the call that caused its event; here it runs from the
  queue later in the frame, so a condition reads the state after the whole call (a Hero's final level after
  `SetHeroLevel`, not the level of that event). See [the event queue grows](trigger-events.md#the-event-queue-grows).
- **The interpreter looks names up by string.** After the fixes above, string compares under `VM_EvalCall`,
  `eval_IF` and `jass_set_value` are the largest share of DotA 6.61c's profile; resolving functions and variables
  once at parse time is the next speed-up.
- **The return bug for strings.** A function `returns integer` that returns a string (some maps' debug helpers) is
  not turned into a string id.
- **Audio files no archive holds.** After the codec fix, a 600-frame client run of all 37 maps logs only `failed to
  read audio file`, 171 lines, for paths no archive holds. Most are files the map names but does not contain, so
  retail cannot play them either: 154 `OnePiece\...`, `Bleach\...` and `Special\...` MP3s in Bleach vs One Piece,
  `war3mapImported\cheer.wav` and `applau11.wav` (JDay), `war3mapImported\Chicken Rr2.wav` (Island Defense) and
  `Buildings\Orc\PigFarm\PigFarmWhat1.wav` (JDay; no MPQ has it). Two have causes of their own:
  - `Sound\Interface\Warning.wav` on every `.w3m` (ROC) map: ROC's `UISounds.slk` row `Warning` names that file, but
    only War3x.mpq holds it. Whether retail ROC finds it some other way has not been checked.
  - `Sound\Units\Combat\`, an empty file name (Footmen Frenzy, Kodo Tag, Pyramid Escape, Run Kitty Run, Sheep Tag,
    Vampirism Fire, X Hero Siege, JDay): retail `UnitCombatSounds.slk` ends the `Metal*Heavy*` rows' `FileNames`
    with a comma, and `G_SoundRowVariantCount` in `games/warcraft-3/game/audio/g_sound.c` counts the empty fourth
    variant, so one hit in four asks for the directory.
- **Other fixed script registries (not hit in the sweep).** `level_locals_t` still holds these as fixed arrays
  saved by index, the shape the leaderboards had: timer dialogs (`MAX_TIMERDIALOGS` 64), multiboards
  (`MAX_MULTIBOARDS` 16, the board count, apart from the cell size above) and their item views (`MAX_MULTIBOARD_ITEMS`
  256), hashtables (`MAX_HASHTABLES` 256), dialogs and buttons (512 and 2048), quests (256, 16 items each) and text
  tags (100). A map that creates one of these per event without destroying it will hit the cap; check retail's own
  limit (1.29.2 also caps hashtables and text tags) before growing one, and follow `G_EnsureLeaderboards`.
- **Text MDL models.** Troll and Elves' `w3i` loading model `war3mapImported\wallpaper-052512x512512x512.blp.mdl` is
  in the map as text MDL (War3 Model Editor 1.08 export); the renderer reads only binary MDLX, retries the name as
  `.mdx`, and draws an empty model, so the loading screen has no picture. Needs a text-MDL reader feeding the MDX
  loader, and a check whether 1.29.2 reads text MDL at run time.

## Genre checks

A clean bounded run proves only that a map's script loads. Each genre below lists the maps checked, the steps a
player goes through from the first minute to a finished game, and each step's status.

### Tower defense

See [Tower targeting, sales and wave orders](tower-defense.md) for Counter-Strike TD 4.0 Beta 34.

Players build towers along a path or a maze; creeps spawn in waves, walk to an exit and cost a life each when they
get there. Three styles: maze TD (players wall the creeps' way with towers: Wintermaul), fixed-lane TD (the path is
fixed and towers line it: GREEN TD, Element TD, Burbenog TD, Green Circle TD) and fighter TD (players buy fighters
that meet each wave in their lane: Legion TD).

Maps checked, by epicwar map ID: Wintermaul DV 4 (1), Wintermaul Wars XII (72), GREEN TD MegaPro 11.6 (12211),
Element TD 3.0 (7519), Burbenog TD hybrid 2.27 (164), Green Circle TD Mega 10.5 (179039), Tower Survival 2.0d (58750)
and Legion TD Mega 3.44 (202849).

| Step | Engine features | Status |
| --- | --- | --- |
| The host picks a mode or difficulty | dialogs (`DialogDisplay`, `TriggerRegisterDialogButtonEvent`), chat votes, timers | Works: Element TD runs on after a click on "Allow Players To Vote"; Green Circle TD and Tower Survival wait for the host's dialog, as on retail |
| Each level starts when the last wave is gone, or on a timer | `TriggerRegisterPlayerStateEvent` (food used of the creep player becomes 0), timers | Fixed in #83: no Wintermaul DV 4 level ever started (`player_state_event_fires_when_the_state_becomes_the_limit`). Legion TD, GREEN TD, Burbenog and Element TD start level 1 on a timer |
| Waves spawn and walk the path | `CreateUnit` in rects, `TriggerRegisterEnterRectSimple`, `IssuePointOrder` move and attack-move chains | Works: creeps reach the exit in Wintermaul DV 4, GREEN TD, Burbenog and Element TD; Legion TD orders every lane |
| A leak costs a life; the board shows lives and rounds | `SetPlayerState`, multiboards and leaderboards, timed text | Works: Wintermaul's multiboard counts rounds, Burbenog counts 25 lives down, GREEN TD its 60 chances |
| Losing ends the game for that player | `CustomDefeatBJ`, `DisplayTimedTextFromPlayer` | Works; the announcement ("%s wurde besiegt.", to the loser alone) is fixed in #89 (`text_from_player_shows_everyone_the_players_name`) |
| A builder's card offers the map's towers | `ubui`/`utra` lists, the unit profile (`uico`, `utip`, `ubpx`, `ubpy`), Buttonpos collisions | Fixed in #147: Wintermaul's Fire Minion showed only Cancel (custom towers had no stock Art, and six towers on two stock places hid each other). Element TD's host had no builder at all until #146 (`IsPlayerAlly(p, p)` was false) |
| Towers attack, splash and slow | map weapon fields (`ua1b`, `ua1c`, `ua1r`, `ua1w msplash`, `ua1z`, `uaen`) on custom buildings | Works with towers built through the real order path: Wintermaul DV 4 towers kill three waves, bounty is paid, each leak costs a chance; GREEN TD's towers fire and kill (with a few towers most creeps leak, as the map intends). Splash, slow and orb effects were not checked one by one. Legion TD's King and creeps fight since #139 (a weapon target list without a type admitted nothing) |
| The next Legion TD level comes once the lanes are clear | fighters and the King kill the wave | Cause found, level 2 not yet reached. The level ends from trigger `UV` ("End Level Handler"), which a 0.5 s timer runs once both lanes' creep groups are empty; creeps leave those groups only by dying. Leaked creeps stood beside the King without fighting (#139), so no level ever ended. Since #139 the King kills leaks ("West Alive" 36 to 33), but no fighter can be bought: the Race Picker (`e000`, a unit whose `Upgrade=` lists the builders `u001` and others, all plain units) shows an empty card, because the engine offers upgrades only into buildings (`G_ProducerCanUpgrade`). Alone, the West King falls at about 250 s. The crash at 190 s is fixed in #140 |
| Unit classes in spawn and attack filters | `IsUnitType` with `ANCIENT`, `GIANT`, `MECHANICAL`, `PEON` (Element TD's spawn setup, Burbenog's attack triggers, Legion TD) | `IsUnitType` reads the classifications on dev (compat-footmenfrenzy). Rechecked: Element TD reaches level 1 with the host's builder (#146), Burbenog votes its difficulty and counts lives down from level 1, Legion TD runs its level; none logs a script error. The filters themselves (Element TD's boss kills and kicks, Burbenog's attack triggers) are not reached in a bounded run without a defense |
| Towers and spells that deal damage by script | `UnitDamageTarget` with attack and damage types (Legion TD 11 calls, Element TD 4, Green Circle TD 3, Tower Survival 1) | Depends on the compat-footmenfrenzy fix of triggered attack and damage types |
| Towers are built on the grid; a blocked maze is handled | builders, `ubld`, pathing textures, build placement | Placement works through the real order path: five Flare Towers stand across Wintermaul's west lane at y=1024 (x -4096 to -3584); the cell at x -3456 is refused as terrain-blocked (cliff). A complete block was not reached in a bounded run: the wall has to stand before level 1's creeps pass (about 56 s), and commands sent through `com_cmdfile` faster than the game reads them are lost at low frame rates. The map's rule is its tip 1, "Never block with towers, it will cause units to run down a different path or attack", and its "Prevent Attack" trigger sends any creep that attacks a player's unit to the exit ship (a lost chance). What our movers do at a full block is unverified |
| Upgrade a tower; sell it | `uupt` upgrades; sell by training a dummy (`utra nC57`/`ncop`) whose `EVENT_PLAYER_UNIT_TRAIN_FINISH` pays `GetUnitPointValue` (`upoi`) and removes both | Works: GREEN TD's `h000` upgrades to `h002` through `uupt` (1 gold) and sells through `ncop` (+25 gold, tower gone); a Wintermaul tower sells for 7 gold ("You recieved 7 gold for selling a Flare Tower") since the train-finish fix in #110 |
| Script walls | `SetTerrainPathable`, `IsTerrainPathable` | Fixed in #84 (Castle Fight; none of these TD maps call them). Open: the client's build cursor reads only the map's static pathing, so a wall a script makes is not shown red under the cursor (the server still refuses the placement). The design (a mask beside `terrainMask_t` or a typed message, a self-healing sweep, a `BZ_PROTOCOL_VERSION` bump) is in `games/warcraft-3/jass-native-coverage.md`; the protocol change waits for the owner |

Rerun a bounded check with a hidden-window client. A dialog the host must click is clicked through `com_cmdfile`,
which runs a file's lines once and deletes it ([diagnostic tools](../../diagnostic-tools.md)): write the line once
the dialog shows, with the ids `+set wc3_dialog_debug 1` logs. The game command goes as `cmd jassdialog <dialog>
<button>`; the bare `jassdialog` is unknown on the client.

```
build/bin/openwarcraft3 -data "$WC3DATA" -tft -com_fast_forward +set vid_hidden 1 +set cl_camera_edge_scroll 0 \
  +set skip_cutscene 1 +set wc3_dialog_debug 1 +set com_cmdfile "$PWD/build/td-cmd" \
  +map 'Maps/Download/compat/Element TD 3.0.w3x' +com_frame_limit 25000 > build/td.log 2>&1 &
sleep 15; echo 'cmd jassdialog 65537 65537' > build/td-cmd
```

The texts a map shows (level names, lives, defeat) are logged with a `WC3_DEBUG_TUTORIAL_FLOW=1` build and
`+set wc3_quest_debug 1` (`WC3_TUTORIAL_TEXT ... resolved="..."`).

### BattleShips

Team naval arena: two empires (players 1 and 2, usually empty or computer slots) and up to ten captains. Each captain
starts with a small ship, buys bigger ships at the shipyard and cannons at the shops, sails out and sinks enemy ships
for bounty, and wins when the team destroys the enemy's main harbour.

Maps checked, by epicwar map ID: BattleShips Allstars 2.90F (944), BattleShips PRO 1.187 (821), Battleships
Crossfire 4.31 (75653), BattleShips X v27 (4887) and Battle Ships 5.0 (919). Every one arms its ships through
Phoenix Fire (`Apxf`) aliases on items: 32 to 145 aliases per map. Crossfire lists most cannons' alias twice
(`A002,A002`) and Allstars up to four times, which makes the cannon fire that many times.

| Step | Engine features | Status |
| --- | --- | --- |
| Ships are heroes (`Hpal` based, `umvt float`) and sail deep and shallow water | `float` routing, sea collision ([naval movement](naval-movement.md)) | Covered by the naval movement tests |
| Cannons fire at enemies in range | item-owned `Apxf` instances, each on its own clock | Fixed: none fired before (`every_carried_phoenix_fire_item_fires_on_its_own_cooldown`) |
| Ships have no ordinary attack against units (`ua1g=item`) | map overrides of unit weapons | Works since the weapons fix in the table above (`map_weapon_edits_give_and_take_attacks`) |
| Ships have the hit points, mana and armor the map gives them | map edits to `uhpm`, `umpm`, `udef` on heroes | Fixed: heroes kept the stock values (`edited_hit_points_mana_and_armor_reach_heroes_and_units`) |
| Bought upgrades (speed, attack speed, life steal) take effect | held-item bonuses `AIms`, `AIsx`, `AIva` | Fixed (`boots_of_speed_take_the_strongest_copy_and_add_to_base_speed`, `gloves_of_haste_attack_speed_adds_up_and_leaves_with_the_item`, `mask_of_death_heals_by_damage_dealt_to_units_not_buildings`) |
| Spyglasses widen sight, Sobi masks regenerate mana | held-item sight (`AIsi`) and mana regeneration bonuses | Fixed (`sight_bonus_item_extends_fog_sight_while_held`, `sobi_mask_adds_fractions_of_normal_mana_regeneration_while_held`) |
| An Ankh brings a sunk ship back without the map counting a death | `AIrc`, death events | Fixed: the Ankh did nothing, then the map counted the death and made the revived ship invulnerable (`ankh_brings_the_hero_back_once_with_authored_life_and_mana`, `wc3_reincarnation.a_unit_that_comes_back_does_not_die_for_triggers`) |
| Trigger damage (splash, fire) respects attack and damage types | `UnitDamageTarget` with `attacktype`/`damagetype` | Fixed (`unit_damage_target_applies_attack_and_damage_types`) |
| The maps' ramps meet their cliffs | ramp classification of 1.29.2 | Fixed: ramp tiles named models retail never loads (`battleships_ramp_side_against_a_deeper_drop_is_an_ordinary_cliff`) |
| Icons of the maps' own items | profile fields a custom item leaves unset come from its base item | Fixed: the Spyglass (`I01W`, from `tels`) and the Ankh (`I03U`, from `ankh`) set no `iico` and showed a white inventory button (`wc3_custom_item_fields.inventory_button_uses_the_base_item_art_the_map_leaves_unset`) |

Rerun the bounded check of all five with a hidden-window client (it also catches client-side errors):

```
build/bin/openwarcraft3 -data "$WC3DATA" -tft -com_fast_forward +set vid_hidden 1 +set cl_camera_edge_scroll 0 \
  +set skip_cutscene 1 +map 'Maps/Download/battleships/944/BattleShipsAllstars2.90F.w3x' +com_frame_limit 20000
```

### Line Tower Wars

Each player has a lane. Builders build towers in it, usually from a Farm, to make a maze; players buy creeps at a shop
and send them into the next player's lane, which raises their income; every income tick pays it out. A creep that
reaches the end of a lane costs its owner a life, and the last player with lives wins. Towers are upgraded (`uupt`)
and sold, either by training a Sell unit in them or by a chat command.

Maps checked, by epicwar map ID: Line Tower Wars 7 1.1 (95, ROC), Line Tower War 25.1 (18276, TFT), Line Tower War
vGold 2 (277115, ROC) and Burbenog TD hybrid (164, TFT). Each was played with a script injected into a local copy
of `war3map.j` (`AP_Init` after `RunInitializationTriggers`, the map repacked; no map is in the repository):

- 95 and 18276: builds, upgrades, sells, lets creeps leak, and walls a lane off completely (the anti-wall row).
- 277115, to its end: Player 1 buys Footmen at its shrine (`Shrine_1`; the map adds two copies and puts all three
  into the next lane) until Player 2's 25 lives (`udg_Vie`) are gone, after 51 seconds. The map has no victory call:
  it removes the loser's units and leaderboard row, and the last player with lives has won.
- 164 is a co-operative tower defense with shared lives, not a lane game: the script kills each wave as it spawns,
  and the 41 levels of Normal (no vote) end in the map's victory ("Congratulations on beating the normal version",
  a 100-second timer, then `CustomVictoryBJ` for each playing player).
- 95 over LAN with two humans (`tools/lan_pair.py --guest native --keep --map <map>`, both buying by script).

| Step | Engine features | Status |
| --- | --- | --- |
| Builders build towers in the lane | build orders, Farm-based towers | Works (95, 18276) |
| Towers fire, and creeps walk the maze without attacking it | map edits to the weapons table (`uaen`, `ua1g`, `ua1b`, ...), routing around buildings | Fixed: no tower fired, and creeps whose attack the map turns off broke the maze (`map_weapon_edits_give_and_take_attacks`) |
| Creeps spawn on the income timer and income pays out | periodic timers, player state | Works (95) |
| Creeps reach the next lane | enter-region events, `SetUnitPosition` | Works (95) |
| Players send creeps from the shop | shop purchase (`G_ShopPurchaseUnit`) | Works through the command button (95) and, since PR 129, by script: `IssueImmediateOrderById(shop, 'hfoo')` on the player's own shop, `IssueNeutralImmediateOrderById` on a neutral one. None of the four maps buys by script. 95's Footman is out of stock for its first 80 seconds (`usst`) |
| A wall closes a lane | idle acquisition of structures, `EVENT_PLAYER_UNIT_ATTACKED` | Works (95, 18276): the tower is neither refused nor sold back, and the creeps stop at the wall. Player 11's invulnerable Kobold Taskmaster ("Anti cheating system" in 95, "Referee" in 18276; 998 or 10000 damage, splash on structures) walks the lanes on move orders (95's `Send To Next`, 18276's 10-second `tunnelier` loop), stops at the wall, acquires a tower or a stuck creep and breaks the wall with its splash; 95's `anti wall` trigger orders it on two seconds after each attack (`idle_referee_breaks_a_tower_and_raises_the_attacked_event`) |
| Two players over LAN | LAN lobby, map download, snapshots | Works (95): each player sees the other's creeps in its lane, the same income and lives on the leaderboard, and "You stole a life from" / "stole a life from you" |
| A leak costs a life, and the last player wins | death and enter-region events, `RemovePlayer`, victory | Works (95: "stole a life", lives 3 to 0, the player removed, "won the game!") |
| Spawn and region triggers check `UNIT_TYPE_SAPPER` (95) | `IsUnitType` classification | Works since the Footmen Frenzy fix in the table above |
| Towers upgrade | `uupt` upgrades, `EVENT_PLAYER_UNIT_UPGRADE_FINISH` (164 has 52 such triggers) | Works (95: Farm tower to h004, 30 gold, at once; 18276) |
| Towers sell for their point value | `EVENT_PLAYER_UNIT_TRAIN_FINISH`, `GetUnitPointValue` | Fixed: the tower stayed (`train_finish_names_the_trainer`) |
| Items (164's shops) | item abilities | Orbs, stat rings, claws, Crown of Kings, Wand of Negation, mines, Gem of True Seeing and spell immunity have registry rows. Boots of Speed (`AIms`) and Gloves of Haste (`AIsx`, code `AIas`) work since PR 95, Sobi Mask (`AIrm`) since PR 105 and Ankh of Reincarnation (`AIrc`) since PR 99 |

None of the four maps deals triggered damage (`UnitDamageTarget`) or reads terrain pathability by script.

No gap is open for these four maps. The anti-wall test needs no wall: the harness does not stamp a building's
pathing texture into the pathing map (`t_pathfinding.c` sets one by hand), so it starts from the referee standing at
the tower, where the blocked move leaves it.

Rerun a bounded check of one map (the others are under the same folder):

```
build/bin/openwarcraft3 -data "$WC3DATA" -tft -com_fast_forward +set vid_hidden 1 +set cl_camera_edge_scroll 0 \
  +map 'Maps/Download/linetowerwars/18276/Linetowerwar25.1NEW-k.w3x' +com_frame_limit 3000
```

### Hero siege

X Hero Siege 3.12, 3.28, 3.45, 10.0.2 and F-Day v20.83: the steps from hero pick to the last boss, the castle's
damage trace, 3.12's chain to victory, each version's status and how to drive a run are on
[Hero Siege Maps](hero-siege.md).

### Footmen Frenzy

Checked 2026-12-05 in TFT with lobby runs of 12 slots (player 0 human, the rest Normal computers), 6000 frames with
`-com_fast_forward` and 1800-4200 frames in real time for pictures.

| Map | Version | epicwar | Players, AI |
| --- | --- | --- | --- |
| Footmen Frenzy | 9.0 AI | 15434 | 4 teams of 3; World Editor AI script (`StartMeleeAI`) per computer |
| Footman Frenzy | v5.0 AI | 6171 | 4 teams of 3; World Editor AI script per computer |
| Footmen Frenzy | 5.4 unprot | 189580 | 4 teams of 3; no AI: computers stay home, as on retail |
| Ultimate Footmen Frenzy | | 35021 | 4 teams of 3; no AI |
| UltiFootsSE | .66b | 115276 | up to 10; no AI; the host picks the team setup in a dialog |
| Footmen vs Grunts | v4.35 | 295 | 2 teams; no AI, players buy and send units |
| Footman War | 4.9 (ROC `.w3m`) | 136 | 8 players; melee AI scripts started by the map |

The core loop: each player gets a barracks (placed, or created for every player of `GetPlayersAll()`) that is the
player's town hall; periodic triggers spawn footmen at it and "Units Move to Rally Point" orders each new unit to
attack-move to the rally of its owner's `TOWNHALL` units. Heroes are bought at Neutral Passive taverns, upgrades are
researched at the barracks (the AI versions also grant them with `SetPlayerTechResearched`), items come from shops.
A player whose barracks dies is removed from `GetPlayersAll()`; a periodic trigger declares the last team standing
the winner with `CustomVictoryBJ`.

| Step | Status |
| --- | --- |
| Periodic spawns | Work on every map. |
| Rally and attack-move | Fixed: `IsUnitType` ignored the `townhall` classification, so nothing moved ([#77](https://github.com/saschb2b/open-work-work/pull/77)). The Barracks' rally point itself comes from its revive flag: 9.0's `hbar`, `h00B`, `h00G` and `h00O` train nothing (`utra=''`) and list no Rally (`uabi='Adts,ACnr,ACav'`), but are `urev=1`, and a building that revives Heroes has a rally point ([rally points](rally-points.md#contract)). Until that edit was read ([#297](https://github.com/saschb2b/open-work-work/pull/297)) a right-click with the Barracks selected did nothing and the footmen stood still. The trigger moves a unit only once the player has set a rally (`GetUnitRallyUnit(hall) != hall`), then orders `attack` to `GetUnitRallyPoint` and `smart` to `GetUnitRallyUnit`, which is null for a point rally and leaves the attack-move be. Tests: `wc3_map_rally_building.*`. |
| Barracks per player, hero taverns | Fixed: `GetPlayersAll()` held the neutrals and empty slots, so 5.4 built them spawning barracks and 9.0's leave check killed the taverns every five seconds ([#85](https://github.com/saschb2b/open-work-work/pull/85)). |
| Computer players | Fixed: towns were gold drop-offs, so the FF AIs found no enemy base and never attacked (#77). After it, 9.0 AI's armies meet in the centre, heroes revive, upgrades are researched. |
| Footman War 4.9's computers | Stay home, as on retail. The map starts the stock melee AI (`MeleeStartingAI`) but gives no town hall and 100 lumber. `common.ai`'s `OneBuildLoop` deducts each build entry's cost in order and stops at the first it cannot pay; the race scripts list a town hall (385 gold, 205 lumber) first, so the hero behind it is never trained, and `attack_sequence` waits for a hero (and two footmen, grunts or archers) before its first attack. The map's spawned units (`hhes`) are not in `SetMeleeGroup`'s types either. |
| Leaderboard and multiboard | UltiFootsSE's kill multiboard fills in after the fix above. Ultimate Footmen Frenzy's leaderboard (`LeaderboardSetPlayerItemValueBJ` on kills) was not watched. |
| Item shops | Items are sold and carried. The stock item abilities Gloves of Haste (`AIas`), Boots of Speed (`AIms`), Mask of Death (`AIva`) and permanent damage (`AIaa`) are still TODO; compat-herosiege owns them. |
| Combat | Depended on map overrides of `UnitWeapons` (#80, now on dev); not rechecked against retail damage numbers since. Scripted damage: `UnitDamageTarget` applies its attack and damage types against armor ([#103](https://github.com/saschb2b/open-work-work/pull/103)); `UnitDamagePoint`, which Ultimate Footmen Frenzy's ultimate (`A08B`) calls, is registered ([#115](https://github.com/saschb2b/open-work-work/pull/115)). |
| Crowded spawns | When a periodic spawn finds no free spot (Footmen Frenzy 5.4 with idle computers: 3474 units in 6000 frames), 1.29.2 creates the unit overlapping at the requested point without a report (`CreateUnit` `0x6be040`); the engine does the same and logs only the first per map. |
| End of game, 9.0 AI | Fixed: `GetPlayerSlotState` said LEFT for a winner, so the map's leave check dropped the winners from `GetPlayersAll()` and the next check gave every team, the defeated one too, "Victory!" ([#119](https://github.com/saschb2b/open-work-work/pull/119)). The defeat text reaches every player. With computers on every slot no team can win, on retail too: the map's Upgrade trigger takes every computer barracks to a final tier (`h00L`-`h00O`, 10000 life) within minutes, and its defeat trigger lists only the twelve lower tiers. A computer team wins only against human players. |
| End of game, 5.4 | Works: killing a barracks shows "has been defeated!" to everyone and the stock "Defeat!" dialog (`CustomDefeatBJ`) to its owner; the last team gets `CustomVictoryBJ`. |
| End of game, UltiFootsSE | Works with two humans over LAN on Windows (2026-12-06, `tools/lan_pair.py --map ... --keep`): only human players (`MAP_CONTROL_USER`) get a barracks (`h00V`). The host's Team Setup dialog (Free For All, 2 vs, 3 vs, 4 vs, Top vs Bottom) works by click. When a barracks falls its owner sees the whole map and gets no dialog, and both players get "Game Victory in 60 seconds!"; after it the winner gets the stock victory dialog ("Sieg!", with `GAMEOVER_QUIT_MISSION`, "Kampagne beenden" in German data). The same trigger shows "*name* has been defeated!" first; the game messages stack since 2026-12-06, so both lines show, the defeat line above, and fade out as on retail ([game messages](quest-and-message-log-ui.md#game-messages)). |

Where a crowded wave lands follows 1.29.2's free-spot search, which `CreateUnit` and `SetUnitPosition` share
(`G_FindUnitUnstuckPosition`; tests in `t_createunit_ring.c`):

- A free requested point is kept exactly.
- Otherwise up to 31 rings of 32-unit pathing cells (992 units) around the point's cell, counted from the map's
  minimum corner, are walked from each ring's south-west corner east, north, west and south; the first free cell
  takes the unit on its center.
- With no free cell the unit is created overlapping at the requested point.
- Units are kept apart by their squares of pathing cells, and a unit of collision 0 holds its own cell
  ([where CreateUnit puts a unit next to units](unit-placement-cells.md)).

The retail path: `CreateUnit` `0x48ee00` → `0x687ca0`, and `SetUnitPosition` `0x4aba00` → unit vtable `0x180`
(`0x66bef0` → `0x6bdf50`), both reach unit vtable `0xdc` (`0x66c240`) → `0x6be040` → `0x7fce70` (32 tries, the point
first) → `0x8bf620`. That one picks scanner `0x8c06e0` through mode 2 of its jump table `0x8bf88c`; the other three
scanners (`0x8c01c0`, `0x8c0520`, `0x8c0370`) belong to other modes, which this path does not use; whether the four
other callers of `0x7fce70` (item drops, summons and the like) pass another mode is not read. Cell centers come from the unit's
vtable `0xac` (`0x66e120`), which returns 1 for ordinary units. The engine walked a 64-unit Warsmash spiral of 300
points (about 544 units) before.

Rerun (the scripts live in `build/`, outside the repository; the lobby is a cfg run with `+exec` because the
command line holds too few arguments):

```
lobby_start_local "Maps/Download/footmenfrenzy/15434/<map>.w3x"
lobby_config 0 12 "ff"
lobby_slot 0 1 0 1 1 0 0 1 100 "Me"
lobby_slot 1 1 1 2 2 0 1 1 100 "Computer"    # ... one line per slot: visible map_player type race team color difficulty handicap
map "Maps/Download/footmenfrenzy/15434/<map>.w3x"
```

`build/bin/openwarcraft3 -data <WC3> -tft -com_fast_forward +set vid_hidden 1 +set cl_camera_edge_scroll 0 +exec
<that>.cfg +com_frame_limit 6000`, then compare the `WC3 pool peak movement=` lines and the screenshot.

To reach the end of a game, add `+set sv_cheats 1 +set com_cmdfile <file>` and write console commands into that file while it runs: `units hbar` lists the barracks with their entity numbers, `select <n>` then `kill` destroys your own, and `screenshot` captures the dialog. Checked 2026-12-06 with player 0 against one computer (FF 9.0, 5.4, UltiFootsSE) and with computers on all eleven other slots (FF 9.0, sampled every 240 s).

Two humans: `tools/lan_pair.py --guest native --map <map> --keep` leaves the host and the guest running, each reading
`build/lan/<time>/<Host|Guest1>/cmd`. Write a file only after the game deleted the last one. `set sv_cheats 1` goes
to the host (the server reads it live); `units` sent by either player prints its `UNIT` lines into the host's
`log.txt`, since the server answers; `click_at <x> <y>` presses a map's dialog button in window pixels, e.g.
`click_at 640 292` for UltiFootsSE's "Free For All" at 1280x720; `log` opens the message log; screenshots land in
`<instance>/screenshots/`. Stop only that run's processes, by the run folder in their command line.
