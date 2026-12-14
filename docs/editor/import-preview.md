# Import Manager: preview

Part of the [map editor](../editor.md), in the [Import Manager](import-manager.md), and of
[issue #543](https://github.com/saschb2b/open-work-work/issues/543).

World Editor 1.29.2's Import Manager is a list of paths and sizes; what a file looks or sounds like shows only once
a field or a trigger uses it. Here a strip under the list previews the chosen file.

## What a map maker sees

| Chosen | The strip |
|---|---|
| Nothing (an empty list, or the choice undone) | "Choose a file to preview it here." |
| An image (`.blp`, `.tga`) | The texture as large as the strip is high, its sides in the texture's proportions, and "W x H pixels" |
| A sound (`.wav`, `.mp3`) | The Sound Editor's Play and Stop, and its `[SoundPropsDialog]` Format and Length lines |
| A model (`.mdx`, `.mdl`) or any other file | "No preview for this type of file." **TODO:** a model turntable (#543) |

The strip is `ED_IMP_PREVIEW` label rows high (`ed_import.c`); the list takes what is left. A drop or Import File
chooses the file it imported, so the strip shows a dropped file at once.

## How it reads the file

The renderer and the mixer read the open map's files through the editor's overlay
([imported assets](imported-assets.md)), so the preview names a file by its path in the archive
(`war3mapImported\X.blp`, or its custom path) and an import not yet saved draws and plays as a saved one.

- **Image:** `refExport_t.LoadTexture` and `GetTextureSize` every frame (the renderer caches by name).
- **Sound:** `editorImport_t.PlaySound` and `StopSounds`; format and length come from `Ed_SoundDescribe`
  (`ed_sound_props.c`, `W3_SoundFormat` and `W3_SoundLength`), read once per chosen file and again after the file's
  bytes change (`Ed_ImportPreviewForget` from `Ed_AssetChanged`).

## Icons drawn after their file changes

`R_ForgetTexture` takes a changed file's name off its cached texture but keeps the texture for whoever still draws
it. The editor's icon buttons hold a GL name (`edButton_t.gl`), so an icon imported over a path the data has (a
custom `ReplaceableTextures\CommandButtons\BTNFootman.blp`) kept showing the data's picture until the editor started
again. `Ed_AssetChanged` (`ed_assets.c`) now zeroes `gl` of every button whose icon is the changed file (its
extension may be missing): the Unit palette's units and items (`edu.objects`) and Scenario > Techtree's abilities
and upgrades (`eds.abilities`, `eds.upgrades`). Each loads its icon again when next drawn. Icons the Object Editor,
its pickers and the Inspector draw call `LoadTexture` every frame and needed nothing.

## Design decisions

World Editor has no preview, so these were decided with the game-design skill (`interface/guidance-and-feedback.md`:
feedforward, the outcome shown before the maker commits to it, here before a field or trigger names the file):

- **A strip under the list, not a dialog.** Choosing rows one after another previews each, with no window to close.
- **The Sound Editor's words.** Play, Stop, Format and Length are World Editor's strings of the same edition, so the
  preview reads as the Sound Editor does.
- **Size in pixels for an image.** An icon must be 64 x 64 for a command card; the size answers the common question.

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_import_preview.c`, `ed_import_preview.h` | The strip: image, sound, the lines for none and for no preview (`OWWSTRING_IMPORTPREVIEW*` in `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt`) |
| `games/warcraft-3/editor/ed_import.c` | Each type's preview kind in `ed_imp_types`, the strip under the list |
| `games/warcraft-3/editor/ed_sound_props.c` | `Ed_SoundDescribe`, shared with `[SoundPropsDialog]` |
| `games/warcraft-3/editor/ed_assets.c` | Icon buttons let go of a changed file's texture |

## Checks

- `editor_import_preview.shows_an_image_a_sound_and_icons_imported_over`
  (`games/warcraft-3/tests/test_editor_import_preview.c`), in both editions on the pathing map: a dropped WAV is
  chosen with the edition's format line and 0.500 seconds, and Play plays it from the map; the dropped image is drawn
  by its archive path with its size; the drop undone leaves the line for nothing chosen; a file imported over the
  Footman's icon path is drawn as a new texture in the Unit palette. The stand-in renderer (`test_editor.c`'s
  `TE_ForgetFile`) takes a changed file's name off its texture as `R_ForgetTexture` does.
