# Building rules with blocks

Open the [Trigger Editor](triggers.md) with **F4** and click **+ New rule**. Try **Gold income** on a new map.
The rule reads from top to bottom.

| Section | What the example does | What to try |
|---|---|---|
| When | Checks every 10 seconds of game time | Click **10** and enter **30** |
| Only if | Checks whether Player 1 has less than 900 gold | Click **900** to change the threshold |
| Then | Adds 100 gold to Player 1 | Click **100** to change the amount |

On Twisted Meadows with the default melee triggers, watch the gold counter go from 500 to 600 on the first
payment. The two player buttons are independent. Change both to pay a different player based on their own gold.
To give everyone a message on payday, choose **+ Action** then **Show a message**, click **Choose Text**
and type the message. **Test Map** runs the map with your edits. On a melee map, adding a custom rule changes
the [melee flag](melee.md).

## Building your own rule

- Start empty, or pick **Welcome message**, **Delayed message** or **Gold income** on an empty rule. Press
  **F2** to rename the selected trigger. You can also select an existing GUI trigger and click **Blocks**.
- Add events with **+ Event**. Any one can start the rule. All enabled **Only if** conditions must pass.
  Leave that section empty to run the actions every time.
- Click a value to edit it. Use **Enter a value** for a number or message, or **Choose a value** for a
  variable or calculation. Search by name or by words in the sentence. Use the up and down keys to select.
  A triangle before parentheses changes the whole calculation. Click inside the parentheses to change one
  part. Create named values in [Variables](trigger-variables.md) first.
- Actions run in the order shown. Use the grip or arrows to move a block within its section. The checkbox
  skips a block and **×** removes it together with its contents. **Undo** restores the whole edit.
- On a Frozen Throne map, **If / Else** and **Repeat actions** have their own indented sections. Use the
  add button on the section you want. A loop's actions travel with it when you move it.
- **List** shows the same trigger with its comment and [function dialog](trigger-functions.md).
  Switching views keeps the rule editable. **Convert to Custom Text** replaces the rule with JASS.
  Maps with only a hand-written script keep the [script window](script.md).

## How it saves

`ed_trigblocks.c` draws the selected `wtgTrigger_t`. The [Better Triggers guide](https://thelazzoro.github.io/BetterTriggersGuide/)
inspired the individually editable parts of a sentence. `W3_TrigPart` reads each quoted phrase and each
`~` parameter in `UI\TriggerStrings.txt` for both views. The new labels and shortcuts come from
`UI\OpenWorkWorkEditStrings.txt`. A shortcut selects an eligible catalog entry. It never writes script text.

`ed_trigpick.c` uses the parameter's declared type in `UI\TriggerData.txt`. Calls have three leading fields
(edition, whether allowed in events, return type). Other functions have only the edition. The picker offers
matching presets, globals, calls and map objects. It keeps object types distinct from integers and checks
typed numbers against the parameter's pair in `_<name>_Limits`. An underscore leaves that end open.
Changing the target of `SetVariable` changes the type of its second input. An incompatible value clears in
the same undo step. A picker closes if the document generation, edit count or selection changes.
The editor draws dialogs after the trigger pane. A picker waits one frame so the click that opened it cannot
also select a row beneath the pointer. The block view scrolls to a newly added block after measuring its
wrapped text and child sections.

`ed_trigbuild.c` builds the function's full argument list, including calls in `_<name>_Defaults`.
Unfilled inputs are `WTG_UNSET` and appear as **Choose** buttons. The existing
[validation and save checks](trigger-check.md) identify incomplete rules. A version 7 branch uses the
[generator's group numbers](trigger-callbacks.md), even when empty. Version 4 uses individual callback inputs.
Each edit goes through `Ed_TrigCommit` into `war3map.wtg` and `war3map.wct`. Saving uses the usual
[script generator](map-script.md). No separate block file or runtime is needed.

Run `python3 tools/oww.py test commands 'editor_trigblocks.*'` to drive the editor, read back its trigger
trees and check the generated `war3map.j` in saved maps.
