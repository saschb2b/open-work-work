# Click And Box Selection Rules

What a click, a Shift-click and a drag box select, as Warcraft III 1.29.2 decides it. The client sends the units it
hit; `G_SelectRules` in `games/warcraft-3/game/g_select_rules.c` decides the new selection the way retail does.
The relationship, control and visibility tests it uses are in [Unit Selection And Control](selection-and-control.md);
the 12/24 limit is in [Selection Limit](selection-limit.md).

## The rules

"Controllable" means the player owns the unit, or its owner shares control with the player. "Main unit" is the
focused unit of the current selection. A unit and a structure are different kinds.

| The player | Retail 1.29.2 selects |
|---|---|
| clicks any visible unit | that unit alone; a unit the player does not control is selected to inspect it |
| Shift-clicks a selected unit | the selection without it |
| Shift-clicks a controllable unit while the main unit is controllable and of the same kind | the selection plus that unit |
| Shift-clicks anything else | that unit alone: an enemy, ally or neutral unit never joins a group |
| drags a box holding controllable units | the controllable units, own before shared-control ones, up to the limit; structures only when the box holds no controllable unit |
| drags a box holding nothing the player controls | the first unit in it alone, also with Shift |
| Shift-drags a box holding controllable units | the selection plus what the box keeps, when the main unit is controllable and of the same kind; otherwise what the box keeps alone |
| Ctrl-clicks or double-clicks | the visible units of the clicked unit's type, through the box rule (an enemy alone) |

Neutral passive units (shops, critters) follow the rule for any unit the player does not control: one at a time, to
inspect. Shared control makes the ally's units controllable, so they join boxes and Shift-clicks after the player's
own. A box that hits only one unit is a click.

Blizzard's early team-play page said a box over the player's and an ally's units selects only the player's, and
holding Alt selects both. 1.29.2 has no Alt test in this path: shared-control units join after the player's own.
Footmen Frenzy grants no shared control, so a box over allies there selects one of them to inspect.

## How the client asks

| Input | Command |
|---|---|
| click | `select N` |
| Shift-click | `select N queue` |
| drag | `select N N ...` (the hits, own units first) |
| Shift-drag | `select N N ... queue` (the hits only; the game adds them to the selection) |
| Ctrl-click, double-click | `select ANCHOR sametype N N ...` |
| control-group recall, gamepad add/remove | `select N N ...` (the whole new membership) |

Before this, the client merged a Shift-drag into its own copy of the selection and the game kept every unit a box
hit when none was controllable, so a box over an ally's army selected all of it.

## Where retail does it

`Warcraft III.exe` 1.29.2 (image base 0x400000), read through its RTTI vtables:

| Address | What it is |
|---|---|
| 0xe927f0 | `CDragSelectMode` vtable; slot 3 (0x63bd50) takes the left-button release, 0x642010 commits through 0x5f9b40 |
| 0x601410, 0x602c30 | the candidate builder: own and advanced-control units first, then basic shared control, then everyone else, each split by already selected |
| 0x5fff10 | one candidate: the click rule |
| 0x5ffae0 → 0x5fa130 | more candidates: the box filter |
| 0x6009f0 | is the unit a structure |
| 0x47f9f0 | control test: `GetPlayerAlliance(owner, viewer, ALLIANCE_SHARED_CONTROL)`, true for the owner itself |
| 0x83fea0, 0x83fdc0 | Shift held, Ctrl held |

## Not done yet

- A box over controllable structures alone keeps only the first one's type on retail. The client recalls a control
  group through the same `select` command, so narrowing there would split a group of mixed buildings; it needs the
  box told apart from a recall first.
- Without Shift, 0x5fa130 has two more cases for units whose unit flag word (+0x20) carries 0x4000; that flag is not
  identified yet.
- Retail asks whether the unit's owner shares control with the viewer. `G_UnitCanControl` reads the viewer's row of
  the alliance table (`level.alliances[viewer][owner]`), so a one-sided grant works the wrong way round.

## Tests

`games/warcraft-3/game/tests/t_selection_retail.c` drives the real `select` command with own, allied, shared-control,
enemy and neutral passive units: boxes, clicks, Shift-clicks and Shift-boxes. `client_input.shift_marquee_*` checks
the command a Shift-drag sends.

```bash
tools/oww.py test wc3-engine 'wc3_selection_retail.*'
tools/oww.py test wc3-engine 'wc3_selection_retail.*' --roc
```
