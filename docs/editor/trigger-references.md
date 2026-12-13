# Trigger Editor: Find References and the variables' uses

Part of the [map editor](../editor.md), milestone M6 (extending [the Trigger Editor](triggers.md) and
[its variables](trigger-variables.md)).

Every use of a name in the open map's triggers, as UE5's Find References lists them for a Blueprint, and the
Variables dialog built on it: a variable's use count, a rename that rewrites its uses, and a delete that says who
still uses it. World Editor 1.29.2 has the delete's question and nothing else of this.

## What a name is

| Typed | Found as |
|---|---|
| a global variable, `Gold` or `udg_Gold` | a `WTG_VARIABLE` parameter `Gold`, and the word `udg_Gold` in custom text, the custom script code and the JASS string parameters (Custom Script's line) |
| a generated global, `gg_rct_Spawn`, `gg_trg_Spawn`, `gg_unit_hfoo_0001` | the parameter, and the word in the texts |
| an object id, `hfoo` or `'hfoo'` | the parameter `hfoo`, and `'hfoo'` in the texts |
| a preset or a GUI function, `OperatorIntEqual`, `MeleeStartingAI` | the parameter or the function, nested calls and array indices included |

A name is matched as a whole word. Each place is one row: a GUI trigger's top-level function ("Condition 1: ..."
in the trigger text's words) or a text's line ("Line 2: set udg_Gold = udg_Gold + 1"), with how often it is used
there.

## Where it shows

- **The References tab** of the bottom dock (`wc3.references`, beside the Console): a field for the name
  (`OWWSTRING_REFS_HINT`), the count (`OWWSTRING_REFS_COUNT`: "Uses: 3, places: 2", `_NONE`; the editor's strings avoid plurals a count
  would get wrong), and the rows grouped by
  trigger. A row opens the Trigger Editor at the trigger and the function (`Ed_TrigGoto`).
- **Find References** (`OWWSTRING_REFS_FIND`) in the tree's context menu looks up the chosen trigger's `gg_trg_`
  global, and in the Variables dialog's toolbar the chosen variable.
- **The Variables dialog** has a filter field (`OWWSTRING_VARS_FILTER`) and a Uses column (`OWWSTRING_VARS_USES`,
  counted for every variable once per change of the triggers).
- **Rename rewrites the uses.** Changing a variable's name in Edit Variable rewrites every `WTG_VARIABLE` parameter
  and every `udg_<old>` word of the texts in the same undoable edit; the status bar and the Console say how many
  (`OWWSTRING_VARS_RENAMED`). A string parameter that only holds the name as text, not as `udg_`, is left.
- **Delete asks while the variable is used**, as World Editor does: `WESTRING_WARNING_DISABLEVARIABLETRIGGERS` (its
  `%s` the name, `|n` a line break) with the uses listed under it. Yes deletes it and disables each GUI statement
  (event, condition or action; not a nested call) that used it, in the same edit, and logs
  `WESTRING_WARNING_TRIGFUNCSDISABLED` with a row per place to the Console. Custom text keeps its `udg_<name>`: World
  Editor does not touch it either, and the script check then names it. No keeps the variable.

## Entry points for other modules

`Ed_TrigRefsFind(name)` fills the References tab and brings it to the front; `Ed_TrigGoto(trig, func)` opens the
Trigger Editor at a trigger (`ED_TRIG_ROOT` for the custom script code) and a top-level function (-1 for none).
The Command Palette's search (`ed_search.c`) chooses a trigger or a category with `Ed_TrigReveal(sel)` (its category
opened, the tree scrolled to it) and a variable with `Ed_TrigVarsChoose(var)` (`ed_trigvars.h`: the Variables dialog
up on it); `test_editor_trigreveal.c` picks both through Ctrl+K.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_trigrefs.c`, `ed_trigrefs.h` | The walk (find, rename, disable), the use counts, the References panel, `Ed_TrigGoto` |
| `games/warcraft-3/editor/ed_trigvaruse.c`, `ed_trigvaruse.h` | The Variables dialog's filter, Uses column, Find References, the delete's question and the rename's note |
| `games/warcraft-3/editor/ed_trigvars.c` | The hooks: rename before the commit, the question before a delete |
| `games/warcraft-3/editor/ed_workspace.c` | The panel registered in the dock |

**Checks.** `editor_trigrefs.*` (`games/warcraft-3/tests/test_editor_trigrefs.c`, ROC and TFT): both names of a
variable find a GUI condition and a custom-text line with two uses; the References tab lists them and a row opens
the trigger; the tree's filter; a rename through Edit Variable rewrites every use and the saved `war3map.j` has
them; the delete's question and Yes disabling the condition, undone in one step.
