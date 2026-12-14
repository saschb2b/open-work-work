# Cut, copy and paste

Part of the [map editor](../editor.md).

Edit > Cut, Copy and Paste for placed doodads, destructables, units and items: what the clipboard holds, how a paste
is put down, and what of it is World Editor's data and what is not measured. It works on the
[selection](selection.md) and makes its edits with that page's `CMD_GROUP`.

![Eighteen trees pasted beside the forest they were copied from, the pointer carrying the next copy](../images/editor-paste.jpg)

## What a map maker does

| Input | What it does |
|---|---|
| Edit > Copy (`WESTRING_MENU_COPY`), Ctrl+C, the toolbar's Copy | The selected doodads and units go to the clipboard. No edit; the selection stays |
| Edit > Cut (`WESTRING_MENU_CUT`), Ctrl+X, the toolbar's Cut | Copy, then Delete of the selection as one edit ([selection](selection.md#moving-and-deleting-several)) |
| Edit > Paste (`WESTRING_MENU_PASTE`), Ctrl+V, the toolbar's Paste | The pointer carries the clipboard: an outline shows where each object would stand, and the status bar says `WESTRING_PASTEMODE` ("Pasting Objects") |
| Edit > Mirror Paste Horizontally, Vertically (`WESTRING_MENU_PASTE_FLIPH`, `_FLIPV`), Rotate Paste 90 CW, CCW (`_ROTCW`, `_ROTCCW`) | Mirrors or turns the clipboard about its main object, then pastes as Paste does. The change stays on the clipboard: each further item adds to the last (two Rotate 90 CW turn it half round) |
| A left click on the map while pasting | Puts the objects down there as **one edit**, selected. The pointer keeps carrying them: every further click is another copy and another edit |
| Escape | Ends the pasting (and, as always, selects nothing) |

- **Where they land.** The selection's main object (the last one clicked) lands on the ground point under the
  pointer; the others keep their place around it, as in a drag of the selection. Each stands as high over the
  ground at its new place as it stood over the ground where it was copied (a doodad raised 50 units stays raised
  50 units; one on the ground lands on the ground).
- **What a pasted object is.** A copy of the whole record (`W3_CopyRecord`): type, variation, facing, scale, life,
  owner, item drops, inventory, abilities. Only where it stands and its creation number are new: the number is the
  highest of its list and one more, counting up through the paste, so no two objects share one.
