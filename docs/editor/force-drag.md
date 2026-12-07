# Dragging a player into a force

Part of the [map editor](../editor.md) and its [Scenario dialog](scenario.md)'s Forces page. World Editor moves a
player between forces by dragging its row in the tree. The editor moved it by two clicks only (the player, then the
force); a drag ended with both rows highlighted and nothing moved.

| What is done | What happens |
|---|---|
| A player's row pressed, the button let go over a force's row | The player joins that force, which becomes the chosen force |
| Let go over the row of a player of another force | The same: the player joins that row's force |
| Let go on its own row (a click) | The player is chosen; a click on a force then moves it, as before |
| Let go anywhere else | Nothing moves; the player stays chosen |

Custom forces must be on (Use Custom Forces), as for the clicks. The move is part of the dialog's one undoable edit.

**Unmeasured**: that World Editor 1.29.2 drags is from memory of it; its data files hold nothing about the tree's
mouse handling, and whether it accepts a drop on a player's row was not captured. TODO: World Editor draws the
dragged row under the pointer and marks the row it would drop on; the editor draws neither.

## How it is built

`Ed_SCTree` (`ed_scen.c`). Nuklear's selectable rows answer the press, not the release, so the press on a player's
row already chooses it (`ed_sc.moving`). `Ed_SCDropped` then asks of each row, with its place taken before it was
drawn (`nk_widget_bounds`): did the left button go up this frame over this row, inside the tree's group, with a
player chosen? The row of the chosen player itself does not count, which is what keeps the click. The move
(`Ed_SCForceClick`, the clicks' own) is made after the tree's rows are drawn, because it changes which rows there
are.

## Checks

`tools/oww.py test commands 'editor.a_player_dragged*'` (`test_editor_forcedrag.c`), in Reign of Chaos and The
Frozen Throne on the pathing maps: a player added, custom forces on, a force added; the player's row dragged onto the
new force's row joins it, dragged onto the row of a player of the first force joins the first, and pressed and let
go on itself stays where it is and chosen. `editor.scenario_pages_edit_the_map_as_one_edit` keeps the two clicks.
