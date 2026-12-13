# Trigger Editor: GUI function authoring and JASS code generation

Extends the Trigger Editor (`ed_trigfuncs.c`, `ed_trigfuncs.h`) and script generator (`w3_jassgen_trig.c`) so mapmakers
can author GUI Events, Conditions, and Actions directly in the Trigger Editor and generate valid Warcraft III JASS for
them on save:

- **GUI JASS generation (`w3_jassgen_trig.c`):**
  - **Events:** Every enabled `WTG_EVENT` other than `MapInitializationEvent` emits `call <ScriptName>( gg_trg_<var>, ... )`
    inside `InitTrig_<var>`.
  - **Conditions:** Triggers with enabled `WTG_CONDITION` entries emit `Trig_<var>_Conditions` and register it with
    `TriggerAddCondition`, supporting `OperatorCompare*` comparisons, `AndMultiple`, `OrMultiple`, and general condition
    calls.
  - **Actions & blocks:** Emits parameterized actions (including `CommentString`, `CustomScriptCode`, `SetVariable`,
    `IfThenElseMultiple`, `ForLoopAMultiple`, `ForLoopBMultiple`, and standard calls), skips disabled functions cleanly,
    and formats `WTG_PRESET` (`[TriggerParams]`), `WTG_VARIABLE` (`udg_*` / `gg_*` with optional array index),
    `WTG_FUNCTION` nested calls (including `OperatorInt`/`OperatorReal`/`OperatorString`), and typed literals (quoted
    strings, `'raw4'` object codes, raw `scriptcode`, numbers).
  - **Nested functions:** filters, `GetBooleanAnd`/`GetBooleanOr` operands, `code` parameters and the blocks' bodies
    and conditions are functions of their own, written by `w3_jassgen_nest.c` with World Editor's names and order
    ([the nested functions](trigger-callbacks.md)).
  - **`W3_JassTriggersFit`:** Accepts every GUI trigger construct handled by the generator and refuses triggers with
    unset parameters (`WTG_UNSET`), unknown presets, `WaitForCondition`'s `boolexpr` or a callback in an array index,
    so maps using unsupported constructs keep their existing `war3map.j` intact.
- **GUI function authoring (`ed_trigfuncs.c`, `ed_trigfuncs.h`):**
  - Adds World Editor's **New Event**, **New Condition**, and **New Action** toolbar buttons (`ToolBarIcon_SE_New*` in
    `[WorldEditArt]`, `WESTRING_TOOLBAR_SE_*` tooltips) to the Trigger Editor window.
  - Makes top-level Event/Condition/Action rows selectable, editable on double-click, and manageable via a right-click
    context menu (`WESTRING_FUNCLIST_CM_*`: New Event/Condition/Action, Enable Function, Delete).
  - Opens a data-driven function & parameter dialog populated from `UI\TriggerData.txt` (`[TriggerCategories]`,
    `[TriggerEvents]`/`Conditions`/`Actions`, `_Defaults`, `[TriggerParams]`), `UI\TriggerStrings.txt`, and the map's
    global variables (`edt.t.vars`). Every change commits as one undoable `CMD_TRIGGERS` edit. The function is chosen
    in a searchable list, and a new one goes after the chosen row ([search](trigger-search.md)).
  - **OK keeps what the dialog cannot show.** The dialog shows a parameter as its type and value only. On an
    existing function, a parameter left as it was keeps its nested call and array index, and the same function keeps
    the functions nested in it (an If's branches, a loop's actions). Choosing another value or function replaces
    them. Before, OK rebuilt the function from the shown values, so an unchanged "Set A[M] = (Units in R)" was saved as
    "Set A = GetUnitsInRectAll" and an If lost its body (`editor_trigedit_keep.*`, `test_editor_trigedit_keep.c`).
    Editing a nested call or an index in the dialog is not built: a parameter is a preset, a variable or a value.

| Code | What it holds |
| --- | --- |
| `games/warcraft-3/common/w3_jassgen_trig.c` | A trigger's section around its functions, and `W3_JassTriggersFit` |
| `games/warcraft-3/common/w3_jassgen_nest.c` | GUI Event/Condition/Action/Parameter/Block JASS generation and the nested functions |
| `games/warcraft-3/editor/ed_trigfuncs.c`, `ed_trigfuncs.h` | Toolbar buttons, selectable function rows, context menu, and function/parameter editor dialog |
| `games/warcraft-3/editor/ed_trigger.c`, `ed_trigger_ui.c` | String/icon loading, toolbar & function-list integration, dialog dispatch |

**Checks.** `editor_trigfuncs.jassgen_emits_events_conditions_actions_and_blocks` and
`editor_trigfuncs.author_gui_event_and_condition_into_saved_script` (`games/warcraft-3/tests/test_editor_trigfuncs.c`,
both RoC and TFT fixtures).
