# Minimap clicks

What the two mouse buttons do on the minimap in 1.29.2, measured on Lost Temple with real mouse input on 2026-12-18
([#2901](https://github.com/saschb2b/open-work-work/issues/2901)).

| Mode | Left button | Right button |
|---|---|---|
| Nothing waits for a target | the view goes there | the selection's order (Smart) |
| Move, Attack, Patrol, Rally, a spell with a point target | the order or spell at that point, the view stays | the view goes there, the mode stays |
| The same with Shift held | queues the order, the mode stays | not measured |
| Holy Light, Repair, Gather (they want a unit) | an error line, the view and the mode stay | the view goes there, the mode stays |
| Placing a building | the view goes there, the mode stays | the same |
| An item picked up from the inventory | the mode ends, the item stays with the Hero, the view stays | the view goes there, the mode stays |
| The signal cursor | a signal | the mode ends, the view stays |

In the world the right button still cancels a waiting order. The view moves as the right button goes down and does not
follow when it is dragged.

The error lines are `Targetunit` ("Must target a unit with this action."), `Targetrepair` ("Must target a building or a
mechanical unit.") and `Targgetresources` ("Must target resources.") of `Units\CommandStrings.txt`. A ground click in
the world gives the same line.

## How ours does it

- **Left button:** `UI_UpdateCursorPresentation` sets `CURSOR_INPUT_MINIMAP_POINT` in every target mode that does not
  place a building (`S_TargetModePlacesBuilding`). `CL_TryMinimapClick` then sends `point X Y` with the held modifiers.
- **Right button:** the client adds the word `minimap` to `smartpoint X Y`. `minimap_look` (`world/g_minimap.c`) moves
  the view when a target, a building or a dragged item waits, and otherwise leaves the command to Smart.

Until 2026-12-18 the right button cancelled the mode, and Move, Attack and Patrol ignored the left button: the view
moved instead.

## Still different

- Ours moves the view when the right button is released.
- With an item picked up, a left click moves the view.
- A Ghoul's, a Wisp's and an Acolyte's harvest and Load give no error line for a click on the ground. Theirs were not
  measured.

## Tests

`wc3_minimap_targeting.*`, `wc3_cursor.*`, `client_input.minimap_*`.
