# The army key

One key selects a player's whole army, as F2 does in StarCraft II
([#2964](https://github.com/saschb2b/open-work-work/issues/2964)). Neither 1.29.2 nor Reforged has it. It has **no key
from the start**: a player chooses one on the Hotkeys page of Options under "Items and army"
([hotkey editor](hotkey-editor.md#items-and-army)), or writes `bind ALT+S "cmd selectarmy"`. Without that nothing
changes.

Code: `G_SelectArmy` and `G_UnitIsArmy` in `games/warcraft-3/game/player/select_army.c`, the command `cmd selectarmy` in
`player/g_commands.c`. Tests: `python3 tools/oww.py test wc3-engine 'wc3_select_army.*'` (`t_select_army.c`).

## Who belongs to it

| Taken | Left out |
|---|---|
| Heroes, summoned units, Militia | workers, also idle ones |
| every own unit that walks and has a weapon or mana | buildings, wards |
| Goblin Sappers, who have neither | illusions, units in training, units inside a transport |
| | a Ghoul that gathers lumber, as long as it does |
| | Zeppelins, transport ships and Shades: no weapon, no mana |
| | an ally's units, also with shared control: his army is his to lead |

## How it selects

- The army takes the place of the selection, in the panel's order: Heroes first, then by priority and level
  (`G_CompareSelectionOrder`). The camera stays.
- One selection holds 24 units, or 12 ([selection limit](selection-limit.md)). A larger army comes in parts: each press
  selects the next part, and after the last the first again. A press after any other selection begins with the first.
- Without an army a press leaves the selection as it is, as F8 does without an idle worker.
- It works under the pause's rules like F1 to F8, and a replay shows it as any other selection.

## Why so

Decided with the `game-design` skill, since there is nothing to measure:

- **Unbound.** Players ask for it and others object that it takes the skill out of leading an army. Whoever does not
  want it never meets it, and no key is taken from what a player has bound (`input-prompts.md`; the design system's
  [keyboard page](../../design/behaviors/keyboard-and-hotkeys.md)).
- **Parts instead of a random 24.** A key that silently left units out would lie about what it selected
  (`guidance-and-feedback.md`). A second press answers "and the others?".
- **No second key for casters or ranged units.** Control groups and the subgroup key (Tab) do that already.
