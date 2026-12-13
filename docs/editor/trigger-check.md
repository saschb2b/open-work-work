# Trigger Editor: triggers the script cannot be written from

Part of the [map editor](../editor.md), milestone M6 (extending [the Trigger Editor](triggers.md) and
[the script check](script.md)).

The script generator has World Editor's form for most GUI functions, not for all
([the GUI functions](trigger-functions.md)): a map whose changed triggers do not all fit keeps its old `war3map.j`,
and the changes do not play. That used to be one line on stderr at the save. The check names every function that
keeps the triggers out, where the user works, and asks before a save or a test runs the old script.

## What it shows

- **The tree marks the trigger.** A red `!` (`OWWSTRING_TRIGCHECK_MARK`) after the name of each enabled GUI trigger
  with a function the generator refuses; the mark's tooltip is the reason, "Condition 1: OperatorCompareInteger has an
  unset parameter" (the place in `OWWSTRING_TRIG_EVENT`/`_CONDITION`/`_ACTION` words, then
  `W3_JassGuiFits`' reason without its "trigger NAME's" opening).
- **Save, Save As and Test Map ask first.** With problems and triggers changed since the script was last written
  (`Ed_TrigStale`), `Ed_ScriptReady` stops with the question `OWWSTRING_TRIGCHECK_TITLE`: how many functions
  (`OWWSTRING_TRIGCHECK_SAVE` or `_TEST`), the list of them, Yes and No (Escape is No). A row closes the question
  and opens the Trigger Editor at the function. Yes goes on with what was stopped: Test Map, a save, or a Save As at
  the path it was given (`Ed_TrigCheckSaveAs`, set by `Ed_SaveAs`, so the agent's `ed_saveas` saves there too, not at
  the map's old path), then Open, New or Exit if one waited for the save.
- **It asks once per point of the history** (`ed.doc.done` and the triggers' `edits`). A second Ctrl+S, or the
  agent's second `ed_save`/`ed_saveas`, saves without asking, and a question still up closes.
- **The Console gets a row per function** (`OWWSTRING_TRIGCHECK_ROW`, "Trigger Spawn, Condition 1: ..."), a click on
  it opens the function (`Ed_ConsoleLogAt` with `Ed_TrigGoto`), and the count (`OWWSTRING_TRIGCHECK_STATUS`), also on
  the status bar.
- **Validate Map Triggers answers when the check passes**: a green toast and Console row
  `OWWSTRING_VALIDATE_PASSED`, or, while changed triggers do not reach the script, the warning and the rows. World
  Editor's data has no string for a passing check.
- **The triggers stay changed** until a whole script is written from them (`Ed_MapScriptSave` calls
  `Ed_TrigWritten` only then). It used to clear the flag whatever happened, so the next save neither tried again nor
  said anything.

## Script errors name their trigger

A script error row in ScriptErrorDialog is the message, the symbol (`jass_checkname`'s name: "Symbol nicht
deklariert: NoSuchFunction") and where the line comes from: "Trigger Broken, line 2" for a custom-text trigger,
"Custom Script Code, line 12" for the map's header code, "Trigger Spawn" for a GUI trigger's generated part. OK on
such a row opens that trigger in the Trigger Editor; on a line outside any trigger it shows the script window at
the line, as before.

`Ed_ScriptPlaces` (`ed_scripterr.c`) finds the places in one pass over `war3map.j` with the generator's markers:

| Marker | What it opens or closes |
|---|---|
| `//*  Custom Script Code` | the header code, starting two lines on (after the header's closing rule) |
| `// Trigger: NAME` | the trigger named NAME; its text starts after the next `//====` rule (the comment's end) |
| `//*  Triggers`, `function InitCustomTriggers `, `function RunInitializationTriggers ` | closes what is open |

A custom-text trigger's text and the header code are written as they are, so line N inside them is line N of the
text; a rule inside them closes nothing.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_trigcheck.c`, `ed_trigcheck.h` | The problems (cached on the triggers' `gen` and `edits`), the tree's mark, the Console rows, the question before a save or test |
| `games/warcraft-3/editor/ed_scripterr.c`, `ed_scripterr.h` | A script line's trigger or header-code line; Validate's answer when the check passes |
| `games/warcraft-3/editor/ed_console.c` | `Ed_ConsoleLogAt`: a row with a link, a click calls it |
| `games/warcraft-3/editor/ed_script.c`, `ed_doc.c`, `ed_mapscript.c` | The hook before a save or test, the rows with their place, Save As's path, the stale flag |

**Checks.** `editor_trigcheck.*` (`games/warcraft-3/tests/test_editor_trigcheck.c`, ROC and TFT): the mark, the
question and its rows, a row opening the function, a second save going on, Yes saving at Save As's path, Validate's
warning and its passing answer, and a script error's "Trigger Broken, line 2". `editor.script_errors_*`
(`test_editor_script.c`) has the symbol in the row.
