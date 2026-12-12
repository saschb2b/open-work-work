# Turning triggers off and deleting them for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

A new map comes with World Editor's Melee Initialization trigger, which gives each player a town hall and workers and
ends the game when a player has no buildings left. A map that is not a melee game (a scene, an RPG, a scripted
cinematic) has to switch it off. The bridge could add triggers and set their code (`ed_trig_new`, `ed_trig_code`)
but not disable or delete one, so an agent had to overwrite Melee Initialization with an empty custom script.
`ed_trig_set` and `ed_trig_delete` do what the Trigger Editor's context menu does, each one undoable edit.

| Command | Arguments | What it does |
|---|---|---|
| `ed_trig_set` | `<trigger_idx> <enabled\|initially> <0\|1>` | Turns the trigger's Enabled or Initially On off or on; replies `trigger N enabled=0` |
| `ed_trig_delete` | `<trigger_idx>` | Deletes the trigger; replies `deleted trigger N` |

The index is the one `ed_trig_list` gives (`trigger N cat=... name="..."`); a delete moves the triggers after it up
by one, so list again before the next index.

```text
ed_trig_list                 // trigger 0 ... name="Melee Initialization"
ed_trig_set 0 enabled 0      // the map no longer plays as a melee game
```

- **Enabled** off leaves the trigger out of war3map.j: its `InitTrig_` function is neither written nor called, as
  World Editor does. **Initially On** off writes the trigger but disables it at map start (`DisableTrigger`), so a
  script can turn it on later.
- A custom-text trigger has no Initially On, as in World Editor, and a comment row has neither flag: both are refused.
  A set that changes nothing is no edit.
- A custom-text trigger needs its `InitTrig_<name>` function before the map saves (`ed_trig_code`): one made with
  `ed_trig_new <name> <cat> 1` is empty until then, and the save refuses the script.

## Code

`games/warcraft-3/editor/ed_ai_trig.c` takes the words; `Ed_TrigSetFlag` and `Ed_TrigDeleteAt` in `ed_trigger.c`
make the edit through the Trigger Editor's own `Ed_TrigToggle` and `Ed_TrigDelete`, so the history, the window and
the saved files are the same as after a click.

## Checks

`editor_ai_trig_set.ed_trig_set_and_ed_trig_delete_edit_triggers_undoably`
(`games/warcraft-3/tests/test_editor_ai_trig_set.c`, `tools/oww.py test commands 'editor_ai_trig_set.*'`), in Reign of
Chaos and The Frozen Throne: flags off and on and a delete, one edit each; the refusals; the saved war3map.j with
and without the disabled trigger; undo and redo of all of it.
