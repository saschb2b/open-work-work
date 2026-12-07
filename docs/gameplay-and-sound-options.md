# Gameplay and Sound options

The main menu's Options screen keeps only the Gameplay and Sound rows that change something. Every row sets one
archived cvar that the client reads every frame, so a change applies at once; OK writes the config. The Video and
Graphics pages are in [Video and Graphics options](video-and-graphics-options.md).

| Page | Row | Cvar | Values |
|---|---|---|---|
| Gameplay | Mouse Scroll | `cl_camera_mouse_scroll_speed` | slider: Slow 200 to Fast 2600 world units per second, 1400 in the middle |
| Gameplay | Disable Mouse Scroll | `cl_camera_edge_scroll` | checked is `0`: the screen edge does not scroll |
| Gameplay | Keyboard Scroll | `cl_camera_scroll_speed` | slider as Mouse Scroll; the arrow keys and the gamepad stick |
| Gameplay | Always show Health Bars | `cl_entity_overlay_default` | checkbox |
| Gameplay | Game Port | `game_port` | 1024 to 49151, applied with Enter or OK |
| Sound | Sound Effects Volume | `s_sound`, `s_volume` | checkbox, slider 0 to 1 |
| Sound | Music Volume | `s_music`, `s_musicvolume` | checkbox, slider 0 to 1 |
| Sound | Subtitles | `cl_subtitles` | unchecked: cinematic and transmission dialogue text stays blank; the speaker's name still shows |
| Sound | Unit Responses | `s_responses` | unchecked: a unit's spoken reply to its player's selection or order is not played |

The checkbox and slider rows are the table `option_controls` in
`games/warcraft-3/menu/screens/options_gameplay_sound.c`; a new one is one `OPT_CONTROL` line there. Sound, Music and
Game Port keep their code in `options_menu.c`.

## How the live rows work

- **Two scroll speeds.** `CL_ScrollFrame` (`client/cl_input.c`) scales the arrow keys' and the stick's direction by
  `cl_camera_scroll_speed` and the screen edge's by `cl_camera_mouse_scroll_speed` before it moves the camera, as
  retail has separate Mouse and Keyboard sliders. Without the mouse cvar the edge uses the keyboard speed.
- **Subtitles.** The game writes cinematic dialogue into `PLAYERTEXT_DIALOGUE`; the client's `SCR_GetStringValue`
  (`client/cl_layout.c`) returns it empty while `cl_subtitles` is 0. The setting is the viewer's own: in a LAN game
  each player chooses for themselves.
- **Unit Responses.** The game marks a unit response (the request-carrying sound `G_PlaySound` sends for a selection
  or an order, `games/warcraft-3/game/g_sound.c`) with the policy flag `SOUND_RESPONSE`. The client tells the mixer
  `S_MuteSounds(SOUND_RESPONSE)` while `s_responses` is 0, and `S_PlaySoundPolicy` refuses such a sound with
  `SOUND_REJECTED`, which the game already handles: the portrait does not talk and the next response can be queued.
  Death sounds and the Ready sound of a trained unit carry no request and still play. The flag travels in the existing
  16-bit policy flags of the sound message, so the wire format is unchanged; an older client ignores the bit.

## Ambient and movement sounds

The game authors every loop as an entity's `s.sound` (the client loops it while the entity is in the snapshot) and
every one-shot's bus as a policy flag; nothing here changes the wire format.

- **Day and night ambience.** Retail plays it from `Blizzard.j`, not the engine: World Editor's `main` calls
  `SetAmbientDaySound`/`SetAmbientNightSound` with the tileset's labels from `UI\WorldEditData.txt`
  (`[DayAmbience]`/`[NightAmbience]`, e.g. `L=LordaeronSummerDay`), which create `CreateMIDISound(label, 20, 20)` and
  start the one for the time of day; `InitDNCSounds`' `GAME_STATE_TIME_OF_DAY` triggers swap them at 6:00 and 18:00.
  A map whose script never calls them is silent; the game has no tileset fallback. The labels are rows of
  `UI\SoundInfo\AmbientMusic.slk` (`FileNames`, `DirectoryBase` without a trailing backslash, `Volume` 5), whose
  `.wav` files 1.29 ships; `MIDISounds.slk` names `.mid` files that are not in the archives. `CreateMIDISound`
  (`api_sound.h`) marks its handle `gsound_t.ambient`; `StartSound` and `StopSound` of such a handle call
  `G_SetAmbientLoop` (`g_sound.c`): one model-less entity, found by its flags, with `EF_SOUND_AMBIENT |
  EF_SOUND_EVERYWHERE`. Stopping a sound that is not the one playing leaves the loop alone. `G_SnapshotCanSeeEntity`
  (`g_minimap_markers.c`) sends it to every player through fog and `G_IsSnapshotPriorityEntity` (`g_main.c`) keeps
  it in a full snapshot. A `StartSound` inside a `GetLocalPlayer` block still reaches every player (one entity).
