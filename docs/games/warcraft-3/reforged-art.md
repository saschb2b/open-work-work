# Reforged Art and Campaign

An option beyond 1.29.2. With `fs_reforged 1` the game draws the world with the models and textures of the player's
own Warcraft III: Reforged install: units, buildings, trees, doodads, ground, cliffs and water, and the panels of
the HUD. The campaign screen then starts Reforged's own missions. It is off by default, and off changes nothing: no
Reforged file is looked up. The classic data is still needed for everything else.

The install is only read. No file of it is cached or downloaded, and none may be committed. A movie is the one thing
written out, to temporary files that go when it ends, as a classic movie inside an archive is.

## The setting

**Reforged Graphics (next map)** under Options, Image Quality sets `fs_reforged`. `Reforged_Apply` takes a
change over in the main menu, and before a map or a save loads. It leaves the setting alone between two missions of
Reforged's, which only the install has. When the new session begins the renderer drops what it loaded under the other
setting (`R_TakeArtSetting`). The pictures stay in memory until the game ends. `fs_reforged_dir` names the folder of the install, the one with
`.build.info` in it. It starts as `/Applications/Warcraft III` on a Mac and `C:\Program Files (x86)\Warcraft III` on
Windows. On Linux it is empty and the player sets it. An install that cannot be opened is logged once and the game stays
classic.

The art is made for `r_lighting 1`. Classic lighting draws it without its surface maps.

## One setting for each kind of art

Six settings leave a part of it classic with `0`. All start at `1`, are kept over a restart and apply as `fs_reforged`
does, except that they also apply between two missions of Reforged's. **Choose** beside Reforged Graphics
opens their page.

