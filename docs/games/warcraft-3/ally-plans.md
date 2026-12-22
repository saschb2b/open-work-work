# Ally Plans

Ally Plans is beyond 1.29.2: you see what your allies are about to do while it is still a plan. 1.29.2 shows an ally's
order only once it is given, by what the units do. The four boxes are on the Multiplayer page of both Options screens
([the page](../../gameplay-and-sound-options.md#multiplayer-page)), all of them ticked from the start:

| Box | Cvar | Ticked |
|---|---|---|
| Their cursors | `cl_ally_cursors` | you see where your allies point |
| Their next orders and buildings | `cl_ally_orders` | you see what each is about to order or to build, and where |
| What they have selected | `cl_ally_selections` | you see what each has selected |
| My cursor, orders and selections | `cl_share_plans` | your allies may see all of this of you |

So a team sees each other's plans without anybody having to open the page or to ask. The first three each take one thing
off this player's own screen, the last keeps this player's plans from every ally. Whoever ticks one again in a running
game, or in a pause, sees it at once, with what the allies have already armed.

## What the player sees

| An ally | Your screen |
|---|---|
| moves its pointer over the world or the minimap | with cursors: its race's hand in its colour, a size smaller than yours and with a black edge, its name in white beside it, gliding along; a small cross in its colour on the minimap |
| arms an order: Attack, Move, Patrol, a spell, an item | with orders: its pointer's crosshair with the button's icon beside it, and under it the area the spell would reach, in its colour |
| holds a structure to be placed | with orders: the structure, see-through, on the building grid where the click would put it, with the name; no hand, as on its own screen |
| has ordered structures nobody has started | with orders: each of them see-through on its site, until a builder starts it |
| has units, structures or anything else selected | with selections: a broken ring in its colour around each, outside your own selection ring |

- With orders but no cursors an ally's pointer is there only while it is about to give an order.
- An order stays for half a second at least, also one that is given or taken back at once. Who knows the hotkeys, or has
  [Quick Cast](quick-cast.md) click for them, is done with it before the next frame, and nobody would see it.
- A pointer that rests for 4 seconds fades within one more, and one that leaves the world (over the HUD, a dialog, a
  window without focus) within a third of a second. One that aims an order or holds a structure stays.
- An ally whose game hangs, was killed or lost its line tells nothing any more. After 3 seconds its pointer goes as if it
  had left the world, with what it was aiming. The server gives such a client up only after 20.
- In a paused game pointers do not grow old: players stop the game to show each other something.
- A cinematic hides the pointers with the rest of the interface, and the console covers those behind it.
- A pointer goes by the name its player had when it was first shown, and a co-op guest's by the guest's own. A map that
  counts kills in its players' names would fill the pool of names all items share.
- The options add no sound and no message, neither for an order nor for being watched.

## Who sees whom

- Each treats the other as an ally, the one shown shares its sight with the viewer, and it has not opted out: a pointer
  and a selection tell where a player looks. Share Vision off in the [Allies dialog](allies-menu.md) hides one's plans
  from that one ally.
- Who opted out is shown nowhere from the next frame on, and its own client then tells no server where its pointer is,
  whatever that server asks.
- Two machines of one player ([co-op campaign](coop-campaign.md)) are two pointers with a name each and have the boxes
  each for itself. Ordered structures belong to the player, so they show while one of its machines shares.
- Nobody else: no enemy, no neutral, no computer player (it has no pointer), no observer or referee, nobody who was
  defeated and removed or has left.
- What the viewer's own fog hides is not told ([fog leaks](../../architecture/fog-leaks.md)). A selection ring names its
  entity, so it is left out. A structure that goes on another one (a Haunted Gold Mine) stands on it only if its builder
  and the viewer both see that one, else on the grid: off the grid it would tell of a mine nobody has found.
- A replay keeps what the recorded player was shown. Whoever watches it sees of that what their own boxes are ticked for,
  as in a game (`CL_TrimReplayPeers`): the server that would leave the rest out is not there any more.

It is worked out anew for every frame, since a map may change alliances, sight and players at any time.

## Design decisions

Through the `game-design` skill (`references/interface/guidance-and-feedback.md`, `interface.md`, `accessibility.md`,
`menus-and-screens.md`):

- **The plan, not the result.** Everything shown comes before the click: where, what with, and on whom. It is
  feedforward for the team, as the player's own cursor, area preview and building ghost are for the player.
- **One side is enough, and one can opt out.** The first version showed two allies to each other only when both had
  turned it on. The owner turned that down: one would switch it on, see nothing, and have to talk the others into it. An
  opt-out was the owner's wish too.
- **On from the start.** Seeing was off in the first versions, as the roadmap
  ([#577](https://github.com/saschb2b/open-work-work/issues/577)) had it for what changes a player's screen. The owner
  decided on 2026-12-22 that [such features are opt-out](../../project-decisions.md#beyond-retail). It is a feature of
  the team: a page that each of its players has to find first would leave most teams without it.
- **A box for each thing.** Selections are the busiest part and moving cursors distract some players, so each goes
  without the others.
- **Shape before colour.** An ally's ring is broken and one's own is whole, an ally's hand is smaller with a black edge
  and carries a name, and the minimap's crosses are no unit dots. Which ally a ring or a cross belongs to is told by its
  colour alone, in the viewer's own [ally color mode](team-colors.md#ally-color-mode-in-the-world).
- **Quiet.** Pointers fade, icons are half a button, nothing blinks or sounds, and the HUD covers all of it.
- **Honest.** The structure stands where the game would put it and the icon is the one the ally clicked. Nothing is
  guessed on the viewer's machine.

Other games, read in their source or notes on 2026-12-21: allies' cursors are in
[Beyond All Reason](https://github.com/beyond-all-reason/Beyond-All-Reason/blob/master/luaui/Widgets/gui_ally_cursors.lua)
and [Zero-K](https://github.com/ZeroK-RTS/Zero-K/blob/master/LuaUI/Widgets/gui_ally_cursors.lua), a structure being
placed in [Warzone 2100](https://github.com/Warzone2100/warzone2100/blob/master/src/display3d.cpp) and
[Mindustry](https://github.com/Anuken/Mindustry/blob/master/core/src/mindustry/input/InputHandler.java), cursor and
selection in the [RimWorld multiplayer mod](https://github.com/rwmt/Multiplayer/blob/master/Source/Client/UI/CursorPatches.cs).
None needs both sides to agree, and nearly all have it on from the start. None has an option to hide one's own, which
players of shared whiteboards ask for. Age of Empires II DE showed
[allies' building ghosts through the fog](https://steamcommunity.com/games/813780/announcements/detail/3008940762712217551)
once and had to take that back. 1.29.2 itself has one such ring: `[SelectionCircle] AllyOffset`, around what an ally with
shared control has selected ([known gaps](selection-and-control.md#known-gaps)).

## How it works

The game decides and authors everything. The client only reports its pointer, and only while somebody watches it.

1. **Choice.** Each box reaches the game as `userinfo <cvar> "<0|1>"` (`CVAR_USERINFO`) before `begin` and at each change;
   `G_UserinfoCommand` hands it to `G_SetPlanOption`. A client that has not said yet that it shares does not. Nothing is
   saved: a loaded game gets the choices again before `begin` and the pointers with the next reports.
2. **Report.** The game sets `CURSOR_INPUT_REPORT` among the cursor flags of a player whose pointer somebody is shown.
   While it is set and `cl_share_plans` is on, `CL_ReportPointer` (`client/cl_peers.c`) sends `BZ_INPUT_POINTER` (6
   bytes): on the world or not, and the ground point under the pointer, the minimap's place or the held structure's. At
   most every 100 ms, once a second at rest.
3. **Plan.** `player/g_ally_plans.c` keeps one plan for each machine, by its view's selection bit (`G_ClientViewBit`).
   The rest of a plan is what the game knows: `S_AbilityCommand` calls `G_PlanCommand` with the command that may open a
   target mode, `UI_AddCancelButton` calls `G_PlanArmed` when it did, `S_SpellCursorSplat` calls `G_PlanArea`, and
   `UI_UpdateCursorPresentation` calls `G_PlanCursor` whenever it writes the player's own pointer. So an ally sees what
   that player sees. Whatever ends a target mode, or opens another over it, calls `S_AbilityTargetModeExit`, which takes
   the area and the held structure away.
4. **Audience and fading.** `G_PlansSeen` works out whose plans one machine may see. `G_RunAllyPlans`, once a tick and in
   `G_PausedFrame`, asks the watched clients for their pointers and fades them.
5. **Frame.** `G_WriteAllyPlans` writes the game datagram's section `BZ_GAME_DATAGRAM_PEERS`
   ([Peers](../../architecture/network.md#peers)), the whole of what one machine is shown, in every frame. A lost frame
   costs nothing. A frame has room for 64 structures: beyond that the player with the most gives up its last ones, so that
   one long build queue leaves the others theirs. What finds no room in the datagram is left out from the end
   (selections, then structures, then pointers) and logged once.
6. **Drawing.** `client/cl_peers.c` moves each pointer on between two samples and draws the pointers and names under the
   HUD, the crosses on the minimap, the structures and spell areas in the scene, and hands the selections to the renderer
   as marks (`renderMark_t`, `client/tr_marks.h`). The game's renderer draws an ally's cursor from a copy of the race's
   texture in the player's colour (`renderer/r_peer_cursor.c`), and `renderer/r_marks.c` the broken rings. A spell's
   area has a program of its own there (`renderDecal_t.recolor`): its picture has the colour of the caster's race and
   white lines ([area preview](area-targeting-preview.md)), and the program draws all of it in the player's colour, the
   lines in a lighter shade. Multiplied with the player's colour, as it was at first, a human's blue circle was green for
   a yellow player, and an orc's red one nearly black for a blue player. With the lines left white a blue ally's circle
   looked like one's own.

An ordered site is its owner's private edict (`SVF_OWNER_ONLY`, `units/build_preview.c`) and stays so: the others get its
look as a ghost record, which is no entity and cannot be clicked.

### Cost

A pointer is 20 bytes, a structure 20 and a selected entity 4, after a header of 8. With 24 units selected each, a
player is sent 124 bytes a frame in a team of two, 356 in a team of four (3.6 KB a second) and 1,284 in a team of twelve;
the largest section there can be has 4,884 bytes. Each watched client sends a report ten times a second, 43 bytes with
all headers (0.4 KB a second). A game in which nobody has a human ally, or whose players turned it off, sends nothing and
asks no client for its pointer.

Measured on 2026-12-21 on the development machine: the server takes 3 to 7 µs a tick while nobody watches, and 20 to
90 µs for four allied players with 24 units selected each, by the number of entities on the map. The client takes about
0.2 ms of a 5.7 ms frame. 384 rings add 0.4 ms (debug build) and 0.3 ms on the graphics card. A cursor's copy is 171 KB
for each race and colour in the game.

## Tests

- `games/warcraft-3/game/tests/t_ally_plans.c` (`tools/oww.py test wc3-engine 'wc3_ally_plans.*'`): the boxes, who is
  shown to whom, the fading, armed orders, structures in hand and ordered ones, selections and the fog, a paused game,
  two machines of one player. Its `_hand.inc` has everything a hand can hold and what ends it, `_game.inc` a running
  game in which a script changes alliances, sight and players and a builder walks to its site, `_frame.inc` whose plans
  a machine is sent and what one frame has room for. The section behind a frame whose tints do not all fit is in
  `t_minimap_camp_tints.inc` (`'wc3_minimap_camps.allies*'`).
- `games/warcraft-3/tests/test_gameplay_options_cvars.c` (`tools/oww.py test commands 'commands.the_*'`): all four boxes
  are ticked from the start and told to the game, and no line of the shipped `config.cfg` turns one off again.
- `tests/test_net_peers.c` (`tools/oww.py test core 'net_peers.*'`): the section on the wire, broken sections, the glide
  and the fading, the marks, when and how often the client reports. Its `test_net_peers_wiring.inc` has what each number
  of a record does and where it names nothing, each reason for a pointer to be off the world, what a screen draws, and
  what a replay shows for each choice of the boxes.
- `client/cl_peers_scene_test.inc` (`tools/oww.py test wc3-engine 'client_entities.other_players*'` and
  `'client_entities.a_game_that_ends*'`): what the others show moves on in a paused scene and goes with the game. In
  `client/cl_cursor.c`, `'client_cursor.a_watched*'`: the report follows the frame's own input.
- `games/warcraft-3/tests/test_server_replay_peers.c` (`tools/oww.py test server-net 'server_replay_peers.*'`): a replay
  shows the plans its player saw, its viewer reports no pointer, and a replay of another protocol is refused. In
  `test_server_shared_seat_view.c` (`'server_shared_seat_view.*'`) each of two machines on one player tells its own
  choices and its own pointer.
- `tests/test_renderer_peer_cursor.inc` (`tools/oww.py test mdx-ui 'renderer_peer_cursor.*'`) and
  `tests/test_renderer_marks.inc` (`tools/oww.py test renderer-model 'renderer_marks.*'`): the coloured cursors and the
  broken rings.
- `tests/test_renderer_decals.inc` (`tools/oww.py test renderer-model 'renderer_decals.*'`) and
  `tests/test_decal_pixels.inc` (`tools/oww.py test renderer-shadow-pixels`, on a real driver): a spell's area in the
  player's colour, on the ground and on a bridge.
- `t_options_multiplayer.c` (`tools/oww.py test wc3-engine 'wc3_options_multiplayer.*'`) and
  `tools/oww.py test menu 'menu_options_layout.*'`: the page in both Options screens.
- `python3 tools/lan_pair.py --ally-plans` (`tools/lan_ally_plans.py`): real clients over UDP on (4)LostTemple, two allies
  and an enemy. Guest1 makes one plan after another and the host watches, then they swap, since the host's own client is
  on loopback. After each plan the run compares what the watching client was sent with what the other did, and keeps a
  picture, in which the other's pointer, its ring round a structure and its cross on the minimap must be in its colour
  (that takes Pillow). The host is told nothing of the options, so it sees them as a player who never opened the page.
  The one who plans has them off and the enemy has them on: neither is ever sent a section, and for the enemy the host's
  replay, the server's record of all it sent outside a pause, says so for the whole game.
  Then the watcher turns the options off and on again, all of them and one by one, and the one who plans opts out of
  being seen and in again while it watches too. At the end Guest1's game is stopped with a spell armed (not on Windows),
  runs on and leaves. With `--coop-campaign` the two machines of one player watch each other. In any game with
  `OWW_UI_TEST=1` the console command `peers` prints what a client was sent last
  ([diagnostic tools](../../diagnostic-tools.md)).

## Not covered

- Observers and referees see no plans.
- An order given with a right-click has nothing to arm: only the pointer shows it. A shop's Select User shows no icon.
- An ally's pointer off the screen is a cross on the minimap, which does not tell what it is about to order.
- Orders queued with Shift are not drawn as a route, and neither are a drag rectangle, an ally's rally points or what its
  structures train.
- A structure's ghost does not tell whether its place is free.
- A dark green ring on grass and a blue one on water are faint, as is a coal cursor on very dark ground.
