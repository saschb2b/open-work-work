# Live AI bridge

Part of the [map editor](../editor.md), building on [scripted control](scripted-control.md).

The editor exposes a live, local request/reply mailbox and high-level map-building commands so a mapmaker and an AI
assistant can inspect and edit the same open map together in real time. Every mutation flows through the document's
normal undo history (`Ed_Push`), rebuilds `war3map.wpm` pathing and `war3map.shd` shadows, and updates the live 3D
viewport immediately, so the user can watch edits happen and undo any AI step with Ctrl+Z.

## The mailbox (`ed_bridge`)

`client/cl_editor_bridge.c` runs an atomic file-based mailbox with no network ports and no external dependencies:

- **Activation:** controlled by the `ed_bridge` cvar (`auto`, a directory path, or `off`/`0`). Interactive desktop
  runs (visible window, no `com_frame_limit`, no `com_cmdfile`) default to `auto`, which resolves to
  `<user_dir>/editor-bridge` (`FS_UserPath`). Headless runs and tests keep the bridge off unless they explicitly set
  `ed_bridge`.
- **Discovery:** on start the editor writes `session.json` (`{"pid":N,"api":9,"dir":"...","cwd":"..."}`) and
  removes it on clean exit. `cwd` is the editor's working folder: `screenshot` writes `screenshots/shotNNNN.jpg`
  relative to it (`renderer/r_main.c`), wherever the launcher stood, so `--shot` looks there and nowhere else
  (`editor_bridge_cwd.*`, `games/warcraft-3/tests/test_editor_bridge_cwd.c`). Before, the tools looked in the user
  folder and never found a picture.
- **Request:** the client writes `request.cmd.tmp` with an optional first line `// id:<token>` followed by one or more
  editor commands, then atomically renames it to `request.cmd`.
- **Response:** the editor consumes `request.cmd`, runs all commands (including multi-frame commands such as
  `ed_camera`, `ed_stroke`, `ed_click`, `wait` and `screenshot`) until the command buffer, scripted input queue and
  pending screenshot are idle, then atomically writes `response.json`:

```json
{"id":"req-1","ok":true,"lines":["info map=\"Maps\\MyMap.w3x\" ..."]}
```

If any command emits an `error:` line, `ok` is `false`. The editor learns where each request begins and ends
(`editorExport_t.BridgeBegin`, `BridgeEnd`) and shows it as a card in its [Agent panel](agent-panel.md), with
"AI working..." in the status bar while it runs.

**One editor per folder.** An editor started on a folder whose `session.json` names another running process
(`Sys_ProcessAlive`, `common/sys_parent.c`) leaves it to that one, logs `ai bridge at DIR is served by editor pid N`
and takes no requests; give it another `ed_bridge` to drive both. Two editors on one folder both read its one
`request.cmd`, so a request ran in whichever came first, and the first to quit removed the session the other still
served. A `session.json` of an ended process (a crash) is taken over. Checked by
`editor_bridge_owner.a_live_editors_folder_is_left_to_it_and_a_leftover_session_is_taken`
(`games/warcraft-3/tests/test_editor_bridge_owner.c`).

## High-level AI commands

All commands log to `stderr` (`editor: ...`) and emit structured lines to `editorImport_t.Reply` (`EDITOR_API_VERSION`
9).

