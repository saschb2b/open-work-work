# Ally Plans

Ally Plans is an Interface option beyond 1.29.2: you see what your allies are about to do while it is still a plan.
1.29.2 shows an ally's order only once it is given, by what the units do. The option is off by default
(`cl_ally_plans 0`), on both Options screens' Interface page
([Gameplay and Sound options](../../gameplay-and-sound-options.md)). Whoever turns it on sees the plans; the allies
need to turn nothing on.

## What the player sees

| An ally | Your screen, with Ally Plans on Cursors (1) or All (2) |
|---|---|
| moves its pointer over the world or the minimap | its race's hand in its colour with its name, gliding along; a small cross on the minimap |
| arms an order: Attack, Move, Patrol, a spell, an item | its pointer's crosshair and beside it the button's icon; under it the area the spell would reach |
| holds a structure to be placed | the structure, see-through, on the building grid where the click would put it, with the name; no hand, as on its own screen |
| has ordered structures nobody has started | each of them see-through on its site, until a builder starts it |
| has units, structures or anything else selected | with All, a broken ring in its colour around each, outside your own selection ring |

- A pointer that rests for 4 seconds fades within one more, and one that leaves the world (over the HUD, a dialog, a
  window without focus) within a third of a second. One that aims an order or holds a structure stays.
- In a paused game pointers do not grow old: players stop the game to show each other something.
- A cinematic hides the pointers with the rest of the interface.
- What an order leads to is the game's own feedback as before; the option adds no sound and no message to it.
- Turned on in a running game, or in a pause, it works at once, with what the allies have already armed.

## Who sees whom

- The option is the viewer's alone. What an ally chose for itself changes nothing in what others see of it.
- Each treats the other as an ally, and the one shown shares its sight with the viewer: a pointer and a selection tell
  where a player looks.
- Two machines of one player ([co-op campaign](coop-campaign.md)) are two pointers with a name each, and always may.
- Nobody else: no enemy, no neutral, no computer player (it has no pointer), no observer or referee, nobody who was
  defeated and removed or has left.
- A selection ring names its entity, so one the viewer's own fog hides is not sent
  ([fog leaks](../../architecture/fog-leaks.md)).

It is worked out anew every tick, since a map may change alliances, sight and players at any time.

## Design decisions

Through the `game-design` skill (`references/interface/guidance-and-feedback.md`, `interface.md`, `accessibility.md`):

- **The plan, not the result.** Everything shown comes before the click: where, what with, and on whom. It is
  feedforward for the team, as the player's own cursor, area preview and building ghost are for the player.
- **One switch, the viewer's.** Off by default, as every option beyond retail that changes what the player sees
  ([#577](https://github.com/saschb2b/open-work-work/issues/577)). The first version showed two allies to each other only
  when both had it on; the owner turned that down: one would switch it on, see nothing, and have to talk the others into
  it. So there is no way to hide one's own plans from allies who share sight.
- **Shape before colour.** An ally's ring is broken and the player's own is whole, each pointer carries a name, and
  the minimap's crosses are no unit dots, so no two things are told apart by colour alone. Colours follow the viewer's
  own [ally color mode](team-colors.md#ally-color-mode-in-the-world).
- **Quiet.** Pointers fade, icons are half a button, nothing blinks or sounds, and the HUD covers all of it. Selections
  are the busiest part, so they are a step of their own.
- **Honest.** The ghost stands where the game would put the structure and the icon is the one the ally clicked. Nothing
  is guessed on the viewer's machine.

## How it works

The game decides and authors everything. The client only reports its pointer, and only while somebody watches it.

1. **Report.** The game sets `CURSOR_INPUT_REPORT` among the cursor flags of a player whose pointer somebody is shown.
   While it is set, `CL_ReportPointer` (`client/cl_peers.c`) sends `BZ_INPUT_POINTER` (6 bytes): on the world or not,
   and the ground point under the pointer, the minimap's place or the held structure's. At most every 100 ms, once a
   second at rest.
2. **Plan.** `player/g_ally_plans.c` keeps one plan for each machine, by its view's selection bit (`G_ClientViewBit`).
   The rest of a plan is what the game knows: `UI_UpdateCursorPresentation` calls `G_PlanCursor` whenever it writes the
   player's own pointer, `S_AbilityCommand` calls `G_PlanCommand` with the command that may open a target mode, and
   `S_SpellCursorSplat` calls `G_PlanArea`. So an ally sees what that player sees.
3. **Audience and fading.** `G_RunAllyPlans`, once a tick and in `G_PausedFrame`.
4. **Frame.** `G_WriteAllyPlans` writes the game datagram's section `BZ_GAME_DATAGRAM_PEERS`
   ([Peers](../../architecture/network.md#peers)), the whole of what one machine is shown, in every frame. A lost frame
   costs nothing. What finds no room is left out from the end (selections, then structures, then pointers) and logged
   once.
5. **Drawing.** `client/cl_peers.c` moves each pointer on between two samples and draws the pointers and names under the
   HUD, the crosses on the minimap, the structures and spell areas in the scene, and hands the selections to the renderer
   as marks (`renderMark_t`, `client/tr_marks.h`).

An ordered site is its owner's private edict (`SVF_OWNER_ONLY`, `units/build_preview.c`) and stays so: the others get its
look as a ghost record, which is no entity and cannot be clicked.

The choice reaches the game as `userinfo cl_ally_plans "<0|1|2>"` (`CVAR_USERINFO`) before `begin` and at each change;
`G_UserinfoCommand` hands it to `G_SetAllyPlans`. Nothing is saved: a loaded game gets the choice again before `begin`
and the pointers with the next reports.

### Cost

A pointer is 20 bytes, a structure 20 and a selected entity 4, after a header of 8. Three allies with twelve units
selected each are 212 bytes a frame, 2.1 KB a second. Each watched client sends at most 7 bytes ten times a second.
A game in which nobody has it on, or nobody has a human ally, sends nothing and asks no client for its pointer.

## Tests

- `games/warcraft-3/game/tests/t_ally_plans.c` (`tools/oww.py test wc3-engine 'wc3_ally_plans.*'`): who is shown to
  whom, the fading, armed orders, spells and items, structures in hand and ordered ones, selections and the fog, a
  paused game, two machines of one player, a full frame.
- `tests/test_net_peers.c` (`tools/oww.py test core 'net_peers.*'`): the section on the wire, broken sections, the glide
  and the fading, the marks, the report's rate.
- `client/cl_peers_scene_test.inc` (`tools/oww.py test wc3-engine 'client_entities.other_players*'`): what the others
  show moves on in a paused scene.

## Not covered

- Observers and referees see no plans.
- Orders queued with Shift are not drawn as a route, and neither are a drag rectangle, an ally's rally points or what its
  structures train.
- A structure's ghost does not tell whether its place is free.
