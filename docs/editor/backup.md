# A backup on every save

Part of the [map editor](../editor.md), its [shell](shell.md).

Before Save (Ctrl+S) or Save As writes over a map file, the editor copies the file as it was beside it, under the
map's whole name with `.bak` after it: `MyMap.w3x` leaves `MyMap.w3x.bak`. A save that went wrong, or one made a
minute too early, costs one save, not the map: rename the backup to get the map of before the last save.

**Beyond World Editor 1.29.2**, which keeps no backup. Its 1.31 writes a backup file with each save, and JassNewGen
kept a folder of them; this is the first usability item of the saving list in the editor's research (2026-12-06).
It adds no text and no control: World Editor's window is unchanged.

- **One backup per map,** the file of before the last save; the save before that is gone. The map as it came is
  kept apart, once, as [`<name>.orig.w3x`](original-map.md). A first save of a new
  name has nothing to keep and leaves none.
- **A copy, not a rename.** The map's own file stays in place until the save replaces it, so a save that fails
  after the backup leaves the map as it was.
- **A backup that does not write stops the save.** The status bar shows World Editor's error
  (`WESTRING_ERROR_CANTSAVE`) with the backup's path, the log says why, and the map's file is not touched.
- **`ed_backup 0`** saves without a backup (default `1`; a cvar, so `+set ed_backup 0` on the command line or a
  line in the config file).
- **Not for test-play.** Its copy in `Maps\Test` is written again from the document with each test.
- **The game does not list a backup.** The map list takes `.w3m` and `.w3x` names only.
- **Save over an install's map.** The editor saves in place as World Editor does (owner decision, 2026-12-06), so
  the backup lands beside the map in the install's folder. It is the one copy of the map as it was.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_backup.c`, `ed_backup.h` | `Ed_Backup`: the copy to `<file>.bak`, the `ed_backup` cvar |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Write` calls it for Save and Save As, not for test-play's copy |

- **Checks.** `editor.a_save_keeps_the_file_it_replaces_as_a_backup` in `make test-commands`
  (`games/warcraft-3/tests/test_editor_backup.c`), on the Codec maps of both editions through Ctrl+S: a first save
  leaves no backup; after an edit the backup is the first save byte for byte and the map's file another; after a
  second edit it is the second save; with `ed_backup 0` it stays as it was; with a folder in the backup's place the
  save does not happen, the file is untouched and the status bar shows the error; test-play twice leaves no backup
  in `Maps\Test`.
- **Not yet.** Several generations (JassNewGen's numbered folder), and a timed autosave of unsaved work.