- **Doodad loops.** `Doodads.slk`'s `soundLoop` (30 doodads: braziers, torches, `LWw0` WaterfallLoop, `YOfn`
  FountainLoop; labels in `AmbienceSounds.slk`, the fires' `HumanFireMedium` in `AbilitySounds.slk`) becomes the
  doodad's own `s.sound` with `EF_SOUND_AMBIENT` in `SP_SpawnDoodad` (`g_spawn.c`). Doodads are already entities, so
  the loop costs no entity and follows the doodad's visibility (static scenery: sent once explored).
  `DestructableData.slk` has no loop column, only `deathSnd`.
- **Movement loops.** `UnitUI`'s `MovementSoundLabel` (`umsl`; `HumanKnightMovement`, `CatapultMovement`,
  `HumanSteamTankMovement`, ... in `AmbienceSounds.slk`, channel 9) is resolved at spawn into
  `unitSounds_t.movement` (`G_RegisterUnitSounds`, `g_monster.c`). `G_SetUnitAnimation` (`g_model.c`) calls
  `G_SetMovementLoopSound` on every pose: Walk, which `s_move.c` gives only to a step taken, sets the loop if
  `s.sound` is free; any other pose clears it only if it is still the movement loop, so a construction loop keeps its
  slot. It plays on the effects bus.
- **Voice and interface.** A sound row's catalog picks its bus (`G_SoundRowBus` in `G_SoundRowPolicy`):
  `DialogSounds.slk` rows (campaign transmissions and cinematics) carry `SOUND_VOICE`, `UISounds.slk` rows (clicks,
  errors, "Not enough gold", quest and alert sounds, channel 8) `SOUND_INTERFACE`. Rows registered through the
  game's UI helpers and `CreateSoundFromLabel` get it directly; World Editor writes campaign lines as `CreateSound`
  of the file plus `SetSoundParamsFromLabel(label)`, so that native (and `CreateSoundFilenameWithLabel`) gives the
  file's sound index its row's policy (`G_SoundIndexTakeLabel`). A custom map's imported speech without a
  DialogSounds label stays on the effects bus.
- **Volume.** A loop is sent without a volume: the authored `Volume` of the loop's row (AmbientMusic's 5,
  HumanKnightMovement's 55) is in `G_SoundIndexVolume` but the client plays loops at 1.0.

## Removed retail rows

Retail rows that set nothing the engine has are hidden, and the rows below take their FDF slots with
`UI_TakePlace` (see [Options rows](video-and-graphics-options.md#options-rows)): Always show Health Bars
takes Enhanced Tooltips' slot below Keyboard Scroll and Game Port follows it; Subtitles takes Ambient Sounds' slot
below Music, with Unit Responses beside it as the FDF places it.

| Row | Why it is gone |
|---|---|
| Enhanced Tooltips | The HUD's tooltips are the game's "tip, then ubertip" text; a short form would need the game to author it per player. Comes back with that. |
| Subgroup order modifier key | Orders always go to the whole selection; no subgroup-order mode exists. |
| Enable Formation Movement toggle | Group moves always keep formation; the minimap's formation button has no preference behind it either (`hud_minimap_buttons.c`). |
| Custom Keyboard Shortcuts | `CustomKeys.txt` is not read. Comes back with hotkey rebinding. |
| Automatically Save Replays | No replays are recorded. |
| Chat Support | Picked an IME language for 2002's chat box; read nowhere. Its cvar `ui_chat_support` is deleted. |
| Ambient Sounds | No ambient sound sets are played yet. Comes back with them. |
| Movement Sounds | `MovementSoundLabel` is parsed but no movement loop plays. Comes back with it. |
| Sound Provider | Chose Miles, EAX or Dolby drivers; the SDL mixer is the only backend. Its cvar `s_provider` is deleted. |
| Environmental Effects | EAX reverb on a sound card; obsolete. |
| 3D Positional Audio | Hardware 3D audio; the mixer always pans and attenuates by position (`S_SpatializeChannel`). |

The in-game Esc menu's Sound page shows the same rows greyed out (`hud_menu.c`); it keeps retail's layout.
