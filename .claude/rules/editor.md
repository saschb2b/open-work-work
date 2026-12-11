---
paths:
  - "editor/**"
  - "games/warcraft-3/editor/**"
  - "games/warcraft-3/tests/test_editor*"
  - "docs/editor.md"
  - "docs/editor/**"
---

# The map editor

For `games/warcraft-3/editor/` (`libeditor`) and its tests. The target model, the milestones and what is built are
in [docs/editor.md](../../docs/editor.md), with one page per feature in `docs/editor/` (its Pages table lists
them); open only the page of the feature at hand.

## What the owner decided

- **Generalized modern platform in pure C** (2026-12-11, evolving 2026-12-03): the reusable editor platform lives in
  `editor/` (game-neutral: themes, dockable workspace & presets, command registry & `Ctrl+K` Command Palette,
  polymorphic undo history, multi-tab documents, Inspector widgets, toasts, responsive modals). Warcraft III domain
  modules live in `games/warcraft-3/editor/` and register panels/commands on top. World Editor's data
  (`WorldEditStrings.txt`, `WorldEditData.txt`, `*MetaData.slk`, `TriggerData.txt`, `WorldEditUI`) drives localization,
  schemas, brushes and icons; modern UI layout is no longer constrained to `WorldEditLayout.txt` fixed-pixel dialogs.
  `editor/` must never reference Warcraft III types, MPQs or `WESTRING_*` keys ([docs/editor/platform.md](../../docs/editor/platform.md)).
- **One launcher, one executable** (2026-12-02): the editor is a module the game loads. Since 2026-12-06 releases
  carry it as a preview, behind the launcher's Editor pill (docs/editor.md, decision 4).
- **The editor saves in place, as World Editor does** (2026-12-06): no refusal and no prompt over an install map.

## Boundaries

- `libeditor` talks to the engine through `editorImport_t` and `editorExport_t` (`client/editor.h`) and nothing
  else. It never reaches the server or the game module; test-play starts a new `openwarcraft3` process on the saved
  map, so a crash in the game cannot cost unsaved edits.
- The map-file codecs live in `games/warcraft-3/common/` and are shared with the game: one reader and one writer
  over one file-shaped struct, described by a schema table. A file the editor does not understand is kept byte for
  byte and saved back unchanged.
- Every edit is a command on the map document, which is what gives undo and redo. Nothing edits the decoded files
  behind the document's back.
- Overlays (brush circle, selection boxes, region rectangles, the pathing view) are drawn by the editor on top of
  the game's renderer, never by changing what the renderer reads.

## A feature adds files, it does not grow the hubs

- Code: a new `ed_<feature>.c` with its own `ed_<feature>.h` (the makefile takes every `.c` in the folder).
  `ed_local.h` is at the header size limit: it gets the one line that includes or calls the feature, never the
  feature's declarations. The same holds for `ed_main.c` and `ed_ui.c`: a hook line, with the work in the feature's
  file.
- Tests: a new `games/warcraft-3/tests/test_editor_<feature>.c`, found by name. Run it alone with
  `tools/oww.py test commands 'editor_<feature>.*'`.
- Docs: a page of its own, `docs/editor/<feature>.md`, with a row in the Pages table of `docs/editor.md`, under its
  milestone rather than at the end. That row is also the site's menu entry (`tools/mkdocs_editor_nav.py`): no line
  in `mkdocs.yml` and none in `docs/reading-map.md`. Not a new section in a page every other editor change also
  edits.
- When `make lint` reports a file or a function over its size, move code to a new file or split the function.
  Never pack lines, drop comments or join statements to fit.

## Tests

- Test the document (a brush, a placement, an object field), then save and load the result through the game's own
  readers.
- World Editor's data in the fixture archives (`games/warcraft-3/tests/resources-src/`) carries values no retail
  file has, for ROC and TFT, so a test cannot pass on a constant copied into C. A missing key or section is tested
  to be logged.
- Windows are compared with World Editor 1.29.2 by shot, at the same size.

## Running it against retail maps

- **Never save over a map of the install.** 1.29.2's maps are loose files and Ctrl+S saves in place; there is no
  backup of the owner's install. A scripted run copies the map to a scratch folder (or the user folder's `Maps/`)
  first, opens the copy, and uses Save As there.
- Maps a tool builds for a shot go into a scratch home (`tools/oww.py shot --home build/pr-home ...`), not the
  player's own folder.
