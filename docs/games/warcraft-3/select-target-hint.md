# The "Select Target" hint

While a command waits for its target, Warcraft III 1.29.2 writes "Select Target" on the command error line: gold, left
aligned above the portrait ([where](quest-and-message-log-ui.md)). The words are `SELECTTARGET` of
`UI\FrameDef\GlobalStrings.fdf`, which a map can replace in `war3mapSkin.txt` `[FrameDef]`. Open Work Work left the
line empty.

## What 1.29.2 does

Measured on Lost Temple with `tools/parity/probes/input-target-hint.j` and its script, real keys and clicks.

| Waiting for a target | Hint |
|---|---|
| Move, Attack, Patrol, Attack Ground, Rally | yes |
| Repair, Gather, a Zeppelin's Load | yes |
| Holy Light, Heal, Blizzard, Mass Teleport | yes |
| An item's use (Staff of Teleportation), an item picked up from the inventory | yes |
| Placing a building (Farm), an Ancient's Root | no |
| The signal pointer, also over a waiting Attack | no |

- **How long:** it is there 0.15 s after the key and still there 12 s later, without fading. It goes with the mode: a
  click that gives the order or Escape takes it away at once. A click with Shift held keeps the mode and the hint
  until Shift is released.
- **An error takes its place.** A refused click ("Must target a building or a mechanical unit.") replaces it. The
  error shows for its own time (still there after 8.4 s, gone after 11 s) and the hint does not come back, though the
  mode still waits. Escape takes a younger error off the line at once too.
- **The signal pointer** hides the hint. The first Escape ends the signal, and the waiting Attack shows its hint again.
- **The menu (F10)** hides it while it is open. After the menu both the mode and the hint are back.
- It is no game message: the messages above it do not move, and the Message Log does not get it.

## How ours does it

`G_UpdateCommandError` (`hud/hud_command_error.c`) runs once a server frame for each player. It compares the open target
mode with the last frame's and writes the line only when that changes, through the layout layer the error line already
has. `S_TargetModePlacesBuilding` leaves out the buildings. An error that comes in the same frame as the end of the mode
belongs to the refused order and stays.

**Still different:** the hint stays on the dimmed screen behind the open menu, because no server frame runs during the
pause. Not measured: a shop's Select User.

## Commands

```sh
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-target-hint.j \
    tools/parity/probes/input-target-hint.txt --side retail     # shots in build/parity/input-target-hint/
python3 tools/oww.py test wc3-engine 'wc3_target_hint.*'
```
