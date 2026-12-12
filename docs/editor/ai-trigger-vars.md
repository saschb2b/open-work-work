# Global variables and the map's script header for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

An agent writes a map's game rules as custom-text triggers (`ed_trig_new <name> <cat> 1`, `ed_trig_code`). Before
these commands it could not give them a global to keep state in, since a World Editor map's globals come only from
the Variable editor (war3map.wtg, written as `udg_<name>`). It also had no place for functions several triggers
share, which World Editor keeps in the map's custom script code (the map's row at the top of the Trigger Editor,
war3map.wct). Each trigger had to carry its own copy. `ed_trig_var` and `ed_trig_header` make both, each one undoable
edit.

| Command | Arguments | What it does |
|---|---|---|
| `ed_trig_var` | `<name> <type> [array_size] [initial_value]` | Makes the global `udg_<name>`, or changes the map's one of that name; replies `variable udg_N type=T array=S value="V"` |
| `ed_trig_header` | `<jass_file>` | Sets the map's custom script code from a file; replies `header code=N bytes` |

```text
ed_trig_var Kills integer 0 0      // integer udg_Kills = 0
ed_trig_var Cooldown real 12       // real array udg_Cooldown, 12 elements
ed_trig_var Store hashtable        // hashtable udg_Store
ed_trig_header lib.j               // function Lib_Damage ... for every trigger
```

- **The type** is a `[TriggerTypes]` key of TriggerData.txt that the data lets a global have (its second field is 1)
  in the map's edition, which is the Variable editor's Type list. An unknown type is refused, and so is a type only
  The Frozen Throne has (such as `hashtable`) in a Reign of Chaos map.
- **The name** must be a JASS name, a letter and then letters, digits or `_`. A name the map already has changes
  that variable instead of making a second one, as the Variable editor's Edit does.
- **An array's size** is 1 to 8192, JASS's array size. A larger one is refused, where the dialog would clamp it.
  0, or no size, makes a plain variable.
- **The initial value** is what the Variable editor's Initial Value field takes, written in `InitGlobals`
  (`set udg_Kills = 0`, and an array's elements in a loop). Without one, a value type starts at its default and a
  handle at `null`.
- **The header** goes into war3map.j after the globals and before the first trigger's functions, so every trigger
  can call its functions. A Reign of Chaos map from World Editor keeps war3map.wct at version 0, which has no custom
  script code, so `ed_trig_header` is refused there.

## Code

`games/warcraft-3/editor/ed_ai_trig.c` takes the words.

- `Ed_TrigSetVar` (`ed_trigvars.c`) fills the Variable editor's form and commits it through the dialog's own
  `Ed_TvCommitEdit`. It checks the name with the dialog's `Ed_TvNameValid` and the type against its `Ed_TvLoadTypes`
  list.
- `Ed_TrigSetHeader` (`ed_trigger.c`) copies the text as `Ed_TrigSetCustomCode` does for a trigger.
- `Ed_AIReadText` (`ed_ai_obj.c`) reads the file for both `ed_trig_code` and `ed_trig_header`.

## Checks

`editor_ai_trig_vars.ed_trig_var_and_ed_trig_header_give_custom_text_globals_and_shared_functions`
(`games/warcraft-3/tests/test_editor_ai_trig_vars.c`, `tools/oww.py test commands 'editor_ai_trig_vars.*'`) runs in
Reign of Chaos and The Frozen Throne. It covers:

- a timer, an integer with a value and a string array, then the integer changed;
- the refusals;
- a header with a custom trigger that calls it and reads the variables;
- `ed_validate`, and the saved war3map.j's declarations, `set udg_Count = 7` and the header's function;
- undo and redo of all of it.