| Setting | What it covers | Found by |
|---|---|---|
| `r_reforged_environment` | ground, cliffs, water, blight, ground under buildings, trees, doodads and every model not named below | |
| `r_reforged_units` | units that are no heroes | `Units\` |
| `r_reforged_heroes` | heroes and their portraits | the unit's row in `UnitUI.slk`, whose id starts with a capital letter |
| `r_reforged_buildings` | buildings | `Buildings\` |
| `r_reforged_icons` | icons, the HUD, the cursor, selection rings | `R_W3IsInterfaceArt` |
| `r_reforged_effects` | spells, missiles, items | `Abilities\`, `Objects\` |

A folder does not say who is a hero: 33 of the 61 hero models, Thrall's and Jaina's among them, have no "hero" in their
path. `R_LoadHeroNames` reads the classic table once, and `R_ReforgedGroupOf` gives the group of a model. The pictures a
Reforged model names come with it, whatever group they might belong to. Of the 399 models under `Abilities\` in Reforged
3.0.1, 340 have a PopcornFX effect and stay classic either way.

The client puts the answer in `r_reforged_groups`, one bit for each group and one more while the install is in use
(`Reforged_Apply`), and the renderer asks `R_ReforgedGroup`. Reforged's missions, voices and movies follow `fs_reforged`
alone. A model that the classic data lacks is Reforged's in those missions with any setting.

## The page of pairs

Beside each of the six settings stand two live pictures, without the tick and with it (`renderer/r_samples.c` of this
game). The page is a line table as any other (`options_reforged`, [how the pages are built](../../options-pages.md)). A
picture is an `FT_MODEL` frame whose text is `$local_sample <number>`, and both the menu and the client hand the number
to `re.DrawSample`. So in a game the server names no file, and each viewer sees what their own install has.

A name that starts with `_sd\` asks for the classic file whatever the settings are, and `_hd\` for Reforged's, also with
`fs_reforged 0`. Only the samples use them so. The models load when the page is first shown, about 0.3 s, and are given
back when the next map registers.

Without an install the name of a Reforged file gives the classic one. `Sample_HasReforged` looks at the Footman's file
version and leaves the right column empty then.

## Which files stand in

| Asked for | With `fs_reforged 1` |
|---|---|
| A model, except under `UI\` | Reforged's file of that name, unless it draws nothing but particles of its own effect system (PopcornFX); then the classic one. A Wisp is such a model: its one mesh has a fully clear picture |
| A model outside `Units\` and `Buildings\` with a PopcornFX effect | The classic one, which keeps its fire: a campfire, a brazier, most missiles. These are 95 of the 1,518 doodads that have a mesh in Reforged 3.0.1 (`Reforged_LosesEffect`) |
| A texture that a Reforged model names | Reforged's, else the classic one |
| Ground, blight, cliffs, trees, ground under buildings | `X_Diffuse` with `X_Normal`, `X_ORM` and `X_Emissive` for the classic `X.blp` (`R_LoadArt`, `R_ArtOf`) |
| Water | The frames under the classic names, with `X_Normal` for the waves (`R_LoadWaterArt`) |
| Selection rings | The file of the classic name, without maps (`R_LoadPlainArt`) |
| The console, command buttons, cursor, tooltips, game menu borders | The file of the classic name (`R_W3IsInterfaceArt`) |
| `TerrainArt\CliffTypes.slk` | Reforged's, whose rows name pictures of their own |
| A movie, `Movies\HumanOp.mpq` | `movies/HumanOp_1920.avi` (VP9) with its soundtrack `movies/audio/HumanOp.ogg` (`Reforged_ExtractMovie`). Without either file, or in a build whose FFmpeg cannot decode them, the classic movie |
| Everything else | The classic file |

Reforged keeps the pictures of a tileset in a folder of its own, which `R_GameAssetCandidate` asks first. The models of
caves and other things in a cliff name the cliff's picture in one of two folders, and its file has another name
(`Reforged_CliffName`).

A map's own model or picture comes before Reforged's, as its author meant it.

Only the renderer asks for Reforged's files. It writes the prefix `_hd\` before the name (`R_ReforgedModelName`,
`MDLX_NameReforgedTexture`, `renderer/r_art.c`), and `FS_OpenReforgedFile` answers such a name. The server reads
models too, for the length of an animation and the time of a blow, and it gets the classic file. On a classic map
the rules, a save and a network game are therefore the same with the option on or off, and two players may differ
in it.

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

## Movies

Reforged's campaign movies are the classic ones, 1920 pixels wide and with 5.1 sound. The video has no sound of
its own, so `cl_movie.c` reads a second file beside it (`CL_MoviePumpSound`). Mixed to stereo by FFmpeg's default they
played at a third of the classic loudness, hence `CL_MOVIE_SURROUND_SUM`. What Reforged adds (`IntroRe`,
`OutroRe`, `PromoRe`) is not used.

## The HUD

Reforged redrew the console for the layout of 1.29.2, so the classic HUD and the modern one both wear it. Each command
button also shows its key in a box at the top-left corner (`UI_WriteHotkeyBox`), the player's own key where
`CustomKeys.txt` names one. Three things follow from its pictures:

- Tiles 05 and 06 are no wall to the screen's edge but one post on either side of the 4:3 console. They are written at
  the places of Reforged's `consoleui.fdf` (`UI_WriteReforgedConsoleEnds`).
- The boxes for hit points and mana are painted black for three of the races, where 1.29.2 leaves them open. The numbers
  are therefore written with the info panel, over the console.
- The inventory's cover is black left of its post, where 1.29.2's is clear, and would hide the end of the training
  panel. It is drawn from a quarter of its width on (`WriteInventoryCover`).

The game writes the HUD for every player, so it has to know who draws which art. A client whose `fs_reforged`
and `r_reforged_icons` are on and whose install opens sets `cl_reforged_hud`, a `CVAR_USERINFO` preference that no one
types, and the game keeps it by machine (`UI_ClientReforgedHud`). A classic guest of a Reforged host sees the classic HUD. So does a
player whose install is missing.

1.29.2 cuts a leaderboard below a timer dialog to the dialog's width. Reforged's missions count what is left in its
title, so with this HUD it keeps its own (`AnchorLeaderboard`).

The bars around a cutscene stay classic: Reforged's `*-cinematic-border` is one square picture of a whole frame, where
the classic file is a strip of a border's eight pieces.

## The campaign

`UI_MissionMap` turns `Maps\Campaign\Human01.w3m` into `Campaign\Reforged\ROC\Human01.w3x`, and
`Maps\FrozenThrone\Campaign\` into `Campaign\Reforged\TFT\`. Where the install has no such map, the classic mission
is played and the log says so. The maps name their own successors.

While a map under `Campaign\` runs, and only then, the classic names of tables and scripts give Reforged's files
(`Reforged_SetMap`, `Reforged_OpenData`), because these maps were written for them. A model or picture that the
classic data lacks comes from Reforged too (`Reforged_OpenMissing`). On every other map the rules stay classic. The
tables of sounds are Reforged's too, and so is a recording that the classic data lacks.
Its ending may differ: the missions ask for `.flac` names of Ogg files inside their maps.

Reforged took the looks out of its tables. `UnitUI.slk` has no model, scale or shadow; `UnitSkin.txt` has them, a
section for each unit, with variants such as `modelScale:hd`. `common/reforged_tables.c` makes them columns again,
so that every reader of a table finds the classic shape. The `hd` variant wins.

Texts that only Reforged's `GlobalStrings.fdf` has, such as Human 2's goals, come from there (`G_ReforgedString`).
The classic list stays in use for everything else. Cues for a speaker's face, `[Angry type=tt v1=1.0]`, are cut out
of the subtitles (`G_StripFaceCues`).

A mission's game data set picks the balance tables below `_balance`.

## Natives the campaign calls

A native the engine lacks ends the script thread that called it. These are in
`games/warcraft-3/game/api/api_reforged_campaign.inc`.

| Native | Here |
|---|---|
| `SetDialogueSpeakerNameKey`, `SetDialogueTextKey` and their getters | Kept with the sound |
| `SetPlayerHandicapDamage` | Scales all damage of the player's units. Which damage Reforged scales is not measured |
| `SaveGameCheckpoint` | Saves the game |
| `BlzCameraSetupApplyForceDurationSmooth` | Moves the camera in the given time with the usual easing |
| `CreateMinimapIcon`, `-OnUnit`, `-AtLoc` | A ping of 5 seconds, no lasting icon |
| Sounds and music | Ogg Vorbis or FLAC: read on macOS (`S_SystemDecode`); elsewhere, and for all music, the classic recording plays |
| `BlzCreateDestructable…WithSkinPitchRoll…` | Without tilt, colour and skin |
| `SetSoundFacialAnimation…`, `CameraSetDepthOfFieldScale`, `CameraSetFocalDistance`, `BlzShowUnitTeamGlow`, command button effects and events | Nothing, said once in the log |

## What differs from Reforged

- The menus, the loading screen and the quest log are the classic ones. The HUD is laid out as in 1.29.2.
- Water does not mirror the scene.
- PopcornFX effects are the classic effects or missing.
- Faces do not move with the voice, there is no depth of field, and buttons are not highlighted where a mission explains
  them.
- Ambient light is the classic day and night light, not Reforged's light maps.
- The texts of Reforged's missions are English, whatever the language of the game.
- Attack animations keep the classic pace.

## Checks

`reforged_files.*` (commands), `menu_reforged_mission.*` (menu), `wc3_reforged_campaign.*`, `wc3_w3i_v39.*`,
`reforged_times.*` (renderer-model) and `wc3_reforged_hud.*` (wc3-engine) run without an install. Pictures need
one:

```sh
python3 tools/oww.py shot 'Maps\Campaign\Human02.w3m' --size 1280x720 -- +set fs_reforged 1 +set r_lighting 1
```
