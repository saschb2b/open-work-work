# Recent maps

Part of the [map editor](../editor.md) and its [shell](shell.md). The map saved a minute ago is the one opened
next, and it was the hardest to reach: Open listed every map the game can start, the install's two hundred first,
and the user's own folder somewhere among them by path.

| Where | What it shows |
|---|---|
| The File menu | Below its items, the last eight maps opened or saved under a name, the most recent first. A click opens one, with the question about unsaved changes first, as Open asks it |
| Open's list | The recent maps first, in the same order; then the maps of the user's own `Maps` folder; then the install's and the archives', as the game lists them. The filter keeps that order among what matches |

A map that was deleted since stays in the list and says so when it is opened ("The file could not be opened.").

## What World Editor does, and what is the editor's own

World Editor 1.29.2 lists its last maps at the foot of the File menu, and opens a map with Windows' file dialog,
which starts in the folder used last. **Unmeasured**: this is from memory of World Editor, not from a capture, and
none of its data files names the list: `WorldEditStrings.txt` has no text for it and `WorldEditLayout.txt` no
entry, so how many maps it keeps and how it writes them (a number before each, the whole path) is not known here.
The editor shows eight, each as its game path, without a number. Open's list is the editor's own window (a filter field over the map paths the game can start), so its order is the
editor's own too.

No text of the editor's own is drawn: a row is the map's path.

## How it is built

`ed_recent.c`, with one line each in `Ed_Init` (`Ed_RecentLoad`), `Ed_Open` and `Ed_SaveAs` (`Ed_RecentAdd`), the
File menu (`Ed_RecentMenu`) and `Ed_OpenDialog` (`Ed_RecentOrder`).

- **Where the list is kept.** In the cvars `ed_recent_0` to `ed_recent_7` of the user's `config.cfg`. The editor
  reaches cvars for writing only through the console, so it sets them with `seta` lines and writes the config at
  once with `writeconfig`: the editor's host writes none when it closes. A run with `com_frame_limit` (a test, a
  shot) sets the cvars and leaves the config file alone.
- **A path with a backslash.** The console reads `\\` inside quotes as one backslash and `\"` as a quote, so a map
  path is written with each doubled.
- **Two lists in one frame.** `InsertText` puts a line before what waits in the command buffer, so two lists made
  in the same frame reach the console newest first and the config keeps the older until the next map is opened
  (the TODO in `Ed_RecentStore`). The list in memory, which the menu and Open show, is right.
- **The user's folder.** A listed map is a game path (`Maps\Mine\A.w3x`). `FS_LoosePath` gives the file it is read
  from; it is the user's when that file lies below the folder `FS_UserMapPath` saves a map path's `Maps` into.
  Slashes of either kind and letters of either case compare equal, because the two paths come from different joins
  of the same folders.
- **The menu's height** is its items' and the recent rows' together; the rows are Nuklear menu items, so they
  close the menu and take the pointer as the items above them do.

## Checks

`tools/oww.py test commands 'editor.recent_maps*'` (`test_editor_recent.c`), in Reign of Chaos and The Frozen
Throne: the map the editor starts with is the first recent map; saved under a name in the user's folder, that name
is and the map second, in the cvars and in the File menu; a click on the second opens it and makes it first;
Open's list begins with the two; nine more maps push both out (the list holds eight), and of the maps with
`Pathing` in their path the user's folder's then comes before the archive's.
