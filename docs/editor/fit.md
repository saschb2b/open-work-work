# Texts that fit

Part of the [map editor](../editor.md) and its [shell](shell.md). World Editor's windows are laid out for its own
font (`WorldEditLayout.txt`'s sizes fit MS Sans Serif), and Windows keeps a tooltip on the screen. The editor
draws with a wider font and with Nuklear's tooltip, so some texts were cut. This page lists what is fitted and
what is still cut.

| Text | Was | Now |
|---|---|---|
| A tooltip near the window's right edge (the terrain palette's last button of a row) | Began right of the pointer and ran out of the window: one letter showed | Ends left of the pointer when it would not fit to its right |
| Map Properties' five tabs | Shared `Tabs_Size` evenly when their texts were wider together, each text cut and run into the next | Each as wide as its text; the dialog, its frame and its OK and Cancel are wider by what the tabs need beyond `Tabs_Size` |

The pages inside Map Properties stay where the layout puts them, so a wider dialog has an empty band at its right.
With texts that fit `Tabs_Size` (shorter ones, a narrower font) the dialog is the layout's size, as before.

Still cut (TODO), each drawn by a part with a width of the layout's: the Unit palette's second drop-down
("Nahkamp" for "Nahkampf"), Doodad Properties' "Skalierung (%)" beside its X, the Scenario dialog's and the Object
Editor's own tabs when their texts are long. A tooltip at the window's bottom edge is not moved up: no widget
with a tooltip stands there.

## How it is built

- `Ed_Tooltip` (`ed_fit.c`) is what every tooltip of the editor calls in place of `nk_tooltip`. Nuklear's
  `nk_tooltip_offset` takes a corner and an offset: `NK_TOP_LEFT` with the style's offset (12, 12) is `nk_tooltip`
  itself; `NK_TOP_RIGHT` with the x offset negated puts the tooltip's right corner left of the pointer. The width
  compared with the window's is Nuklear's own for a tooltip: the text's, twice the popup's padding and border.
- `Ed_TabsGrow` (`ed_props.c`) is what the tabs' texts, each with `ED_TAB_PAD` beside it, are wider than
  `Tabs_Size`; `Ed_PropsFrame` opens the dialog that much wider and `Ed_Tabs` draws the frame so.

## Checks

`tools/oww.py test commands 'editor.tooltips_and*'` (`test_editor_fit.c`), in Reign of Chaos and The Frozen Throne:
the pointer rests on the image drawn furthest right and the tooltip's text lies inside the window; Map Properties
draws its five tabs' whole texts in one row, none into the next, the last ending inside the dialog.
