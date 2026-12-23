# Item Keys

The number pad uses the items of the selected Hero ([#2961](https://github.com/saschb2b/open-work-work/issues/2961)).
Measured in 1.29.2 with `tools/parity/probes/input-number-pad.j`, `input-no-control.j` and `input-potion-aim.j`.

| Pad key, NumLock on | Slot (`UnitItemInSlot`) |
|---|---|
| 7, 8 | 0, 1 |
| 4, 5 | 2, 3 |
| 1, 2 | 4, 5 |
| 0, 3, 6, 9 | none |

The keys stand as the slots do. A key is a click on the slot: an item that needs a target opens its cursor, and Escape
puts the cursor away with nothing spent. 1.29.2 cannot move them. Here a player can, for a keyboard without a number
pad: the Hotkeys page's [Items and army](hotkey-editor.md#items-and-army).

## When a key uses nothing

| Case in 1.29.2 | Result |
|---|---|
| NumLock off, or Shift held | The pad is the arrow keys around it: 4, 6, 8 and 2 scroll the camera |
| Ctrl, Alt or Ctrl+Shift held | Nothing |
| Two Heroes selected | Only the subgroup in focus uses its item; Tab moves the focus |
| A shop selected, the Hero beside it | Nothing. The panel shows the Hero's items dimmed |
| A unit without the items selected | Nothing |
| An ally's Hero selected | Nothing |
| A Footman with the human Backpack, which carries but cannot use | Nothing |
| Chat open | The digit goes into the line |
| Game Menu open, or the map's `PauseGame` | Nothing, also not later |
| The script holds control | Nothing ([below](#while-the-script-holds-control)) |

## While a command waits for its target

A Mountain King opens Storm Bolt's crosshair, an item is used, then the player clicks an enemy
(`tools/parity/probes/input-potion-aim.j`, [#3302](https://github.com/saschb2b/open-work-work/issues/3302)):

| Item in 1.29.2 | Result |
|---|---|
| A Potion of Healing by its key | It is drunk and the crosshair stays: the click throws the bolt. Under Attack's crosshair the click attacks |
| The same at full life | Refused as ever, and the crosshair stays |
| The potion by its key, then Escape | The crosshair is gone: the click selects |
| A Wand of Negation by its key | The wand's crosshair takes the spell's place: the click uses the wand |
| The potion by a click on its slot | The spell takes the item for its target and refuses it (`Noitem`). Nothing is drunk and the crosshair stays |

So here a key is not a click on the slot. Ours does the same by key (`wc3_potion_while_aiming.*`); a click on the slot
still drinks the potion, as its key does, and leaves the crosshair. Not measured: the click under Attack, Move and the
other crosshairs.

## Where it lives

- `CL_EventKey` (`client/cl_input.c`) turns a key event into a key code. SDL names a pad key by its place, whatever
  NumLock says, so this function reads NumLock and Shift from the event. The digits are `K_KP_0` to `K_KP_9`, `KP_0` to
  `KP_9` in a `bind`. They are never the plain digits, which recall groups
  ([#2761](https://github.com/saschb2b/open-work-work/issues/2761)).
- A pad key comes up as the key it went down as. Shift let go before the pad's 4 would otherwise leave the camera
  scrolling.
- `config.cfg` binds the six keys to `cmd inventory 0` to `5`. A saved config keeps its own binds and gets these new ones.
- `CMD_Inventory` refuses while a shop is selected. The panel offers no click there, but the key sends the command itself.
- macOS has no NumLock, so the pad always has digits there.

Not checked on Windows: with NumLock on, Windows hides a held Shift from the program while a pad key goes down, so SDL may
report a plain digit. Shift with a pad key would then use the item instead of scrolling.

## While the script holds control

In 1.29.2 no key plays under `EnableUserControl(false)`, in cinematic mode, or under `ShowInterface(false, 0)` with
control still on. Hold's H, F1, F8, Tab, a group's digit, Space, the arrow keys, the number pad and a right click all did
nothing in each of the three, and everything in the control run.

`G_ControlRefuses` (`core/g_pause.c`) drops such commands on the server. It uses the list a multiplayer pause refuses
(`play_commands`), plus the camera jumps. Escape passes as `cancel` or `button CmdCancel`, because it skips the cutscene.
The menus, chat and the Message Log pass too; 1.29.2 is not measured for them.

## Tests

`client_input.number_pad_*`, `client_windows.an_edit_box_keeps_the_number_pads_digits`, `keys.number_pad_digits_have_names`,
`wc3_item_keys.*`, `wc3_control_lock.*`, `wc3_potion_while_aiming.*`. The scene against 1.29.2:

```sh
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-number-pad.j tools/parity/probes/input-number-pad.txt
```

Stage s2 is the Wand of Negation, which [asks for a point](item-aims.md) (#2995). Stage s8 also checks that the script's
[pause ends](pause-and-modal-ui.md#time-semantics) (#2994).
