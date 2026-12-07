# Object Editor: a text with colour codes, previewed

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md);
the window itself is the [Object Editor](object-editor.md)'s page.

A tooltip, a name or a description holds the game's codes: `|cffffcc00Level 2|r|nRestores mana.` World Editor
1.29.2 shows such a text as its source, in the value dialog and in the field list; what the game draws from it is
seen by starting the map. While a text with a `|` is edited in the Object Editor's value dialog, this editor shows
under the dialog what the game draws, and follows the typing. **This goes beyond World Editor 1.29.2** (its later
versions, from 1.31, preview a tooltip in their own way). The preview has no text of its own and takes no key.

| Code | What the preview does, as the game's font code (`renderer/r_font.c`) |
|---|---|
| `\|c` and eight hex digits, `AARRGGBB` | The colour of what follows. The alpha is ignored: maps write `\|c00rrggbb` everywhere and the game shows it |
| `\|r` | Back to the text's own colour, white |
| `\|n` | A new line |
| `\|C`, `\|R`, `\|N` | The same |
| A code not whole (`\|cff12`), a `\|` alone | Drawn as text, as while it is typed |

- **Where.** A window as wide as the value dialog directly under it, light text on near black as the game's
  tooltip is, so a colour picked for the game reads as it will there. A word that does not fit its line begins the
  next.
- **When.** Only for a text field (a name, a tooltip, a description) whose text in the dialog holds a `|`. A number,
  a choice and a text without a code have none.
- **Not the game's font or box.** The preview draws with the editor's font, so where a line breaks differs from the
  game's tooltip, whose width and font are the HUD's. **TODO:** the field list still shows the source.

## Code and test

`ed_object_tip.c`: `Ed_ObjTipFrame`, called by `ed_object_ui.c` after the dialog; it gives the keyboard back to the
dialog, because Nuklear makes a window the active one when it first begins it (the text field stopped taking typed
text with the first `|`). `games/warcraft-3/tests/test_editor_object_tip.c` types a text with codes into the fixture
Footman's name in both editions and reads the colours and places drawn:
`tools/oww.py test commands 'editor.object_editor_previews*'`.