| Command | Arguments | What it does |
|---|---|---|
| `ed_info` | | Map path, disk path, dirty flag, tileset, tile dimensions, world bounds, tile/cliff palettes, players, object counts and undo history |
| `ed_list` | `<units\|doodads\|regions\|cameras> [offset] [limit]` | Lists placed records with index, id/name, position/rect and key properties (default limit 100, cap 500) |
| `ed_terrain_query` | `<x0> <y0> <x1> <y1> [step]` | Samples terrain vertices (world coordinates, raw height, world Z, cliff layer, ground tile, cliff type, water/blight/ramp/boundary flags), capped at 256 samples |
| `ed_terrain` | `<circle cx cy r \| rect x0 y0 x1 y1> <op> [arg...]` | One undoable `CMD_TERRAIN` edit: `tile <4cc\|slot>`, `blight`, `unblight`, `boundary`, `unboundary`, `height <z>`, `raise <dz>`, `lower <dz>`, `smooth`, `cliff <0..15> [cliff4cc]`, `clifftype <cliff4cc\|slot>`, `water <shallow\|deep\|dry> [cliff4cc]`, `ramp`, `pond\|sea [depth] [bed tile]` ([ponds and seas](ai-ponds.md)). Lifts standing objects and rebuilds `wpm` and `shd` |
| `ed_spawn` | `<id4cc> <player\|hostile\|passive> <x> <y> [facing]` | Places a unit, building, hero, item or start location as one undoable edit. `hostile` and `passive` are Neutral Hostile and Neutral Passive, which a map numbers 12 and 15, or 24 and 27 once 1.29's World Editor saved it or its `war3map.w3i` is format 28 (`W3_NeutralSlot`); a bare `15` on a 1.29 map is no player |
| `ed_doodad` | `<id4cc> <x> <y> [facing] [scale] [variation]` | Places a doodad or destructable as one undoable edit |
| `ed_scatter` | `<id4cc[,id4cc...]> <circle cx cy r \| rect x0 y0 x1 y1> <count> [spacing] [seed]` | Strews doodads over a shape where the ground takes them, as one edit ([scattering doodads](ai-scatter.md)) |
| `ed_region` | `<name> <minx> <miny> <maxx> <maxy>` | Creates a named region snapped to the 32-unit grid as one undoable edit |
| `ed_cam_add` | `<name> <x> <y> [dist] [aoa] [rot]` | Creates a named camera as one undoable edit |
| `ed_move_obj` | `<units\|doodads\|regions\|cameras> <index\|#N> <x> <y>` | Moves a placed object, region or camera as one undoable edit; `#N` is its creation number ([working beside the user](ai-changes.md)) |
| `ed_delete_obj` | `<units\|doodads\|regions\|cameras> <index\|#N>` | Deletes a placed object, region or camera as one undoable edit |
| `ed_unit_prop` | `<index\|#N> <owner\|hp\|mp\|gold\|level\|str\|agi\|int\|facing> <val>` | Modifies a placed unit's property as one undoable `CMD_MODIFY` edit; `owner` takes `hostile` and `passive` as `ed_spawn` does |
| `ed_player` | `<number> <user\|computer\|neutral\|rescuable\|none> [race] [name]` | Turns a player slot on or off and sets its controller, race and name, with a start location for a new player ([players and map texts](ai-players.md)) |
| `ed_mapinfo` | `[<name\|author\|desc\|players> <text>]` | Sets or lists Map Properties' name, author, description and suggested players |
| `ed_atmosphere` | `[fog <off\|style zstart zend density r g b>\|weather <id\|off>\|light <letter\|off>\|sound <type\|off>\|water <r g b [a]\|off>]` | Map Properties' fog, weather, light and sound environments and water tint, one undoable edit each ([atmosphere](ai-atmosphere.md)) |
| `ed_bounds` | `[margins <left> <right> <bottom> <top>]` | Replies the map size, the camera margins in tiles, the playable area and the camera bounds, or sets the four margins as Map Properties' Size page does with Modify Camera Bounds, one undoable edit in which the terrain's map edge and pathing follow; refuses a negative margin, bounds with no room and a map that cannot be resized ([camera bounds](ai-bounds.md)) |
| `ed_tileset` | `[add\|remove <tile4cc>]` | Lists the base tileset, custom flag, ground tiles and cliff types, or adds or removes one ground tile of any tileset as Modify Tileset does (16 at most, no cliff tile), one undoable edit; `ed_terrain` paints only listed tiles ([tile list](ai-tileset.md)) |
| `ed_obj_list` | `<kind> [custom\|all] [filter]` | Lists Object Editor entries (`unit`, `item`, `dest`, `doodad`, `ability`, `buff`, `upgrade`) |
| `ed_obj_new` | `<kind> <base4cc> <name> [id4cc]` | Creates a custom Object Editor entry via `Ed_ObjNew` and replies with its assigned 4CC id |
| `ed_obj_get` | `<kind> <id4cc> <field4cc\|name> [level]` | Reads one Object Editor field value and modified flag |
| `ed_obj_set` | `<kind> <id4cc> <field4cc\|name> <val> [level] [unbounded]` | Sets one Object Editor field as one undoable `CMD_OBJECTS` edit |
| `ed_obj_reset` | `<kind> <id4cc> <field4cc\|name> [level]` | Resets one Object Editor field to its default |
| `ed_obj_delete` | `<kind> <id4cc>` | Deletes a custom Object Editor entry as the Object Editor's Delete does, one undoable `CMD_OBJECTS` edit; refuses a standard one ([deleting custom objects](ai-obj-delete.md)) |
| `ed_trig_list` | | Lists trigger categories, triggers and global variables |
| `ed_trig_new` | `<name> [cat_idx] [custom:0\|1]` | Creates a trigger (or custom-text trigger) as one undoable `CMD_TRIGGERS` edit |
| `ed_trig_code` | `<trig_idx> <jass_file>` | Replaces a trigger's custom JASS code from disk as one undoable `CMD_TRIGGERS` edit |
| `ed_trig_set` | `<trig_idx> <enabled\|initially> <0\|1>` | Turns a trigger's Enabled or Initially On off or on as one undoable edit ([triggers](ai-triggers.md)) |
| `ed_trig_delete` | `<trig_idx>` | Deletes a trigger as one undoable edit ([triggers](ai-triggers.md)) |
| `ed_trig_var` | `<name> <type> [array_size] [value]` | Makes or changes the global `udg_<name>` as one undoable edit ([variables](ai-trigger-vars.md)) |
| `ed_trig_header` | `<jass_file>` | Sets the map's custom script code, functions every trigger can call, as one undoable edit ([variables](ai-trigger-vars.md)) |
| `ed_validate` | | Writes `war3map.j` from changed triggers, as a save does, then runs `jass_check` on it and returns pass or the first error line and message |
| `ed_undo`, `ed_redo` | `[count]`, `ed_undo` also `[force]` | Steps the undo or redo history; `ed_undo` from the bridge stops at an edit the user made unless its last word is `force` ([the Agent panel](agent-panel.md#who-made-an-edit)) |
| `ed_begin`, `ed_end` | `ed_begin ["label"]` | The edits between them one step of the undo history, named by the label; the CLI and MCP wrap every request in them ([one undo step per request](ai-batch.md)); a batch the request leaves open ends with the request |
| `ed_context` | | The user's selection by creation number and the view's middle, or what the user pinned ([pointing the AI at things](agent-panel.md#pointing-the-ai-at-things)) |
| `ed_changes` | `[since]` | What the user and the AI changed after a revision, records named by creation number ([working beside the user](ai-changes.md)) |
| `ed_expect` | `<rev>` | The rest of the request runs only while the map is at `rev` ([working beside the user](ai-changes.md)) |
| `ed_newmap` | `<w> <h> <tileset> [layer] [none\|shallow\|deep]` | Creates and opens a new map programmatically |
| `ed_open`, `ed_save`, `ed_saveas` | `[path]` | Opens a map, saves in place, or saves to a user map path under `Maps\` |

## CLI and MCP tools

- **CLI:** `tools/oww.py editor [--launch] [--map MAP] [--shot] CMD ...` drives a live editor window (or launches one
  first) through `tools/oww_editor.py`.
- **MCP:** `tools/oww_mcp.py` exposes `editor_launch` and `editor_run` (with optional inline `screenshot: true`) so
  MCP-capable AI clients can inspect, sculpt, populate and visually verify maps in the user's open editor window.
  `intent` (MCP) or `--intent` (CLI) says in a few words what a call does; it names the call's undo step and its card
  in the [Agent panel](agent-panel.md).

```bash
# Connect to your already-open editor window and inspect the map:
python3 tools/oww.py editor ed_info "ed_list units"

# Sculpt a raised grassy hill and place a Footman in one request:
python3 tools/oww.py editor \
  "ed_terrain circle 0 0 384 raise 128" \
  "ed_spawn hfoo 0 0 0 270" --shot
```

## Code and checks

| File | Role |
|---|---|
| `client/cl_editor_bridge.c` | Game-neutral atomic mailbox (`session.json`, `request.cmd` -> `response.json`), `ed_bridge` cvar |
| `client/editor.h`, `client/cl_editor.c` | `EDITOR_API_VERSION` 9 (`Reply`, `BridgeBusy`, `ClearText`; `BridgeBegin`, `BridgeEnd`), per-frame bridge poll and flush |
| `games/warcraft-3/editor/ed_ai.h`, `ed_ai.c` | Map inspection, placement/edit, region/camera and lifecycle commands |
| `games/warcraft-3/editor/ed_ai_terrain.c` | `ed_terrain_query`, `ed_terrain` (circle/rect sculpting and painting), `ed_newmap` |
| `games/warcraft-3/editor/ed_ai_obj.c` | Object Editor (`ed_obj_*`), Trigger Editor (`ed_trig_*`) and `ed_validate` commands |
| `tools/oww_editor.py`, `tools/oww.py`, `tools/oww_mcp.py` | Cross-platform Python client, `oww.py editor` subcommand and MCP tools |

- **Checks:** `editor_ai.bridge_and_commands_build_and_save_maps_in_both_editions` (`games/warcraft-3/tests/test_editor_ai.c`,
  run via `make test-commands`) drives the real `CL_EditorRun` loop and mailbox in both Reign of Chaos and The Frozen
  Throne; `tests/test_oww_editor.py` checks session discovery, atomic round-trips and the MCP tool handlers.
- **Water over water.** `ed_terrain ... water` lowers the ground one layer (shallow) or two (deep) under a surface
  at the layer of the shape's centre; a centre already under water counts from its surface's layer
  (`Ed_AIBase`), so a river painted as overlapping circles keeps one depth and one surface. Each circle took the
  layer of a centre the circle before had lowered and dug a layer deeper under a surface a layer lower, below its
  banks' ground. Checked by `editor_ai_water.water_painted_over_water_keeps_its_depth_and_surface`
  (`games/warcraft-3/tests/test_editor_ai_water.c`). The Terrain palette's water brushes still take the layer pressed
  on (a TODO in `ed_terrain.c`: World Editor 1.29.2 is not compared there).
- **Cliff type alone.** `cliff <layer> [cliff4cc]` sets the type only together with one layer for the whole shape,
  so it flattens ground of mixed layers. `clifftype` sets only each vertex's cliff type (`Ed_SetCliffType`) and keeps
  its layer, height, water and flags: Replace Cliff Type (Advanced menu) over a shape instead of the whole map, and
  for every type in it. `ed_terrain rect -2048 -2048 2048 2048 clifftype CYdi` turns a Cityscape map's square city
  cliffs (`CYsq`) into dirt cliffs. A cliff the map's tileset does not list is an error that changes nothing; add it
  to the tileset first (Modify Tileset). Checked by
  `editor_ai_clifftype.clifftype_changes_only_the_cliff_type_of_the_shapes_vertices`
  (`games/warcraft-3/tests/test_editor_ai_clifftype.c`).
- **An unknown cliff type is refused.** The optional `[cliff4cc]` of `cliff` and `water` is refused the same way
  (`Ed_AICliff`): no edit and no undo entry, where both ran on with each vertex's old type and replied success.
  Checked by `editor_ai_cliff_unknown.cliff_and_water_refuse_a_cliff_type_the_tileset_lacks`
  (`games/warcraft-3/tests/test_editor_ai_cliff_unknown.c`).
