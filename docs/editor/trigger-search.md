# Trigger Editor: search, the function picker and trigger text

Part of the [map editor](../editor.md), milestone M6 (extending [the Trigger Editor](triggers.md) and
[its GUI functions](trigger-functions.md)).

A retail map has hundreds of triggers and the function list has hundreds of entries. World Editor offers a tree to
scroll and two drop-downs (category, then function); the editor adds a filter over the tree and replaces the
drop-downs with one search field over a ranked list, as UE5's searchable action menu does.

## The tree's filter

A field at the top of the tree (`OWWSTRING_TRIG_FILTER`) shows only the triggers whose name holds the typed text,
case aside, in their categories, opened; a category whose own name holds it shows all of its triggers. Empty, the
tree is whole again, its categories as they were opened or shut. It matches whole substrings (`Ed_TrigHolds`), not
scattered letters: a filter hides rows, so a loose match would hide nothing.

## The function picker

New Event, New Condition, New Action and a double-click on a function open the function dialog with a search field
(`OWWSTRING_TRIG_PICK`) over every function of that kind in the edition's `UI\TriggerData.txt`:

- Each row is the function's name in World Editor's list: the first line of its `UI\TriggerStrings.txt` entry after
  its category's name (`[TriggerCategories]`, unless the category's third field says it stands bare), or its key
  where the file has no line.
- Typing ranks the rows by `Edp_FuzzyScore` (the Command Palette's and the Outliner's) over the name, the words (the
  entry's second line, "Nach ~Time Sekunden") and the key, best first; the best match is chosen as the text changes,
  Up and Down move the choice, a click chooses a row, and the parameters below follow the chosen function.
- **A new function goes after the chosen row** of the same kind in the trigger's list. It went to the end: in a long
  trigger the new action landed far from the row the user worked at. With no row of that kind chosen, it goes last
  among its kind, as before.

## Trigger text

A parameter's value in the trigger's function list is shown as World Editor shows it (`Ed_TrigValueText`):

| Value | Shown |
|---|---|
| `TRIGSTR_001` | war3map.wts's string 1; a key the map lacks shows as it is |
| `gg_rct_Spawn_Area`, `gg_cam_`, `gg_trg_` | the region's, camera's or trigger's own name and `WESTRING_GENVAR_SUFFIX`: "Spawn Area <gen>" |
| `gg_unit_hfoo_0001`, `gg_dest_` | the object's name and its number: "Footman 0001 <gen>" |

The name is found by making each object's global again (`W3_VarName`) and comparing, so it keeps its spaces.
`WESTRING_GENVAR_SUFFIX` is `" <gen>"` with its leading space; the strings reader trims it, so the space is put
back (marked HACK in `ed_trigtext.c`). **TODO:** an object id parameter (`hfoo`) still shows its id; World Editor
shows the unit's name.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_trigsearch.c`, `ed_trigsearch.h` | The tree's filter, the search field, the picker's ranked list |
| `games/warcraft-3/editor/ed_trigfuncs.c` | The function dialog with the picker; where a new function goes |
| `games/warcraft-3/editor/ed_trigtext.c`, `ed_trigtext.h` | A parameter's value in words |

**Checks.** `editor_trigpicker.*` (a search chooses DisplayTextToForce, which goes after the chosen action),
`editor_trigtext.*` (strings, regions, cameras, triggers, units, and what shows as it is), `editor_trigfuncs.*`
(the picker's search for an event and a condition) and `editor_trigrefs.*` (the tree's filter); ROC and TFT.
