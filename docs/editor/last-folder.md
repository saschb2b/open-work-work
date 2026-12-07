# Open and Save As remember the last folder

Part of the [map editor](../editor.md), its [shell](shell.md).

World Editor 1.29.2 opens and saves maps with Windows' file dialog, which starts in the folder the last one ended in.
The editor's Open and Save As are a field over the game's map paths ([the dialogs](shell.md)); they used to start
empty and below `Maps` every time, so each Open began with typing the folder again and each new map had to be given
its folder by hand. Now each dialog starts where its last one ended, in this run and the next.

| Dialog | Starts with | Remembered when |
|---|---|---|
| Open | the folder the last map was opened from and a separator (`Maps\FrozenThrone\`), as the filter: the list shows that folder's maps, and typing goes on after it (the cursor stands at the end). Empty until a map was opened | OK, Enter or a double click opens a map: `ed_open_folder` |
| Save As, for a map that has no file of its own (one inside the data's archives) | the map's name in the folder the last Save As went to (`Maps\Mine\Map.w3x`); below `Maps` until one did | a Save As saves, the one that answers the save-changes question included: `ed_save_folder` |
| Save As, for a map with a file | the map's own path, as before | |

- **Two folders.** A map opened from the install's `Maps\FrozenThrone` does not make that the folder a new map is
  suggested in: Save As keeps its own.
- **To see every map again** in Open, empty the field (Ctrl+A, then type or Backspace): it is a filter as before.
- **Kept in the user's config.** Both are cvars set with `seta` and written at once (`writeconfig`): the editor's
  host writes no config when it closes, as the game does on quit. A frame-limited run (a test, a shot) leaves the
  config alone, as the game's quit does. `seta ed_open_folder ""` forgets one.
- **The folder is a game path** (`Maps\Mine`), not a disk folder: Save As writes below the user's own `Maps`
  ([saving](shell.md)).
- **Beyond World Editor 1.29.2?** No: it is what Windows' dialog did for it. Item 43 of the editor's usability
  research (HiveWE 0.3 added the same to its dialogs).

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_folder.c`, `ed_folder.h` | `Ed_FolderRemember` (the folder of a path into its cvar, through the console), `Ed_FolderName` (a dialog's field as it opens) |
| `games/warcraft-3/editor/ed_ui.c` | `Ed_CmdOpen`, `Ed_CmdSaveAs`, `Ed_OpenMap` and `Ed_SaveAsNow` call them; `Ed_NameField` puts the cursor after the suggestion |
| `client/cl_editor.c` | Runs the command buffer once more when the editor closes, so the folder of a save made on Exit is kept |

- **Checks.** `editor.open_and_save_as_remember_their_last_folder` in `make test-commands`
  (`games/warcraft-3/tests/test_editor_folder.c`), both editions by keyboard: Open's field empty at first, then
  `Maps\Codec\` with the list filtered to it and a typed letter after it, then the folder of a map opened from
  another one; Save As below `Maps` at first, then in a folder with spaces after a save there; a save does not move
  Open's folder; the folder typed into the Save As that Exit's question opens is remembered though the editor
  closes in that frame; both cvars carry `CVAR_ARCHIVE`.
- **Found on the way.** `nk_edit_focus` makes a field active before it is drawn, so Nuklear's
  `NK_EDIT_GOTO_END_ON_ACTIVATE` never sees an activation and the cursor stays at 0: typing went in before a
  suggested name. `Ed_NameField` sets the cursor itself.
- **Not yet.** A list of recently opened maps in the File menu, as World Editor has; folders as a tree in Open.
