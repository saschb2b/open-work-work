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

## Small windows

A 1280x720 window at 150% is 853x480 editor pixels, and at 200% 640x360 (#1343). There the top bar ran past the
window's edge ("Searc"), the Outliner's list ran under the Minimap with no whole row, the Inspector could not
scroll to its Focus button, and the status bar and Object Editor values were cut mid-letter. World Editor has no
such layout to copy, so the calls below come from the `game-design` skill's interface reference
(`references/interface/interface.md`): text keeps its size (the readability floor), and what folds away is only
what has another way in, the Command Palette (`Ctrl+K`), which holds `ws.*`, `view.theme`, `dock.*` and `panel.*`.

| Part | When the room runs out |
|---|---|
| Top bar (`Ed_MenuBar`, `ed_ui.c`) | The menus stay. The search field shrinks to its glass and `Ctrl+K` chip (`Edp_SearchTriggerMinWidth`), then the Light/Dark pill goes, then the workspace pills go |
| Toolbar (`Ed_ChromeDocks`, `ed_chrome.c`) | The Outliner, Inspector and Console toggles go together when they do not fit beside the tools |
| Left dock (`ed_miniwin.c`, `ed_outliner.c`) | The Outliner keeps its head and `ED_OUT_MIN_ROWS` whole rows (`Ed_OutlinerMinHeight`); the Minimap takes what is left, down to `ED_MINI_MIN`, then folds to its title by itself and opens again when there is room |
| Outliner list | As tall as the whole rows that fit below its head; it scrolls |
| Inspector | Scrolls (it had `NK_WINDOW_NO_SCROLLBAR`) |
| Status bar (`Ed_StatusBar`, `ed_status.c`) | No cell below 0; the line about the selection, the last error and the map's line each end in "..." |
| Property labels, Object Editor values | End in "..." (`Edp_Elide`, `Edp_LabelElided` in `editor/edp_elide.c`) |

`Edp_Elide` keeps a text that fits as it is and otherwise backs over whole UTF-8 characters until the rest and
"..." fit; a multi-line text is always cut at its first line. The full text is still in the Inspector, the
Object Editor's own field and the tooltip where the widget has one.

## How it is built

- `Ed_Tooltip` (`ed_fit.c`) is what every tooltip of the editor calls in place of `nk_tooltip`. Nuklear's
  `nk_tooltip_offset` takes a corner and an offset: `NK_TOP_LEFT` with the style's offset (12, 12) is `nk_tooltip`
  itself; `NK_TOP_RIGHT` with the x offset negated puts the tooltip's right corner left of the pointer. The width
  compared with the window's is Nuklear's own for a tooltip: the text's, twice the popup's padding and border.
  It opens nothing while another window lies over the caller's at the pointer: Nuklear gives the pointer to one
  window (`nk_context.active`, the test `nk_widget_is_hovered` makes), and a caller that tested only the rectangle
  under the pointer once opened its tooltip over a module window docked on top of the Trigger Editor (#1643).
- `Ed_TabsGrow` (`ed_props.c`) is what the tabs' texts, each with `ED_TAB_PAD` beside it, are wider than
  `Tabs_Size`; `Ed_PropsFrame` opens the dialog that much wider and `Ed_Tabs` draws the frame so.

## Checks

`tools/oww.py test commands 'editor.tooltips_and*'` (`test_editor_fit.c`), in Reign of Chaos and The Frozen Throne:
the pointer rests on the image drawn furthest right and the tooltip's text lies inside the window; Map Properties
draws its five tabs' whole texts in one row, none into the next, the last ending inside the dialog.

`tools/oww.py test commands 'editor.a_small_window*'` (`test_editor_small_window.c`), at 1280x720 and `ed_scale`
1.5 and 2: every text of the top bar, the toolbar and the status bar lies inside the window and its cell without
running into the next; the status line is whole or ends in "..."; the Outliner ends above the Minimap with at
least `ED_OUT_MIN_ROWS` whole rows; the Inspector scrolled to its end shows Focus whole; an upgrade's long
requirement value in the Object Editor ends in "..." inside its cell.
