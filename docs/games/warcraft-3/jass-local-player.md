# JASS Local Player and Per-Player Values

Retail Warcraft III runs the map script on every machine, each with its own answer to `GetLocalPlayer()`. Open Work
Work runs one authoritative script on the server. This page describes how the JASS VM (`games/warcraft-3/jass/jdo.c`,
its statements and expressions in `jexec.inc`) makes a single run behave like every machine's run where the script asks
who the local player is.

## Contract

- `currentplayer` (`jdo.c`, declared in `jstate.h`) names the player whose context runs. `NULL` is the shared
  context: every machine runs this code (a timer, a trigger without a triggering player, map init, or a
  `GetLocalPlayer()` test every player passes). Natives that present to one machine route on it: one client in a
  player's context, every client in the shared one (see [shared-context presentation](#shared-context-presentation)).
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
| `players[GetPlayerId(GetLocalPlayer())]` | the index is evaluated once, then each player reads its own element (`jass_readlanes`) | - |
| `set seen[GetPlayerId(GetLocalPlayer())] = true` | index and value are evaluated once, then each player writes its own element's lane (`jass_writelanes`) | - |
| `and` / `or` | combine per player; the right operand runs once if any player still needs it | - |
| `if` / `elseif` / `else` with a per-player condition | the chain runs per player in that player's context; each player takes its own branch (`jass_steplaneif`) | plain `if` |
| `return` in such a branch | the players at a machine decide what becomes of the function ([below](#a-return-in-the-branch-of-one-player)) | plain |
| `exitwhen` with a per-player condition | exits when any player's condition is true; logged once | plain |

The old special case (statically spotting `GetLocalPlayer` inside an `if` condition or a `call` statement and
rerunning that statement per player) is gone; both forms fall out of the rules above. It used to drop `elseif`/`else`
for local-player conditions and, for a local-player `if` nested inside another, reset `currentplayer` to the shared
context in the middle of the outer branch.

## A return in the branch of one player

Many scripts leave a function early on every machine but one: `if GetLocalPlayer() != p then return endif`, then what
`p` alone shall see. In 1.29.2 each machine goes on for itself. Here one run stands for all machines, so once every
player has run its branch, `jass_steplaneif` looks at the players at a machine (`G_PlayerHasMachine`: a person or an
observer in the slot who has not left):

| Of the players at a machine | What happens |
| --- | --- |
| all returned | The function ends. Its value is one per player, and a plain one when they agree |
| none returned | It goes on for everyone. What a computer or an empty slot would have done does not count, since no machine of theirs exists |
| some returned | The others run the rest of the function one after another, each in its own context, loops and outer branches included. Then the function ends for everyone |

A player who gave no value gets that of the first machine, so a value on which all machines agree is shared again and
the statements behind it run once. In a game of computers alone every player of the map counts.

Such a return used to end the function for every player where an expression had called it, so `p` saw nothing either.
Where a statement of a thread had called it, it ended nothing, so everyone saw what was meant for `p`. DotA 6.78c
reaches one within its first 3000 frames. Test: `wc3_jass_player_return.*`, each case also with a save and a load
before every frame.

## Shared-context presentation

A native that presents to its own machine reads `currentplayer` and acts on that player's client. Called in the shared
context, it runs once in each player's context through one helper, `jass_eachplayer` (`jdo.c`), which the native
invokes as its first statement with `API_EACH_PLAYER(<Native>)` (`api/api_camera.h`). The native keeps reading its
arguments from its own frame; a query's answers are gathered into lanes and collapse when every player agrees.

| Natives | File |
| --- | --- |
| `SetCameraPosition`, `SetCameraQuickPosition`, `StopCamera`, `ResetToGameCamera`, `PanCameraTo[Timed][WithZ]`, `SetCameraField`, `AdjustCameraField`, `CameraSetupApply*`, `Camera(Set)(Target\|Source)Noise[Ex]`, `SetCameraTargetController`, `SetCameraOrientController` | `api_camera.h` |
| `GetCameraField`, `GetCameraTargetPosition{X,Y,Z,Loc}`, `GetCameraEyePosition{X,Y,Z,Loc}` (queries, per player) | `api_camera.h` |
| `ShowInterface`, `EnableUserControl`, `EnableUserUI`, `SetCinematicScene`, `EndCinematicScene`, `GetAllyColorFilterState`, `IsTimerDialogDisplayed` | `api_misc.h` |
| `IsFogEnabled`, `IsFogMaskEnabled` | `api_player.h` |
| `IsLeaderboardDisplayed`, `IsMultiboardDisplayed`, `IsMultiboardMinimized` | `api_leaderboard.h`, `api_multiboard.h` |

Natives whose shared-context branch already means everyone keep it and do not use the helper: `PingMinimap[Ex]`,
`SetAllyColorFilterState`, `FogEnable`, `FogMaskEnable`, `ClearTextMessages`, and the multiboard, leaderboard and
timer-dialog display setters.

Why it matters: `IsPlayerInForce(GetLocalPlayer(), GetPlayersAll())` (`CinematicModeBJ`,
`TransmissionFromUnitWithNameBJ` and every `GetPlayersAll()` force test) is true in the lane of every player in the
game. `ForceEnumPlayers` leaves out the neutrals and empty slots (PR #85), so those lanes are false, the value does not
collapse, and the branch runs once in each player's context, reaching that player's client. A test of this needs its
players in occupied slots (`t_shared_presentation.c` `seat_players`); with every slot empty the force is empty and
nothing is presented. Before the helper (since per-player values, PR #70) these natives returned without acting in
the shared context, where the force test then collapsed, so a timer-driven intro (KGS TD) or a campaign cinematic left the interface,
the user control and the camera untouched. A 0.00 s timer trigger fires before `G_ClientBegin`; the client keeps the
script's camera, `CLIENT_UI_CINEMATIC` state and `no_control` when it begins.

### Text addressed to one player

`DisplayTextToPlayer` and `DisplayTimedTextToPlayer` in one player's context (a `GetLocalPlayer()` branch, or a run per
player because an argument differs per player) show the text only when that context is the target player's, as only
the target's machine shows it in 1.29.2 (`G_TextReachesMachine`, `api_player.h`). A retail probe map printing
`GetCameraField(...)` to `Player(0)` showed one line with Player 0's values; we showed one line per player, each with
that player's values, and Element TD 3.0's per-player setup texts repeated. Test: `wc3_display_text_lanes.*`.

### Game-cache stores and SyncStored*

In 1.29.2 a `Store*` into a game cache made in one player's context reaches only that machine's cache, and
`SyncStored*` then gives every machine the host's value. The server's one cache stands in for the host machine's, so
`StoreInteger`, `StoreReal`, `StoreBoolean`, `StoreString` and `StoreUnit` in a player's context land only when that
player's client is the server's own (`gi.ClientIsLocal`, the loopback client); a guest's store is left out, and
`StoreString`/`StoreUnit` still answer true for it (`G_OnHostMachine`, `api_misc.h`). `SyncStored*` and
`TriggerSync*` stay no-ops. A store in the shared context lands as before. A dedicated server has no host machine,
so there a store made in a player's context lands nowhere.

This is the GetHost idiom many custom maps use: store `GetPlayerId(GetLocalPlayer()) + 1`, sync it, read it back,
and every machine has the host's player. Troll And Elves 9.0 VN picks its map chooser that way. Retail named the host
(Player 1), while ours named "Player 28": every lane's store landed and the last lane, `Player(27)`, won, so nobody
could choose the map. Without a sync, retail machines read different values (a desync); ours answers the host's.
The map asks 0.01 s in, before the host's client has spawned, so `gi.ClientIsLocal` answers from the client's
connect on (`SV_ClientIsLocal`, `server/sv_send.c`); it used to ask only spawned clients, and then no lane was the
host's. A game started without a lobby (`map`, `+map`, `tools/oww.py shot`) leaves the host's client with no lobby
player; it is player 0, as signon plays it, and was nobody's until #1007. Tests: `wc3_gamecache_host_sync.*`,
`server_client_local.*` (`test-server-net`).

Ours has no arrow-key player events (`EVENT_PLAYER_ARROW_*`) yet (#865), so the host still cannot step through
Troll And Elves' maps with the arrow keys.

## Saves

The JASS snapshot (`jass_writesnapshot`, since `BZ_JASS_SNAPSHOT_VERSION` 12) writes a per-player value with the
`present` tag `BZ_JASS_SNAPSHOT_PERPLAYER` (2) followed by one value per lane. Globals and the locals of sleeping
coroutines keep their lanes across a save. Version 14 widened the lanes from 16 to 28 player numbers; snapshots before
it are rejected, and the main save version moved to 174 with it ([save/load](save-load.md)).

## Accepted limits

Each is where retail machines would disagree with each other (a desync), so no single answer is right; each logs once
per native (`jass_perplayerlimit`, stderr `JASS: <native> ...`).

- A native that answers nothing and gets a per-player argument that is not a player runs once per player. If it
  changes one shared object, the object keeps the last player's value. `MultiboardSetTitleText(mb, s)` with a
  per-player `s` (DotA's per-player kill/death title) shows the last lane's (Neutral Passive's, 15 on a classic map) title to everyone;
  retail shows each machine its own. Natives addressed to the player (`DisplayTextToPlayer(GetLocalPlayer(), ...)`) and natives that route on
  `currentplayer` are exact. So are those of [images and ubersplats](script-images.md#in-open-work-work) (#3164), which
  keep a part for each player and say so (`jass_keepslanes`). Per-player storage on the other shared objects
  (multiboard title and cells, leaderboard labels, texttag text) is the follow-up.
- `exitwhen` and conditions the engine evaluates itself (a `ForceEnumPlayers` filter) take "true when any player's
  is".
- A `TriggerSleepAction` in one player's context ends the branch, or the rest of the function that this player runs
  after others have returned. The players after the one that waited skip theirs, and the thread goes on in the shared
  context once it wakes.
- A per-player index with a further one behind it (`a[GetPlayerId(GetLocalPlayer())][i]`, which Warcraft's own JASS does
  not have) reads as 0.
- `GetCameraTargetPositionLoc()` and `GetCameraEyePositionLoc()` in the shared context return one location per player.
  `RemoveLocation` on it removes each player's location, as each machine would, but logs the shared-object limit once
  because a location is not a player argument.
- The cine filter (`SetCinematicScene`'s filter, `DisplayCineFilter`) is level-global, so a filter shown inside a
  per-player branch shows to everyone.

## Verification

`games/warcraft-3/game/tests/t_custom_maps_jass.c`:

- `stored_local_player_values_differ_per_player`: Vampirism Fire's stored local player and id, DotA's stored id read
  later from another thread.
- `local_player_if_takes_its_elseif_and_else`: coroutine statements and a function called from an expression.
- `nested_local_player_if_keeps_the_players_context`, `wait_inside_local_player_branch_ends_the_branch`.
- `per_player_values_survive_a_save_across_a_wait`, `jass_snapshot_before_per_player_values_is_rejected`.
- `local_player_lanes_are_the_maps_players`: a classic map runs no lane for its absent players 12-23, a 1.29 map all 28.
- `shared_object_given_per_player_value_keeps_the_last_players` pins the multiboard limit.

`games/warcraft-3/game/tests/t_jass_player_return.c` has the returns in one player's branch: with one and two people, a
player who has left, values in expressions, loops, two branches deep, and a wait in the rest.
`t_jass_sleep_in_expression.c` `an_index_per_player_waits` has an index that differs per player and waits first.

`games/warcraft-3/game/tests/t_shared_presentation.c` (KGS TD's intro shape, non-stock coordinates):

- `camera_and_interface_from_timers_reach_every_player`: a 0.00 s timer trigger and a periodic timer hide the
  interface, lock control, pan and set camera fields and noise for every player of the map, then restore them.
- `local_player_branch_presents_to_that_player_alone`: `GetLocalPlayer() == Player(1)` reaches player 1 only.
- `queries_answer_each_player_its_own_value`: `GetCameraTargetPositionX`, `GetCameraField` and
  `IsLeaderboardDisplayed` answer each player its own value.
- `client_beginning_after_the_intro_started_keeps_it`: `G_ClientBegin` after the 0.00 s trigger keeps the intro.

Run `python3 tools/oww.py test wc3-engine 'wc3_custom_maps*'`, and the same with `'wc3_shared_presentation*'` and
`'wc3_jass_player_return*'`, each with and without `--roc`.

See also [custom-map script contracts](custom-map-script-contracts.md), [trigger events](trigger-events.md) (how
`localPlayerState` is inherited by `TriggerExecute`) and [cinematics](cinematics.md).
