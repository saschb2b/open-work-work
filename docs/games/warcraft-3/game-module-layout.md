# Game module layout

How the sources of `games/warcraft-3/game/` are split into domain folders. Each domain folder holds one area of the
game, so a parity fix touches one folder and a reader finds the code by its subject instead of by file prefix. The
move is gradual: the pull requests that change a file move it on the way, and `make lint` (`game-layout`) stops a new
source being added at the top level and catches a file moved into the wrong folder.

## Domains

Folders that existed before the split stay as they are: `skills/` (one ability per `s_*.c`, see
[ability ownership](ability-implementation.md#ability-owned-orders-and-persistent-behavior)), `hud/` (the
game-authored HUD), `api/` (JASS natives by subject), `sc2api/` (the SC2API agent interface), `generated/` and
`tests/`.

The table is the map the `game-layout` lint check reads: each row names a folder and every source that belongs in
it. A source listed here is either still at the top level or already in its folder.

| Folder | Owns | Sources |
|---|---|---|
| `core/` | The frame loop, entity lifecycle and shared machinery: spawning, physics, pools, timers, data tables, the test-map switches | `g_main.c`, `g_spawn.c`, `g_utils.c`, `g_phys.c`, `g_pool.c`, `g_timer.c`, `g_hashtable.c`, `g_perf.c`, `g_game_speed.c`, `g_direct_random.c`, `g_world.c`, `g_metadata.c`, `g_model.c`, `g_preload.c`, `g_test_map.c`, `g_pause.c`, `g_views.c` |
| `units/` | Units, structures and items: their behaviour, orders, food, stock, selection and presentation effects | `m_unit.c`, `m_facing.c`, `g_monster.c`, `g_ai.c`, `g_building.c`, `g_create_structure.c`, `g_food.c`, `g_formation.c`, `g_orders.c`, `g_cancel_order.c`, `g_item_map.c`, `g_item_order.c`, `g_items.c`, `g_stock.c`, `g_buff_map.c`, `g_buff_side.c`, `g_ability_map.c`, `g_upgrade_map.c`, `g_select_rules.c`, `g_indicator.c`, `g_teamcolor.c`, `g_effects.c` |
| `ai/` | Computer players: production, building sites, expansion, attack captains, Hero items | `g_bot.c`, `g_bot_captain.c`, `g_bot_expansion_site.c`, `g_bot_home.c`, `g_bot_item_rules.c`, `g_bot_site.c` |
| `world/` | The map itself: fog of war, blight, destructables, doodads, pathing, weather, water, the minimap | `g_fow.c`, `g_blight.c`, `g_destructable.c`, `g_doodad.c`, `g_doodad_map.c`, `m_tree.c`, `g_pathing.c`, `g_environment_fog.c`, `g_weather.c`, `g_water_color.c`, `g_minimap.c`, `g_minimap_bounds.c`, `g_minimap_markers.c` |
| `script/` | Objects a map script makes and the events it listens for: triggers' events, game cache, dialogs, frames, boards | `g_events.c`, `g_gamecache.c`, `g_dialog.c`, `g_jass_frame.c`, `g_leaderboard.c`, `g_multiboard.c`, `g_board_layout.c`, `g_map_skin_text.c`, `g_arrow_keys.c` |
| `audio/` | Sounds, music and their durations | `g_sound.c`, `g_music.c`, `g_audio_duration.c`, `g_ability_sound.c` |
| `player/` | What a player sends: client commands, chat, cheats, hotkeys, shortcuts, Quick Cast | `g_commands.c`, `g_chat.c`, `g_chat_cheats.c`, `g_cmd_status.c`, `g_custom_keys.c`, `g_shortcuts.c`, `g_quick_cast.c` |
| `session/` | The game as a whole: lobby options, observers, tournaments, campaign progress, score, saves | `g_game_options.c`, `g_observers.c`, `g_tournament.c`, `g_director.c`, `g_campaign_progress.c`, `g_custom_campaign.c`, `g_score.c`, `g_score_replay.c`, `g_player_quit.c`, `g_save.c`, `save_bytes.c`, `g_autosave.c`, `g_mp_save.c`, `g_hero_saveload_audit.c` |

A new domain is a new row and a new folder in the same pull request. A source that fits two rows goes where most
of its callers are.

## Moving a source

A pull request that changes a top-level source listed above moves it into its folder first:

1. `mkdir -p games/warcraft-3/game/<folder>` (the first move into a folder makes it), then
   `git mv games/warcraft-3/game/<file>.c games/warcraft-3/game/<folder>/`, in a commit of its own that changes
   nothing else, so git and reviewers see a pure rename and open pull requests that edit the file merge across it.
2. Fix the paths that named the file: docs (`make lint`, doc-paths, lists them) and the baselines
   (`make lint-update` renames its entries in `file-size.txt` and `function-size.txt`).
3. Then make the change the pull request is for, in its own commits.

A moved source needs no include changes: the build finds every `.c` under `game/` by wildcard, and the module's
include paths (`-Igames/warcraft-3/game`, `-Igames/warcraft-3`) resolve `"g_local.h"`, `"skills/s_skills.h"` and
`"jass/jass.h"` from any depth. Headers stay at the top level for now; `g_local.h` is included as `../g_local.h` by
the tests. Run `make -j check-standalone` after a move ([checks](../../checks.md)).

Never move a file only to move it: the move rides on a change that touches the file, so each pull request moves at
most the few files it edits and open pull requests seldom meet a moved file.

## New code

- A new source goes into its domain folder, never the top level; `make lint` fails on a new top-level `.c`.
- A new declaration for one domain goes into a header in that folder (`units/<topic>.h`, included as
  `"units/<topic>.h"`), not into `g_local.h`. `g_local.h` keeps what every domain shares: `edict_t`, the level and
  game state, and the module's entry points.
- The hubs grow no further. `g_local.h`, `m_unit.c`, `g_main.c`, `g_commands.c`, `g_save.c`, `g_bot.c`,
  `g_metadata.c`, `g_building.c` and `g_fow.c` each hold several subjects. New behaviour goes into a new source in
  its domain folder beside the hub. When a change touches a self-contained part of a hub (a group of functions with
  one subject), it may move that part into a new source in the domain folder, again as a commit that only moves.

## Tests

`games/warcraft-3/game/tests/` stays one flat folder: every test file is one topic (`t_<topic>.c`) and is found by
wildcard. Splitting it by domain is a later step, once the sources are in their folders.
