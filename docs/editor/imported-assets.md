# Imported assets

Part of the [map editor](../editor.md).

The game mounts a map's archive in front of its data, so a model, texture or sound the map imports (under
`war3mapImported\`, or under a path the data has, which it then replaces) is what the game draws and plays. The editor
reads the open map the same way: an imported model draws in the viewport, an imported texture shows on the models
that name it, and the [Sound Editor](sound-editor.md)'s Play plays an imported sound. It does so at once after an
[Import Manager](import-manager.md) import, a change of the file's path, a delete, an undo or a redo, and before the
map is saved.

## How it works

The editor holds the open map in memory (`w3MapDoc_t`), unsaved imports among its files, so nothing on disk has them.
`editorImport_t.FS_SetOverlay` (version 12) hands the engine a function that answers a file name with the open map's
bytes. The engine's `FS_ReadFile` and `FS_FileExists` ask it before every mounted archive, so the renderer, the mixer
and the editor's own reads all see the map first, as the game does. The overlay is a generic "read these files first"
hook in `common/`; which files it answers is the editor's business (`ed_assets.c`):

- **Files the map holds as bytes:** imports and every file no codec decodes. A decoded file (`war3map.w3e` and the
  rest) is left to the renderer's own updates (`UpdateMapFile`), because its bytes are what it was read as and an
  edit makes them stale. An empty file is a protector's placeholder, which the game passes over too.
- **The renderer's scoped name.** A registered map makes the renderer try `<map path>\<file>` before the plain name
  (`R_AssetCandidates`); the overlay answers that name too, for the path the map was registered under, so the
  renderer never reads the stale copy of the saved archive.
- **Caches.** The renderer caches models and textures by name, missing ones too, and the mixer caches decoded sounds.
  `editorImport_t.FS_Changed` lets them go for one name (`refExport_t.ForgetFile`, `S_ForgetFile`): every edit of
  whole files (`ed_filecmd.c`, which the Import Manager and the Sound Editor make, and their undo and redo) calls it
  for each raw file it touched and resolves the placements' models again, so the next frame draws the file as it now
  is. When a map comes or goes (open, close, a tab's switch) every raw file of it is let go, so the next map neither
  draws this one's imports nor a game-data model cached under a name it imports.
- **What stays valid.** `ForgetFile` only drops the name: a model or texture handed out before stays allocated for
  its holder. An unnamed model leaves at the next registration boundary once released (`R_FreeUnusedModels`), an
  unnamed texture at shutdown. A sound still playing is ended before its samples are freed.

A file the map no longer holds falls back to the game data, or to World Editor's InvalidModel with the log line
`editor: XNon's model ... does not load; World Editor's InvalidModel stands in` ([models](models.md)) and a Console row
that opens the type ([broken asset paths](asset-check.md)).

## What differs from World Editor

- **TODO:** an icon (`Art`) the Object Editor and the palettes have already drawn keeps its old picture after its
  file changes, until the editor starts again: their buttons keep the texture they loaded first.
- **Not built** (issue #543): a model turntable in the Import Manager. "Used" counts object data and script strings
  ([Find Uses](import-uses.md)); a broken path is drawn red and Check Map Assets lists them
  ([broken asset paths](asset-check.md)); an image or sound is previewed under the list and an icon imported over a
  data path draws at once ([preview](import-preview.md)).

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_assets.c`, `ed_assets.h` | The overlay over the open map, the forgetting on an edit, an open and a close |
| `common/common.c` | `FS_SetOverlay`, asked by `FS_ReadFile` and `FS_FileExists` before the archives |
| `renderer/r_main.c`, `r_model.c`, `r_texture.c` | `R_ForgetFile` (`refExport_t.ForgetFile`): `R_ForgetModel`, `R_ForgetTexture` over every candidate name |
| `sound/s_sound.c` | `S_ForgetFile`: a decoded sound let go, its channels ended first |
| `client/cl_editor.c` | The host: `FS_SetOverlay` and `FS_Changed` (renderer and mixer) into `editorImport_t` |

## Checks

- `editor_assets.draws_and_plays_the_open_maps_imports` (`games/warcraft-3/tests/test_editor_assets.c`), in both
  editions, on `Maps\Editor\Imported.w3m` and `.w3x` (the pathing maps with `Post.mdx` imported under XNon's model path
  `Doodads\Test\Flower.mdx`, which the data lacks, and `war3mapImported\Horn.wav`, built by `maptool -imports` in
  `games/warcraft-3/game.mk`): XNon draws the imported model, the mixer's reader and the renderer's scoped name read
  the map's bytes, and once the editor closes neither file is found.
- `editor_assets.an_import_draws_at_once_and_its_delete_falls_back`, on the plain pathing maps: XNon shows
  InvalidModel, an import under its path draws it at once, other bytes under that path load the model again, a move
  below `war3mapImported\` falls back and Undo brings it back, and a delete falls back with the log line.
