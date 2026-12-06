# Sound Editor

Part of the [map editor](../editor.md).

World Editor 1.29.2's Sound Editor, from the Module menu (F5): it browses the game's sound and music files and keeps
the map's own sounds, `war3map.w3s`. A sound of the map is a script variable (`gg_snd_<name>`) that
[the generated script](map-script.md)'s `InitSounds` creates; a region plays one as its ambient sound
([regions](regions-and-cameras.md)) and triggers play it by name.

## The window

| Part | What it shows |
|---|---|
| Tree, left | **Sounds**: *Internal*, every `*.wav` of the game's data by folder, and *Imported*, the `wav` and `mp3` files of the [Import Manager](import-manager.md). **Music**: the rows of `[MusicFiles]` in `UI\WorldEditData.txt` (a row ending in `,1` only in The Frozen Throne) |
| List, right | The map's sounds: the file's name and the variable without `gg_snd_` |

| Command | Menu | What happens |
|---|---|---|
| Use As Sound | File | The file chosen in the tree becomes a sound of the map |
| Use As Music | File | The same as music: the script keeps its path in a string variable for `PlayMusic` |
| Play Sound | Edit | Plays the chosen sound's file, or the tree's chosen file, through the engine's mixer |
| Stop Playback | Edit | Stops what plays |
| Edit Sound Properties (Enter, double click) | Edit | The properties dialog |
| Delete Sound Variable (Delete) | Edit | Removes the sound; when regions play it, asks first and names them, then clears it from them |

**A new sound's values** (`W3_NewSound`, `games/warcraft-3/common/w3_sounds.c`), read off the 773 sounds of the
1.29.2 install's maps:

- The variable is `gg_snd_` and the file's name without its extension, every character that is no letter or digit
  as `_`, then `01`, `02`, ... while the map has that name.
- A file one of the `UI\SoundInfo\*.slk` tables lists takes that row: 3D and "stop when out of range" when the row's
  `Flags` hold `WANT3D`, the row's `EAXFlags` as its effect, fade rates 10, and volume, pitch, channel and distances
  unset (`-1`, and `4294967296.0` as a float). The script then calls `SetSoundParamsFromLabel` with the row's label.
- A file no table lists (an imported one) holds parameters of its own: flag 16, volume 127, pitch 1, channel 0,
  priority 8, maximum distance 10000, cutoff 3000, no effect.
- Music has flag 8 and everything else unset.

**The properties dialog** is `[SoundPropsDialog]`: the file, its path, its format (`WESTRING_SNE_FORMAT_WAV` or
`_MP3` filled from the file's header: sample rate, bits or bit rate, channels) and its length in seconds; the
variable's name; looping, 3D sound, stop when out of range (3D only); volume, fade in and out rate, pitch; minimum and
maximum distance and distance cutoff (3D only); the effect (the seven EAX settings, `WESTRING_EAX_*`) and the channel
(the fifteen `WESTRING_SOUNDCHANNEL_*`). An empty number field leaves the value unset. OK is one edit: a renamed
variable is renamed in the regions that play it, and a name another sound has is refused
(`WESTRING_ERROR_SOUNDVAREXISTS`). Undo takes the edit back in both files.

**Playing.** `editorImport_t` (version 5) hands the module the mixer's `PlaySound` and `StopSounds` and
`FS_FindFiles`, which lists the mounted data by a path's beginning or, for a mask that begins with a star (`*.wav`),
by its end; the host sorts the paths and leaves out repeats (an archive lists a file once per locale). The editor
starts the mixer after the module (`S_Init` in `CL_EditorRun`); without a sound device it logs that and plays
nothing. 1.29.2 lists about 13,000 sound files; they are listed once, when the window first opens.

## What differs from World Editor

- **A file inside the map does not play in the editor**: the mixer reads the mounted data, and the open map is a
  document, not a mounted archive. Play on an imported sound shows `WESTRING_ERROR_CANTOPEN` (TODO).
- **Not built:** the window's Import, Export, Remove and Replace Sound (the Import Manager imports), Rename (the
  properties dialog renames), Sort, Move Up and Down and Find.
- **A renamed variable is not renamed in triggers**: the map's trigger files stay raw until the Trigger Editor.
- **TODO, not compared with World Editor:** the widths of the tree and the list (a splitter the user drags), the
  length's wording, the keys Enter and Delete.
- **In the game**, `RegisterStackedSound` and `GetSoundIsPlaying` do nothing yet, so a region's ambient sound is
  created with its position and length but is not heard on entering the region; a trigger's `StartSound` plays it.

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/common/w3_sounds.c`, `w3_sounds.h` | `W3_SoundName`, `W3_NewSound`, `W3_CopySound`, `W3_SoundRegions` (rename or clear a sound in `war3map.w3r`), the flags and World Editor's values |
| `games/warcraft-3/common/w3_jassdata.c` | `W3_SoundRow` (the `UI\SoundInfo` row of a file), `W3_SoundFormat` and `W3_SoundLength` (a WAV's `fmt` chunk, an MP3's first layer III frame) |
| `games/warcraft-3/editor/ed_sound.c`, `ed_sound.h` | The window, tree, list and commands |
| `games/warcraft-3/editor/ed_sound_props.c` | The properties dialog |
| `games/warcraft-3/editor/ed_module.c`, `ed_filecmd.c` | Shared with the [Import Manager](import-manager.md): the module window and the edit of whole map files |
| `client/cl_editor.c`, `client/editor.h` | `CL_EditorFindFiles`, the mixer in the editor's loop, `EDITOR_API_VERSION` 5 |

## Checks

- `editor.sound_editor_makes_plays_edits_and_deletes_a_sound` (`games/warcraft-3/tests/test_editor_sound.c`), in
  both editions with fixture strings, layout, `[MusicFiles]` and `AnimSounds.slk` rows no retail file has: opens the
  tree down to a fixture WAV (a shut folder's file is not listed), makes its sound (the row's 3D flag in Reign of
  Chaos, its looping-free row and other effect in The Frozen Throne), plays it (the stand-in mixer gets the path),
  renames it and ticks looping in the dialog, saves, and reads the saved map's `war3map.j`: `CreateSound` with the
  file, the label, `SetSoundDuration( gg_snd_Tuba, 500 )` and the region's `RegisterStackedSound`. Then Delete, whose
  question names the region; the region's sound is cleared, Undo brings both back; a music row becomes
  `gg_snd_Dirge` with flag 8; Stop reaches the mixer.
- `editor.sound_format_reads_wav_and_mp3_headers` and `editor.sound_names_and_defaults_follow_world_editor` cover the
  header reading, the names and a custom sound's values.
- `process_map_launch.sound_*` (`games/warcraft-3/tests/test_map_launch_sound.c`): the game launches a map whose
  sound is of an imported WAV and its region's ambient sound, the script the editor's save writes. After `main()`
  the sound exists, holds the file's 500 ms, the file's own length reads the same through the game's file system,
  and `StartSound` runs.