- **Mirrored and turned.** The offsets from the main object go through the same 2x2 matrix Symmetry uses
  ([symmetry](symmetry.md)), and so do the facings (`Ed_TurnFacing`): a footman facing east, turned 90 CW, faces
  south. A building, item or start location keeps its facing (`Ed_UnitFixedFacing`, as Symmetry's copies do).
  A mirrored doodad is the same model with its angle mirrored, not a mirror image: a model has no mirrored form. The
  main object's own place does not move, so the paste still lands under the pointer.
- **Terrain.** Under the Terrain palette a selection rectangle also takes the vertices whose ground point it holds
  (the smallest block around them, outlined white on the ground) with the doodads and units in it. Copy keeps the
  vertices whole: height, ground tile, cliff level and tile, water and flags. The objects are then
  measured from the vertex nearest the main object (with no object, the block's middle vertex), and a paste puts that
  vertex on the one nearest the pointer, so the ground lands on the grid and the objects keep their place on it. The
  vertices go down first, each as it was copied (heights are absolute: a raised plateau pasted onto low ground stands
  on cliffs), then the objects over the new ground; vertices that would land off the map are left out. A mirror or
  turn turns the block about the same vertex, so it stays on the grid. Cut copies the vertices and leaves them: a map
  has no empty ground to put in their place. Under any other palette the rectangle takes no vertices.
- **A start location** is pasted only while its player has none on the map (after a cut, that is); a second one
  for the same player is left out and logged, as a player has one start.
- **Undo** takes a whole paste back in one step and names it `WESTRING_UNDO_PASTE_DOODAD` ("Paste Doodads"), or
  `WESTRING_UNDO_PASTE_UNIT` when the clipboard holds only units, `WESTRING_UNDO_PASTE_TERRAIN` ("Paste Terrain")
  when it holds vertices, objects and all. Cut's edit is a delete and is named as one: World
  Editor's strings have no undo name for a cut.
- **When they can run.** Cut and Copy with at least one doodad or unit selected (Copy also with vertices), Paste with something on the
  clipboard; none of them while the Trigger Editor is shown (there Ctrl+C, Ctrl+X and Ctrl+V are the text's). An item
  that cannot run is greyed in the menu and faded in the toolbar.
- **Pasting ends** with Escape, with a brush or a palette object chosen, and when the map closes. The clipboard is
  emptied when the map closes: its records are in the map's file version.

## World Editor

From its data:

- The Edit menu's order (`UI\WorldEditStrings.txt`'s `WESTRING_MENU_*`): Undo, Redo, **Cut, Copy**, Copy As Text,
  **Paste**, Mirror Paste Horizontally and Vertically, Rotate Paste 90 CW and CCW, Clear, Select All, Select All
  Special, Edit Properties. The bold ones are built, and the four mirrored and rotated pastes.
- The toolbar's order (`WESTRING_TOOLBAR_*`, and `[WorldEditArt]`'s `ToolBarIcon_*` in `UI\WorldEditData.txt`): New,
  Open, Save, **Cut, Copy, Paste**, Undo, Redo. The icons are `ToolBarIcon_Cut`, `ToolBarIcon_Copy` and
  `ToolBarIcon_Paste`, the tooltips `WESTRING_TOOLBAR_CUT`, `_COPY` and `_PASTE`.
- The undo names `WESTRING_UNDO_PASTE_DOODAD`, `_UNIT`, `_REGION`, `_CAMERA` and `_TERRAIN`, and
  `WESTRING_PASTEMODE`.
- `WESTRING_WECOMMAND_*` names a bindable command "Other - Cancel Paste": World Editor has a paste mode that is
  cancelled.

**TODO**, from memory of World Editor 1.29.2 and not measured on the retail editor: Ctrl+X, Ctrl+C and Ctrl+V (its
keys are in its accelerator table, not in its data); that the pointer carries the objects and a click puts them
down; that the pasting goes on after a click; that Escape is its Cancel Paste; where it shows `WESTRING_PASTEMODE`
(here: the status bar); how it previews the objects (here: an outline each, the first 256, as the palettes' placing
preview is); which object it puts under the pointer (here: the selection's main one).

**TODO**, not measured either: whether World Editor's mirrored and rotated pastes stay on the clipboard for the next
Paste (here they do, so a turn and a mirror add up) and whether they have keys (here none: its data names none).

**TODO**, not measured either: World Editor's terrain copy (that its Terrain palette's selection takes the vertices,
which of their fields it copies, whether it pastes the objects with them and where it snaps the paste).

Not built: Copy As Text, regions and cameras (`WESTRING_UNDO_PASTE_REGION`, `_CAMERA`), pasting into another map, and the system clipboard. A paste
is not put on the placement grid and its places are not checked against the pathing, as a drag of the selection is
not.

## Scripts

`ed_state` has `clipboard=N`, the objects on the clipboard, and `paste=1` while the pointer carries them
([scripted control](scripted-control.md)). A copy and a paste by script: select (`ed_click`, or a rectangle), `ed_key
ctrl+c`, `ed_key ctrl+v`, `ed_click x y`, `ed_key Escape`.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_clip.c`, `ed_clip.h` | The clipboard (deep copies of the records, each with its offset from the main object and its height over the ground), `Ed_CmdCopy`, `Ed_CmdCut`, `Ed_CmdPaste`, the mirrored and turned pastes (`Ed_CmdPasteFlipH`, `_FlipV`, `_RotCW`, `_RotCCW`), the click that pastes (`Ed_ClipPress`), the outlines (`Ed_DrawPasting`) |
| `ed_clipterrain.c`, `ed_clipterrain.h` | The selected vertices (`Ed_ClipTerrSweep` from `ed_select.c`'s rectangle, its outline), the clipboard's vertices and their pivot, the turns since the copy, the snapped paste as one `CMD_TERRAIN` edit (`Ed_ClipTerrPaste`) and its outline |
| `ed_group.c` | `Ed_GroupRun` with a name: the paste's `CMD_PLACE` edits as one |
| `ed_ui.c` | The seven menu items and three toolbar buttons; Escape; the status bar's `WESTRING_PASTEMODE` |
| `ed_view.c` | A left press goes to `Ed_ClipPress` first; `Ed_DrawPasting` after the selection's boxes |

- **Checks** (`make test-commands`; alone: `tools/oww.py test commands 'editor_clip.*'`).
  `editor_clip.copy_cut_and_paste_put_objects_down_at_the_pointer_as_one_edit` (`test_editor_clip.c`), by mouse and
  keys on the pathing map of each edition: the three toolbar icons (the edition's `[WorldEditArt]` files) are faded
  until there is a selection or a clipboard; Ctrl+C of a doodad and a unit is no edit; Ctrl+V shows the edition's
  `WESTRING_PASTEMODE` and an outline under the pointer; a click puts both down as far apart as they were, the main
  one under the pointer, with the copied type, variation, facing, scale, life and owner and the next creation
  numbers, as one edit the Edit menu names with the edition's `WESTRING_UNDO_PASTE_DOODAD`; one Undo takes both out,
  Redo puts them back; a second click is a second copy; Escape ends it; Ctrl+X removes a unit as one edit and the
  toolbar's Paste brings it back at the pointer; the menu greys Cut and Copy with nothing selected; the saved map
  read through the game's readers has every pasted record.
  `editor_clipturn.mirror_and_rotate_paste_turn_the_clipboard_about_its_main_object` (`test_editor_clipturn.c`),
  by mouse on the pathing map of each edition: two footmen and a building copied, the Edit menu's item by the
  edition's `WESTRING_MENU_PASTE_ROTCW` text starts a paste whose click puts the copies at their offsets turned
  90 degrees clockwise, the footmen facing a quarter turn less and the building as it faced; then
  `WESTRING_MENU_PASTE_FLIPH` mirrors that turned clipboard left and right; Undo takes all back.
  `editor_clipterrain.copy_under_the_terrain_palette_pastes_the_vertices_turned_and_snapped`
  (`test_editor_clipterrain.c`), by mouse and keys on the pathing map of each edition, every vertex's height made
  different: under the Terrain palette a rectangle takes a footman, a doodad and a block of 3 by 2 vertices; Ctrl+C
  copies them; Rotate Paste 90 CW and a click put the block down turned about the footman's vertex, on the vertex
  nearest the pointer, every other vertex as it was, the footman's copy on that vertex facing a quarter turn less; the
  Edit menu's Undo names the edition's `WESTRING_UNDO_PASTE_TERRAIN` and gives every vertex back; under the Doodad
  palette the same rectangle copies no vertices.
