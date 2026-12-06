# JASS Local Player and Per-Player Values

Retail Warcraft III runs the map script on every machine, each with its own answer to `GetLocalPlayer()`. Open Work
Work runs one authoritative script on the server. This page describes how the JASS VM (`games/warcraft-3/jass/jdo.c`)
makes a single run behave like every machine's run where the script asks who the local player is.

## Contract

- `currentplayer` (`jdo.c`, declared in `jstate.h`) names the player whose context runs. `NULL` is the shared
  context: every machine runs this code. Natives that present to one machine (camera, UI, sound, text, multiboard and
  leaderboard visibility) route on it: one client in a player's context, every client in the shared one.
- `GetLocalPlayer()` (`api_player.h`) answers `currentplayer` in a player's context. In the shared context it returns
  a **per-player value**: one lane per player number (`BZ_JASS_LANES` = `MAX_PLAYERS`, 28), lane k holding player k
  (`jass_pushlocalplayer`).
- A per-player value is a `jassVar_t` with `lanes` set (an owned array of `BZ_JASS_LANES` values) and `value` NULL.
  Shared values have no lanes; the only cost for them is a pointer test in `jass_copy`, `jass_pushvalue`,
  `jass_setnull` and the native-call argument scan.
- Lanes collapse back to one shared value whenever every lane holds the same value (`jass_collapse`), so
  `GetLocalPlayer() == p` with a per-player `p` stored from `GetLocalPlayer()` is plainly `true`.
- A lane runs only for one of the map's players. The host's `GetPlayerByNumber` is `G_GetLanePlayer`, NULL for a
  number the map has no player for (a classic map's engine players 12-23; [player slots](reforged-maps.md#player-slots)).
  Such a lane runs no per-player code (`jass_enterlane`), holds null, and agrees with every value in `jass_collapse`
  and `jass_truthmask`. Without it a classic map's script saw ids 16-23 and a second 12-15 beside its neutrals
  (`wc3_custom_maps.local_player_lanes_are_the_maps_players`).

| Construct | Shared context | A player's context |
| --- | --- | --- |
| Read a variable | lanes are copied | the player's lane (`jass_pushvalue`) |
| `set` a global, or a local of a function entered in the shared context | stores lanes as they are | writes only the player's lane (`jass_assign`) |
| `set` a local of a function called in the player's context (`env.lane_frame`) | - | plain write |
| Native or operator with a per-player argument | runs once per player in that player's context, result per player (`jass_callperplayer`) | arguments are already resolved |
| Script function with a per-player argument | runs once; the argument becomes a per-player local | - |
| `players[GetPlayerId(GetLocalPlayer())]` | each player reads its own element (`jass_evalperplayer`) | - |
| `set seen[GetPlayerId(GetLocalPlayer())] = true` | the statement runs per player, each writing its own element's lane | - |
| `and` / `or` | combine per player; the right operand runs once if any player still needs it | - |
| `if` / `elseif` / `else` with a per-player condition | the chain runs per player in that player's context; each player takes its own branch (`jass_runperplayerif`) | plain `if` |
| `exitwhen` with a per-player condition | exits when any player's condition is true; logged once | plain |

The old special case (statically spotting `GetLocalPlayer` inside an `if` condition or a `call` statement and
rerunning that statement per player) is gone; both forms fall out of the rules above. It used to drop `elseif`/`else`
for local-player conditions and, for a local-player `if` nested inside another, reset `currentplayer` to the shared
context in the middle of the outer branch.

## Saves

The JASS snapshot (`jass_writesnapshot`, since `BZ_JASS_SNAPSHOT_VERSION` 12) writes a per-player value with the
`present` tag `BZ_JASS_SNAPSHOT_PERPLAYER` (2) followed by one value per lane. Globals and the locals of sleeping
coroutines keep their lanes across a save. Version 14 widened the lanes from 16 to 28 player numbers; snapshots before
it are rejected, and the main save version moved to 170 with it ([save/load](save-load.md)).

## Accepted limits

Each is where retail machines would disagree with each other (a desync), so no single answer is right; each logs once
per native (`jass_perplayerlimit`, stderr `JASS: <native> ...`).

- A native that answers nothing and gets a per-player argument that is not a player runs once per player. If it
  changes one shared object, the object keeps the last player's value. `MultiboardSetTitleText(mb, s)` with a
  per-player `s` (DotA's per-player kill/death title) shows player 15's title to everyone; retail shows each machine
  its own. Natives addressed to the player (`DisplayTextToPlayer(GetLocalPlayer(), ...)`) and natives that route on
  `currentplayer` are exact. Per-player storage on shared objects (multiboard title and cells, leaderboard labels,
  texttag text) is the follow-up.
- `exitwhen` and conditions the engine evaluates itself (a `ForceEnumPlayers` filter) take "true when any player's
  is".
- A `TriggerSleepAction` inside a per-player branch ends the branch; players after the one that waited skip it, and
  the thread resumes after the `if` in the shared context (unchanged from before per-player values).
- A `return` inside a per-player branch ends the function for every player. DotA 6.78c reaches one within its first
  3000 frames (logged once, `JASS: return inside a per-player branch`).
- A per-player index in a nested array dimension (`a[i][GetPlayerId(GetLocalPlayer())]`) reads as 0.

## Verification

`games/warcraft-3/game/tests/t_custom_maps_jass.c`:

- `stored_local_player_values_differ_per_player`: Vampirism Fire's stored local player and id, DotA's stored id read
  later from another thread.
- `local_player_if_takes_its_elseif_and_else`: coroutine statements and a function called from an expression.
- `nested_local_player_if_keeps_the_players_context`, `wait_inside_local_player_branch_ends_the_branch`.
- `per_player_values_survive_a_save_across_a_wait`, `jass_snapshot_before_per_player_values_is_rejected`.
- `local_player_lanes_are_the_maps_players`: a classic map runs no lane for its absent players 12-23, a 1.29 map all 28.
- `shared_object_given_per_player_value_keeps_the_last_players` pins the multiboard limit.

Run `build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_custom_maps.*'`.

See also [custom-map script contracts](custom-map-script-contracts.md), [trigger events](trigger-events.md) (how
`localPlayerState` is inherited by `TriggerExecute`) and [cinematics](cinematics.md).
