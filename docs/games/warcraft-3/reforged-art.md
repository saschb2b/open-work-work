# Reforged Art

An option beyond 1.29.2. With `fs_reforged 1` the game draws the world with the models and textures of the
player's own Warcraft III: Reforged install: units, buildings, trees, doodads, ground, cliffs and water. It is off by default, and off changes nothing: no Reforged file is looked
up. The classic data is still needed for everything else.

The install is only read. No file of it is cached or downloaded, and none may be committed.

## The setting

**Reforged Graphics (after a restart)** under Options, Image Quality sets `fs_reforged`. The renderer loads a model
once, so a change shows from the next start. `fs_reforged_dir` names the folder of the install, the one with
`.build.info` in it. It starts as `/Applications/Warcraft III` on a Mac and `C:\Program Files (x86)\Warcraft III` on
Windows. On Linux it is empty and the player sets it. An install that cannot be opened is logged once and the game stays
classic.

The art is made for `r_lighting 1`. Classic lighting draws it without its surface maps.

## Which files stand in

| Asked for | With `fs_reforged 1` |
|---|---|
| A model, except under `UI\` | Reforged's file of that name, unless it draws nothing but particles of its own effect system (PopcornFX); then the classic one. A Wisp is such a model: its one mesh has a fully clear picture |
| A model outside `Units\` and `Buildings\` with a PopcornFX effect | The classic one, which keeps its fire: a campfire, a brazier, most missiles. These are 95 of the 1,518 doodads that have a mesh in Reforged 3.0.1 (`Reforged_LosesEffect`) |
| A texture that a Reforged model names | Reforged's, else the classic one |
| Ground, blight, cliffs, trees, ground under buildings | `X_Diffuse` with `X_Normal`, `X_ORM` and `X_Emissive` for the classic `X.blp` (`R_LoadArt`, `R_ArtOf`) |
| Water | The frames under the classic names, with `X_Normal` for the waves (`R_LoadWaterArt`) |
| Selection rings | The file of the classic name, without maps (`R_LoadPlainArt`) |
| `TerrainArt\CliffTypes.slk` | Reforged's, whose rows name pictures of their own |
| Everything else | The classic file |

Reforged keeps the pictures of a tileset in a folder of its own, which `R_GameAssetCandidate` asks first. The models of
caves and other things in a cliff name the cliff's picture in one of two folders, and its file has another name
(`Reforged_CliffName`).

A map's own model or picture comes before Reforged's, as its author meant it.

Only the renderer asks for Reforged's files. It writes the prefix `_hd\` before the name (`R_ReforgedModelName`,
`MDLX_NameReforgedTexture`, `renderer/r_art.c`), and `FS_OpenReforgedFile` answers such a name. The server reads models too, for the length
of an animation and the time of a blow, and it gets the classic file. The rules, a save and a network game are therefore
the same with the option on or off, and two players may differ in it.

## Animation times

The game sends the time of an animation in the classic file. Reforged's file has other times and names: a Keeper of the
Grove's "Walk" at 20000 to 21200 ms is "Walk 1" at 3567 to 4133. `R_RetimeModel` reads the classic file's sequences when
the model loads and finds each one's counterpart. `R_RetimeEntities` translates the scene before anything reads a frame.

- Names are compared by their words in any order, without regard to case: "Alternate Stand - 1" is "Stand Alternate 1".
  A word of the classic name that the other lacks counts most, then one too many, then another number.
- An animation that plays once is stretched to the classic length, so a blow lands when the game says.
- A loop keeps about its own pace. It repeats within a classic loop or spans several of them (`mdxRetime_t`). An Altar of
  Kings stands for 10 s in Reforged and 1.7 s in the classic file, which is six laps, counted per entity from its
  snapshots (`Retime_Count`). A loop may also take another variant of the same animation when that one is nearer in
  length.
- An animation that Reforged's file lacks altogether shows the start of its first one. In the 339 unit and building
  models of Reign of Chaos that have a counterpart these are mostly portrait animations, which a unit never plays.

What the renderer plays by name, such as a portrait, is in the drawn file's own times already
(`renderEntity_t.own_frames`).

## Ground and water

`R_BindSurface` binds a picture with its maps and says how to shade it. Such a surface is drawn by a
[program of its own](../../architecture/model-shader.md#layers-with-maps-of-their-own). `SURFACE_MAPPED` is ground or a
cliff with a normal map and an ORM map, and needs `r_lighting 1`.

Many of Reforged's water frames are one flat colour, 62/100/93 in the Barrens. What moves is the wave map beside them,
which the shader samples twice in opposite directions (`BZ_ENHANCED_WAVES_GLSL`, `SURFACE_WAVES`). Half of the sky's
mirror is mixed in (`ENH_WAVE_MIRROR`), since all of it made a lake white. A surface without a wave map is drawn as
before.

Reforged's bridges have many more triangles, and finding the ground under a unit on one took 73 ms a frame. A triangle
whose box lies apart from the line is now passed over (`MDLX_TriangleApart`).

## What differs from Reforged

- The HUD and the campaign are the classic ones.
- Water does not mirror the scene.
- PopcornFX effects are the classic effects or missing.
- Attack animations keep the classic pace.
- The fog of war fades slowly and has a wide edge, as in Reforged, but by eye: neither was measured there.

## Checks

`reforged_files.*` (commands) and `reforged_times.*` (renderer-model) run without an install. Pictures need one:

```sh
python3 tools/oww.py shot 'Maps\Campaign\Human02.w3m' --size 1280x720 -- +set fs_reforged 1 +set r_lighting 1
```
