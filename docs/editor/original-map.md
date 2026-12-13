# The original map, kept once

Part of the [map editor](../editor.md) and its [shell](shell.md). The editor saves in place with no question, as
World Editor does (owner decision, 2026-12-06), and [its backup](backup.md) is the file of before the last save
only: the second Ctrl+S on a downloaded map lost the map as it came.

The first time a save (Ctrl+S, or Save As onto a file that is there) writes over a map the editor did not write, the
file is copied beside it once as `<name>.orig.w3x` (or `.orig.w3m`): `Footmen.w3x` keeps `Footmen.orig.w3x`. No
later save touches that file. **Beyond World Editor 1.29.2**, which keeps nothing; decided with the game-design
skill's `guidance-and-feedback.md` (error prevention and "undo beats confirm": the save stays promptless, and the
original is one rename away).

- **"Did not write"** needs no mark in the map. A file the editor creates (Save As to a new name, New Map's first
  save) is remembered for the run (`ED_ORIG_MINE` of them), so saving it again keeps no original. A file with a
  `.bak` beside it was saved over before, by this editor, so its original is gone already and a copy now would be
  no original: none is made.
- **The game lists it.** `.orig` goes before the extension, so the original plays and opens as a map of its own
  (the `.bak` does not: its name ends in `.bak`).
- **A copy, not a rename,** with the backup's copy (`Ed_BackupCopy`). One that does not write stops the save: World
  Editor's error (`WESTRING_ERROR_CANTSAVE`) with the original's path, and the map's file is not touched.
- **Not for test-play,** whose copy in `Maps\Test` is written from the document each time.
- **Limit.** A map the editor wrote in an earlier run and never saved over then (no `.bak`) is taken as foreign
  once: its first save in a later run keeps it as `.orig`.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_orig.c`, `ed_orig.h` | `Ed_Orig`: the rule above, the files created this run |
| `games/warcraft-3/editor/ed_backup.c` | `Ed_BackupCopy`, the byte copy both use |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Write` calls `Ed_Orig`, then `Ed_Backup`, for Save and Save As |

- **Checks.** `editor.first_save_over_a_foreign_map_keeps_it_once_as_orig` in `make test-commands`
  (`games/warcraft-3/tests/test_editor_orig.c`): a map put into the user's folder from outside, saved after an
  edit, leaves `.orig` with the bytes it came with; a second save leaves `.orig` as it was; Ctrl+Shift+S writes a
  new file and leaves the map it came from; that new map, saved again, keeps no `.orig`.
