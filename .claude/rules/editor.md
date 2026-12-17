---
paths:
  - "editor/**"
  - "games/warcraft-3/editor/**"
  - "games/warcraft-3/tests/test_editor*"
  - "docs/editor.md"
  - "docs/editor/**"
---

# The map editor

## What the owner decided

Keep the [modern pure-C platform](../../docs/editor/platform.md) in editor/ (themes, docking, commands,
palette, undo, documents and widgets). No WC3 types, MPQs or WESTRING keys there. Register domain modules
in games/warcraft-3/editor/. World Editor data drives strings, schemas, icons and brushes. Modern layout
supersedes fixed dialogs. Launch libeditor via the Editor preview pill. Save in place without prompting.

## Boundaries

- Use only editorImport_t and editorExport_t in client/editor.h. Never reach server or game directly.
  Test-play starts a separate openwarcraft3 on the saved map.
- Share schema-driven map codecs in games/warcraft-3/common/ with one file-shaped struct, reader and
  writer per format. Preserve unknown files byte for byte.
- All edits are undoable map document commands. Draw editor overlays above the renderer without
  mutating its inputs.

## A feature adds files, it does not grow the hubs

Add `ed_<feature>.c` and .h (auto-discovered). Only hook/include lines in ed_local.h, ed_main.c and ed_ui.c.
Give each feature `docs/editor/<feature>.md` and a row under its milestone in the
[Pages table](../../docs/editor.md). This generates navigation via tools/mkdocs_editor_nav.py.
Skip mkdocs.yml and reading-map rows for these feature pages.

## Tests

Use `games/warcraft-3/tests/test_editor_<feature>.c` and `oww test commands 'editor_<feature>.*'`.
Test the edit and round-trip via game readers. Use distinct synthetic ROC and TFT World Editor fixture
values under `games/warcraft-3/tests/resources-src/`. Assert missing keys/sections are logged. Compare same-size windows
against World Editor 1.29.2.

## Running it against retail maps

Never save over install maps. Ctrl+S writes in place. Copy first, open the copy and Save As there.
Use a scratch home for tool-built shots (`oww shot --home build/pr-home ...`).
