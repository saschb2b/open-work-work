# Click And Box Selection Rules

What a click, a Shift-click and a drag box select, as Warcraft III 1.29.2 decides it. The client sends the units it
hit; `G_SelectRules` in `games/warcraft-3/game/units/g_select_rules.c` decides the new selection the way retail does.
The relationship, control and visibility tests it uses are in [Unit Selection And Control](selection-and-control.md);
the 12/24 limit is in [Selection Limit](selection-limit.md), and items and barrels are in
[Selecting Items And Destructables](widget-selection.md).

## The rules

"Controllable" means the player owns the unit, or its owner shares control with the player: the owner called
`SetPlayerAlliance(owner, player, ALLIANCE_SHARED_CONTROL, true)` (or checked Share Units for that player in the
Allies dialog). The player's own grant to the owner does not count. "Main unit" is the focused unit of the current
selection: the lowest handle of the focused subgroup, whatever the order the units were selected in, by a box or
by script ([which unit acts](spell-cast-phases.md#channel-options)). A unit and a structure are different kinds.

| The player | Retail 1.29.2 selects |
|---|---|
| clicks any visible unit | that unit alone; a unit the player does not control is selected to inspect it |
| Shift-clicks a selected unit | the selection without it |
| Shift-clicks a controllable unit while the main unit is controllable and of the same kind | the selection plus that unit |
| Shift-clicks anything else | that unit alone: an enemy, ally or neutral unit never joins a group |
| drags a box holding controllable units | the controllable units, own before shared-control ones, up to the limit; structures only when the box holds no controllable unit |
| drags a box holding controllable structures and no controllable unit | the structures of the first one's type: a box over a Barracks and a Farm keeps the Barracks |
| drags a box holding nothing the player controls | the first unit in it alone, also with Shift |
| Shift-drags a box holding controllable units | the selection plus what the box keeps, when the main unit is controllable and of the same kind; otherwise what the box keeps alone |
| Shift-drags a box of structures while the main unit is a controllable structure | the selection plus the box's structures of the main unit's type |
| Ctrl-clicks or double-clicks | visible units matching the clicked unit's type and owner. An uncontrolled anchor is selected alone |
| Ctrl+Shift-clicks | adds the same group to a compatible selection and repeats selected events for retained hits |
| Shift-double-clicks | The first click uses the ordinary Shift-click rule. The second adds the on-screen units of the clicked type, retaining a compatible selection. |
| recalls a control group | the group's members the player can still select; a group of mixed buildings stays mixed |

Neutral passive units (shops, critters) follow the rule for any unit the player does not control: one at a time, to
inspect. Shared control makes the ally's units controllable, so they join boxes and Shift-clicks after the player's
own. A box that hits only one unit is a click.

Blizzard's early team-play page said a box over the player's and an ally's units selects only the player's, and
holding Alt selects both. 1.29.2 has no Alt test in this path: shared-control units join after the player's own.
Footmen Frenzy's script grants alliance and vision only, so a box over allies there selects one of them to inspect,
until an ally ticks Share Units for the player in the Allies dialog (`hud_allies.c`, which calls
`G_SetPlayerAlliance(ally, player, ...)`).

## A box without workers

Beyond 1.29.2 (#2965): in every version of the game a box over a fight beside a gold mine takes the workers along, and
the next attack order sends them to die. "A drag box leaves workers out" on the Options page Interface (`cl_box_army`,
off at first because it changes what a drag does) adds one rule for the player who ticks it. The game decides it like
the rest (`G_BoxLeavesWorkers`, `CVAR_USERINFO`):

| The player | Selects |
|---|---|
| drags a box holding a unit that fights | the box's units without the workers, who take no place under the limit either |
| drags a box of workers alone | the workers |
| holds Ctrl as the box ends | everybody, as with the option off |
| Shift-drags | the selection plus what the box keeps; workers selected before stay |
| clicks, double-clicks, recalls a control group | as with the option off |

A worker is a unit whose type has the word `Peon` in UnitBalance's `type`, as `IsUnitType(u, UNIT_TYPE_PEON)` answers:
Peasant, Peon, Acolyte and Wisp. A Militia (`_`) fights while its call to arms lasts, and a Ghoul (`undead`) always
does, also while it gathers lumber.

## How the client asks

| Input | Command |
|---|---|
| click | `select N` |
| Shift-click | `select N queue` |
| drag | `select N N ... box` (the hits, own units first) |
| Shift-drag | `select N N ... box queue` (the hits only; the game adds them to the selection) |
| Ctrl-drag, Ctrl+Shift-drag | `select N N ... box all`, `select N N ... box queue all` ([a box without workers](#a-box-without-workers)) |
| Ctrl-click, double-click | `select ANCHOR sametype N N ...` |
| Ctrl+Shift-click | `select ANCHOR sametype N N ... queue` on the first click |
| Shift-double-click | `select ANCHOR sametype N N ... queue` on the second click |
| control-group recall, gamepad add/remove | `select N N ...` (the whole new membership) |

`box` tells a drag apart from a recall, which sends the same list of units: only a box narrows structures to one
type. Each word takes one of the command parser's 64 tokens, so a drag sends at most 62 hits, a Shift-drag 61 and one
with Ctrl too 60. A drag that hits one unit is a click, with `box` or without.

For `sametype`, the game checks whether the anchor can be selected and controlled before admitting peers. An
inspection anchor enters the ordinary single-click path, including the repeated selected event on a second click.
In `input-sel` s16, retail publishes one selected event for the enemy Footman. In s17, retail publishes two
selected events for the uncontrolled allied Footman without deselecting it.

The second click's modifier decides whether to add the same-type group. Retail `input-sel` s22 with the clicks
spaced 0.14 s apart shows F1, then F1 and R1, then F1 and all three on-screen Riflemen. With only R1 on screen,
the second click keeps R1 and emits its selected event again. A repeated pair toggles R1 out on the first click and
gathers the Riflemen on the second. Retained eligible Riflemen fire one selected event in the gather. Existing
members of another type do not fire again. The engine publishes events in its normal selection traversal order,
and `GroupEnumUnitsSelected`'s within-type order varied across retail stage resets.

Before this, the client merged a Shift-drag into its own copy of the selection and the game kept every unit a box
hit when none was controllable, so a box over an ally's army selected all of it. A box over a Barracks and a Farm
selected both.

## The panel's order within one type

The multiselect panel sorts by priority, level and type (`G_CompareSelectionOrder` in `g_commands.c`); units of one
type keep their creation order. Measured 2026-12-13 in 1.29.2 (#806; probes ms1 and ms2: Footmen in a row, each
with its own life, read from the panel's health bars at 800x600):

| Probe | 1.29.2's panel |
|---|---|
| Five made in the order p3 p1 p4 p0 p2, selected by `SelectUnit` in four orders, or by a box drawn either way | p3 p1 p4 p0 p2 every time: creation order, which was also handle order |
| p4 removed, a new p4 made (a new, highest handle), all selected | p3 p1 p4 p0 p2: the new unit takes the removed one's place |
| Then p5 made (the next handle) | p3 p1 p4 p5 p0 p2: it goes after the new p4 |
| #743's probe: B0 made, a unit removed, B1 (the removed unit's handle) and B2 made | B1 B2 B0 |

So the order is where retail allocated the unit, not its handle: the units made after a removal fill the removed
unit's place, twice in both probes. Ours is edict order, which is creation order with a freed edict reused
(`G_Spawn`, a second after it was freed): the first unit made after a removal takes its place as in retail (test
`t_multiselect_order.c`), the second goes to the end, where retail put it after the first. That second unit's place
follows retail's allocator, which this engine does not model.

`tools/parity/probes/multiselect-alloc.j` (2026-12-14; six Footmen p0..p5 made at once, one step every 2 s, the
panel read by each slot's bar length and colour at 1024x576) shows that this is allocator behaviour, not a rule:

| Steps after p0..p5 | 1.29.2's panel |
|---|---|
| remove p1, remove p4, make p6, p7, p8 | p0 p6 p7 p2 p3 p8 p5 |
| remove p4, remove p1, make p6, p7, p8 | p0 p2 p3 p6 p7 p8 p5 |
| remove p1, make p6, remove p3, make p7, p8 | p0 p8 p7 p2 p4 p5 p6 |

- A removed unit's place is reused only 2 to 4 s after the removal. p6, made 2 s after p1 went, lists last.
- One place can take two or three later units, and not always in creation order: p8 lists before p7.
- Handles do not explain it either: the probe's log shows the freed handles reused last freed first, p6 taking
  p4's handle in the first run while it lists in p1's place.

Ours reuses a freed edict a second after it was freed, at the lowest free index, and keeps that edict order. For one
unit made well after a removal both agree. Matching the rest would mean emulating retail's memory allocator.

## Subgroup orders

The Gameplay options' **Subgroup order modifier key** (`cl_subgroup_order`, off by default as in 1.29.2) makes Ctrl
narrow an order to the selection's Tab subgroup: the units of the focused unit's type, the group the command card
shows. Off, Ctrl does nothing to an order.

| Input with Ctrl held | Measured in 1.29.2 with the option on | Command |
|---|---|---|
| right-click on the ground | only the Tab subgroup moves | `smartpoint X Y subgroup` |
| right-click on a widget (a tree) | only the Tab subgroup goes | `smart N [X Y] subgroup` |
| a target click after Move (M) | only the Tab subgroup moves; Ctrl on the button itself and a plain target click move everyone | `point X Y subgroup` |
| a command button click, Stop | only the Tab subgroup stops | `button CmdStop subgroup` |
| a command hotkey, Ctrl+S | only the Tab subgroup stops | `button CmdStop subgroup` |

The client adds the word after Shift's `queue` (`CL_OrderModifierWords`); the game drops it before the command's
handler runs and, for that one command, lets `FOR_CONTROLLABLE_SELECTED_UNITS` reach only units of the focused
unit's type (`G_OrderSubgroupAdmits`, g_commands.c). The selection stays as it was. A target click on a unit sends
`select N` and takes no word: whether Ctrl narrows it in 1.29.2 is not measured.

Measured on a BootyBay probe with three Footmen, three Riflemen and a Knight selected, Footmen focused, the option
toggled through `HKCU\Software\Blizzard Entertainment\Warcraft III\Gameplay\subgrouporder`.

## Where retail does it

`Warcraft III.exe` 1.29.2 (image base 0x400000), read through its RTTI vtables:

| Address | What it is |
|---|---|
| 0xe927f0 | `CDragSelectMode` vtable; slot 3 (0x63bd50) takes the left-button release, 0x642010 commits through 0x5f9b40 |
| 0x601410, 0x602c30 | the candidate builder: own and advanced-control units first, then basic shared control, then everyone else, each split by already selected |
| 0x5fff10 | one candidate: the click rule |
| 0x5ffae0 → 0x5fa130 | more candidates: the box filter; the box commit at 0x5f9e4c passes 0 as 0x5ffae0's fifth argument, which becomes 0x5fa130's seventh |
| 0x5fa380 | the box filter's structures-only branch: the anchor is the first candidate, or the main unit with Shift when it is a structure; it keeps the controllable structures (0x6009f0) whose unit type (+0x34) is the anchor's, unless the seventh argument is set |
| 0x4f0be4 | in 0x4f09c0 (five callers), a call of 0x5fa130 with the seventh argument 1, which keeps every structure; whether it is the control-group recall is not traced yet |
| 0x6009f0 | is the unit a structure |
| 0x47f9f0 | control test: `GetPlayerAlliance(owner, viewer, ALLIANCE_SHARED_CONTROL)`, true for the owner itself |
| 0x83fea0, 0x83fdc0 | Shift held, Ctrl held |

## Not done yet

- With Shift, 0x5fa130 anchors a box of structures on the main unit whenever it is a structure and then adds to the
  selection, without asking whether the player controls it. OWW keeps its Shift rule (an inspected building is never
  the base of a group) and anchors on the first candidate then.
- Without Shift, 0x5fa130 has two more cases for units whose unit flag word (+0x20) carries 0x4000; that flag is not
  identified yet.
- 0x47f9f0 reads the owner's shared-control bit alone, and the box filter calls it with no other alliance test.
  `G_UnitCanControl` also asks that the viewer treat the owner as a passive ally, and takes the advanced-control bit
  without the basic one. Whether retail's other callers add either test is not checked yet.

## Tests

`games/warcraft-3/game/tests/t_selection_retail.c` drives the real `select` command with own, allied, shared-control,
enemy and neutral passive units: boxes, clicks, Shift-clicks and Shift-boxes.
`games/warcraft-3/game/tests/t_selection_box_structures.c` covers boxes of structures against a recall of mixed
buildings. `client_input.marquee_submits_*` and `client_input.shift_marquee_*` check the commands a drag and a
Shift-drag send. `t_shared_control_direction.c` grants shared control one way only and checks that the grantee
commands, box-selects, sees green and (with advanced control) spends and sees Team Resources, and that the granting
owner gets none of that over the grantee's units. `t_subgroup_orders.c` gives right-click, Stop and a Move target
click the word and checks that only the focused type takes the order; `client_screen.ctrl_adds_subgroup_*` and the
minimap Smart test in `cl_input.c` check the words the client sends. `t_selection_prefs.c` has the box without workers,
and `client_input.a_drag_box_says_which_modifiers_are_held` the word Ctrl adds.

```bash
tools/oww.py test wc3-engine 'wc3_selection_*'
tools/oww.py test wc3-engine 'wc3_selection_*' --roc
tools/oww.py test wc3-engine 'wc3_shared_control_direction.*'
```
