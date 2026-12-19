# Selecting Items And Destructables

A click on an item on the ground or on a barrel selects it, so the player can read what it is (#3068). Units have
their own page, [Click And Box Selection Rules](selection-rules.md). What an item's hit points and death do is in
[Item Life, Death And Attacks On Items](item-life.md).

## What 1.29.2 does

Measured with `tools/parity/probes/input-select-widget.j` and `input-select-widget-box.j`, compared picture by picture.

| The player | 1.29.2 |
|---|---|
| clicks an item or a barrel | selects it alone, in the place of the units that were selected |
| Shift-clicks one | the same; Shift adds nothing |
| clicks or Shift-clicks a unit while one is selected | selects the unit alone |
| double-clicks one | selects it, not the others of its kind |
| clicks a tree or the ground | keeps the selection |
| right-clicks or presses Escape while one is selected | nothing: it takes no order and stays selected |
| presses Ctrl+1 while one is selected | stores nothing in the group |
| drags a box over units and items | the units, by [the rules for units](selection-rules.md#the-rules) |
| drags a box over items and barrels only | one of them, the nearest to the middle of the box |

It stops being selected when the item dies or is picked up, or when the barrel breaks.

| Shown | 1.29.2 |
|---|---|
| ring | yellow, as under a neutral unit. Every item's is as wide as a Footman's (72), whatever `selSize` says (0, 80 and 120 measured). A destructable's is its `selcircsize`, without the scale it was placed with |
| portrait | the item's model, or the destructable's `portraitmodel` |
| panel | the name in white. Below it an item's description in gold, with `\|n`, colour codes and line breaks at 0.188 of the screen. A barrel shows its name alone, also when it is hurt |
| hit points | none, for neither |
| command card | empty |
| inventory | covered, as for a unit without one |

## Where it lives

- `games/warcraft-3/game/player/widget_selection.c` owns the rules. The selection is the view's bit in
  `edict_t.selected`, as a unit's is, so the ring needs nothing new on the wire or in a save. `G_IsEntitySelected`
  leaves items and destructables out: no code that walks the selected units (orders, groups, the command card, what a
  script reads) meets one.
- A tree in front does not shield an item ([Through a tree](selection-and-control.md#through-a-tree)).
- `G_WidgetTakesPointer` says what the pointer finds at all: an item in the world that is not dead, or a living
  destructable of the `debris` target type, in sight. `G_CustomizeEntity` uses it for the name under the pointer.
  `G_WidgetCanBeSelected` adds the `selectable` column, which ROC's table does not have.
- `CMD_Select` selects the first item or destructable the client named when the command named no unit.
- `G_UpdateClientSelections` drops one that is gone, in the pass it makes over the selected units each frame.
- `games/warcraft-3/game/hud/hud_widget.c` writes the panel (`SimpleInfoPanelItemDetail`) and the portrait.
  `BlzSetItemName` and the other text natives refresh it (`RefreshItemTextPanels`).
- `R_EntitiesInRect` lists scenery nearest to the middle of the box first. It gives no more than a list: the game
  picks from it.
- `W3_SelectionRadius` in `games/warcraft-3/common/w3_models.c` gives an item's ring, in the game and the editor.

## Tests

`oww test wc3-engine 'wc3_widget_selection.*'`, the box order in `oww test renderer-view`, the editor's ring in
`oww test commands`.

## Open

- A box over an item and a barrel: 1.29.2 keeps the kind the growing box touched first, also when one of the other
  kind is nearer to the middle. Ours takes the nearest of both kinds.
- The sound of the click was not measured.
