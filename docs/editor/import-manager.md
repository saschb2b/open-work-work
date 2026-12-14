# Import Manager

Part of the [map editor](../editor.md).

World Editor 1.29.2's Import Manager, from the Module menu (F12): the files a map carries beyond its own, listed in
`war3map.imp` and stored in the map's archive. The game reads them from the map before its own data, so a file
imported under a path the game already has replaces that file while the map plays. The [Sound Editor](sound-editor.md)
lists the imported sounds.

## What it does

| Command | Menu | What happens |
|---|---|---|
| Import File | File | Asks for a file on disk and puts it into the map as `war3mapImported\<name>` |
| Export File | File | Asks for a path on disk and writes the chosen file there |
| Modify File Properties (Enter, double click) | Edit | The properties dialog: name, type, size, the full path, "use custom path", how many of the map's files use it |
| Delete File (Delete) | Edit | Asks, naming how often the file is used, then takes the file and its entry out |

The list shows each file's name, type, size in KB and full path; the bar below it counts the files and their size
(`WESTRING_IM_INFOBAR`). Every change is one edit: Undo takes an import back, file and entry, and Redo brings it
again. A save writes the files into the archive with `war3map.imp`. An imported model, texture or sound is used by
the editor at once, before the save ([imported assets](imported-assets.md)).

**The path.** A file without a custom path lies below `war3mapImported\` and its entry holds the rest of the path with
flag 8; with "use custom path" the field becomes editable, the path is written whole and the flag is 13 (maps of older
editors hold 5 and 10, which read the same; [the codecs](codecs.md)). Changing the path moves the file in the archive.
A path the archive already holds, an empty one or one of 260 bytes or more is refused with World Editor's message
(`WESTRING_ERROR_IMPORTALREADYEXISTS`, `WESTRING_ERROR_IMPORTFILENAMETOOLONG`) and nothing changes.

**Where the window comes from.** The texts are `WESTRING_MODULE_IMPORT`, `WESTRING_MENU_IM_*`, `WESTRING_IMP_*`,
`WESTRING_IMPORTPROPS*` and `WESTRING_IMP_TYPE_*` of `UI\WorldEditStrings.txt`; the properties dialog is
`[ImportDialog]` of `UI\WorldEditLayout.txt`, the info bar's height `[ImportManager]`'s `InfoBarH`. Which menu holds
which command is `WESTRING_WECOMMAND_IM_*`'s "File - Import File ..." wording. A missing key or section is logged and
the key shown.

## What differs from World Editor

- **A typed path instead of Windows' file dialog.** Import and Export ask for the disk path in a `[StringDialog]`,
  as the editor's Save As does.
- **Not built:** Import Files (a folder), Export All Files, Replace File. `WESTRING_MENU_IM_*` names them.
- **Uses** counts the map's sounds, its loading screen model, the object data's text fields and the script's string
  literals that name the file (`W3_ImportUses`), and Edit > Find Uses lists them as Console rows
  ([Find Uses](import-uses.md)). World Editor counts but does not list; its exact rules are in its code.
- **A preview under the list**: an image's thumbnail and size, a sound's Play, format and length
  ([preview](import-preview.md)). World Editor has none.
- **TODO, not compared with World Editor:** the type by extension (`mdx`, `mdl` models; `blp`, `tga` images; `wav`,
  `mp3` sounds; `ai`, `wai`, `txt`, `pld`), a second file of the same name (refused here), the list's column widths
  (a Windows list view's), the keys Enter and Delete.

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/common/w3_imports.c`, `w3_imports.h` | `W3_ImportAdd`, `W3_ImportMove`, `W3_ImportRemove` on the map document: the entry and the archive's file together; `W3_ImportName` (an entry's archive path), `W3_ImportUses` |
| `games/warcraft-3/editor/ed_import.c`, `ed_import.h` | The window, its menus, the dialogs |
| `games/warcraft-3/editor/ed_module.c`, `ed_module.h` | What a module window shares with the Sound Editor: the window between toolbar and status bar, its menu bar and keys, tree rows, the Yes/No question, the path prompt |
| `games/warcraft-3/editor/ed_filecmd.c`, `ed_filecmd.h` | `CMD_FILES`, the edit of whole map files: each file's bytes before and after, or its absence; a save after one packs a new archive |
| `tools/maptool_imports.inc` | `maptool -imports`: lists a map's imports and whether the archive holds them; `-set file=`, `path=`, `sound=1`, `region=N` import a file and make its sound |

## Checks

- `editor.import_manager_imports_moves_deletes_and_exports_a_file` (`games/warcraft-3/tests/test_editor_import.c`),
  in both editions with fixture strings and layout no retail file has: imports a WAV from disk, undoes and redoes
  it, saves and reads the saved archive back (the entry's flag and path, the file's bytes), sets a custom path (the
  file moves, flag 13) and undoes that, deletes the file after the question and undoes that, exports it to disk, and
  gets World Editor's message for a disk file that is not there.
  `editor.imports_refuse_a_taken_or_overlong_path` covers the refusals.
- `process_map_launch.sound_*` (`games/warcraft-3/tests/test_map_launch_sound.c`) launches `Maps/Launch-sound.w3m`
  and `.w3x`, built by `maptool -imports` from New Map's map: the game reads `war3mapImported\Horn.wav`, which only
  the map holds, and a file the map lacks is not found.
