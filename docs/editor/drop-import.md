# Dropping files onto the editor

Part of the [map editor](../editor.md).

World Editor 1.29.2 takes no drop: every import goes through the [Import Manager](import-manager.md)'s Import File, one
file at a time. Here, as in UE5's Content Browser and Unity's Project window, files dragged from the system's file
manager onto the editor's window are imported into the open map:

- **Any file but a map** joins the map under `war3mapImported\<name>`, as Import File puts it. **A folder** joins as
  the Import Manager's Import Files takes it: its files under `war3mapImported\`, a subfolder's at their path below the
  folder ([folders](import-manager.md#folders)), and the toast counts the files in it. Every file of one drop
  is **one entry of the history**: one Undo takes the whole drop back, one Redo brings it again. The Import Manager
  opens on the files, the status bar and a toast say "Imported 3 of 3 dropped files".
- **A refused file** (one that does not open, a name too long for an archive path, a path the map already holds) is
  left out with World Editor's error on the status bar and in the log (`WESTRING_ERROR_IMPORT*`); the others of the
  drop still join.
- **A map file** (`.w3m`, `.w3x`) opens through the [Start panel](start-page.md)'s way: copied into the user's `Maps`
  folder when it lies outside the game's folders, then opened. A drop with a map and other files opens the map and
  imports nothing; the log names each file left out.
- **No map open, or a dialog up:** nothing is imported; the log says why.

The decision follows the game-design skill's `guidance-and-feedback.md` ("undo beats confirm"): a drop acts at once,
with no question, because one Undo takes it back.

## How it works

SDL sends a drop as `SDL_DROPBEGIN`, one `SDL_DROPFILE` per file and `SDL_DROPCOMPLETE`. The host (`client/cl_editor.c`)
frees each path after the event, so `ed_dropfile.c` copies them until the drop completes and then takes them
together: a map opens through `Ed_StartFile`, other paths go through `Ed_ImportTree` (`ed_import_files.c`: a folder
is walked, each file goes through the Import Manager's `Ed_ImportDisk`, one `CMD_FILES` edit each, `ed_filecmd.c`) inside one batch (`Ed_BatchBegin`, `Ed_BatchClose`, `ed_batch.c`), which
puts the edits into the history as one `CMD_GROUP`. An `SDL_DROPFILE` outside a begin and a complete (a host or a test
that pushes one alone) is a drop of one file. The imported files draw and play at once
([imported assets](imported-assets.md)).

## What differs from World Editor

- World Editor has no drop; the texts of the toast and of a refused drop are the editor's own (`ed_dropfile.h`).
- An imported `BTN` icon without its disabled art is offered one ([disabled icons](disabled-icons.md)).

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_dropfile.c`, `ed_dropfile.h` | SDL's drop events, a drop's files taken together, the batch |
| `games/warcraft-3/editor/ed_import.c` | `Ed_ImportDisk`: a disk file into the map, as Import File puts it |
| `games/warcraft-3/editor/ed_import_files.c` | `Ed_ImportTree`: a dropped folder, as Import Files takes it |
| `games/warcraft-3/editor/ed_main.c` | The hook line: the window's events to `Ed_DropEvent` first |

## Checks

- `editor_dropimport.three_dropped_files_are_one_undo_step` (`games/warcraft-3/tests/test_editor_dropimport.c`): SDL's
  events for a drop of three files on the generated launch map import all three with their `war3map.imp` entries as one
  entry of the history; one Ctrl+Z takes the three back, one Ctrl+Y brings them again.
- `editor_dropimport.a_file_dropped_without_a_map_is_refused`: the status bar says why.
- `editor_import_files.a_folder_joins_is_replaced_into_and_exported_whole` (`test_editor_import_files.c`): a dropped
  folder joins with its subfolder's paths.
- `editor.start_panel_lists_recent_maps_and_opens_a_downloaded_map` (`test_editor_start.c`): a dropped map still opens.
