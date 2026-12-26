# Gameplay, Interface and Sound options

What the settings on four of the six Options pages do: Gameplay, Interface, Multiplayer and Sound. Video and Image Quality
are in [Video and Image Quality options](video-and-graphics-options.md). How a page is arranged is in the
[design system](design/patterns/options-pages.md), how the pages are made in
[How the Options pages are built](options-pages.md).

Every row sets one archived cvar that the client reads every frame, so a change applies at once. OK writes the config,
Cancel and Escape put everything back. The in-game Esc dialog has the same rows except Game Port, Output Device and
Muted Players ([In-game Options](#in-game-options)).

| Page | Row | Cvar | Values |
|---|---|---|---|
| Gameplay | Mouse Scroll | `cl_camera_mouse_scroll_speed` | slider: Slow 200 to Fast 2600 world units per second, 1400 in the middle |
| Gameplay | Disable Mouse Scroll | `cl_camera_edge_scroll` | checked is `0`: the screen edge does not scroll |
| Gameplay | Keyboard Scroll | `cl_camera_scroll_speed` | slider as Mouse Scroll; the arrow keys and the gamepad stick |
| Gameplay | Enhanced Tooltips | `cl_enhanced_tooltips` | checkbox, on by default: off shows each tooltip's short form, as 1.29.2 does ([Enhanced Tooltips](#enhanced-tooltips)) |
| Gameplay | Subgroup order modifier key | `cl_subgroup_order` | checkbox, off by default: holding Ctrl gives a right-click, a target click or a command only to the Tab subgroup ([Subgroup orders](games/warcraft-3/selection-rules.md#subgroup-orders)) |
| Gameplay | Enable Formation Movement toggle | `cl_formation_toggle` | checkbox, on by default: holding Alt on a move order flips formation movement for that order ([Formation movement](games/warcraft-3/formation-movement.md)) |
| Gameplay | Custom Keyboard Shortcuts | `cl_custom_keys` | checkbox, off by default: the player's `CustomKeys.txt`, read at each map load ([Custom Keyboard Shortcuts](games/warcraft-3/custom-keys.md)); read-only in a game. The main menu's row has a Hotkeys button that opens the [hotkey editor](games/warcraft-3/hotkey-editor.md) |
| Gameplay | Always show Health Bars | `cl_entity_overlay_default` | checkbox |
| Gameplay | Automatically Save Replays | `sv_replay_autosave` | checkbox, off by default: each finished game is also kept as `replays/Autosaved/Custom/Replay_YYYY_MM_DD_HHMM.owr` (`Multiplayer` for a LAN game), as 1.29.2. The View Replay screen has the same setting with a third choice, `2`: names with the map and the players ([the replay list](replay-list.md#automatically-saved-replays)) |
| Gameplay | Game Port | `game_port` | 1024 to 49151, applied with Enter or OK |
| Interface | Elapsed game time | `cl_game_timer` | checkbox, on by default: h:mm:ss under the day/night clock, as Reforged 2.0 added; `/time` in chat flips it for one game ([game timer](games/warcraft-3/time-of-day.md#game-timer)) |
| Interface | Worker count over gold mines | `cl_mine_workers` | checkbox, on by default: how many of your workers harvest each of your mines, as Reforged 2.0 added ([Gold Mine Workers](games/warcraft-3/economy-and-unit-presentation.md#gold-mine-workers)) |
| Interface | "Denied" over denied units | `cl_deny_indicator` | checkbox, on by default: a floating "Denied" over a unit killed by its own side, each player's own ([Deny Indicator](games/warcraft-3/deny-indicator.md)) |
| Interface | Modern HUD | `ui_hud_mode` | checkbox, off by default: Classic, 1.29.2's console ([UI canvas](architecture/ui-canvas.md)) |
| Interface | Reforged Player Colors | `r_player_colors` | checkbox, off by default: 1.29.2's colours ([Player color setting](games/warcraft-3/team-colors.md#player-color-setting)) |
| Interface | Health Bars | `r_health_bar_colors` | By life left (0, 1.29.2's green to red, the default), By side (1), Blue and orange (2, by side as well): the bars over units, not those of the HUD ([Health Bar Colors](games/warcraft-3/health-bar-colors.md)) |
| Interface | Select up to 24 units at once | `cl_selection_limit` | checkbox under "Selecting and casting:", on by default, `24`; unticked `12`, 1.29.2's selection. Each player's own choice up to the host's `wc3_selection_limit`; `CVAR_USERINFO`, so the game decides ([Selection Limit](games/warcraft-3/selection-limit.md)) |
| Interface | A drag box leaves workers out | `cl_box_army` | checkbox, off by default: a drag box that holds a fighting unit selects no workers, unless Ctrl is held as it ends; `CVAR_USERINFO` ([A box without workers](games/warcraft-3/selection-rules.md#a-box-without-workers)) |
| Interface | Spell hotkeys cast at the cursor | `cl_quick_cast` | checkbox, off by default, 1.29.2's confirming click: a targeted spell's hotkey casts at the cursor, an area spell when the key is let go. The default for spells without a choice of their own on the [Hotkeys page](games/warcraft-3/hotkey-editor.md#quick-cast-of-one-ability); `CVAR_USERINFO`, so the game decides ([Quick Cast](games/warcraft-3/quick-cast.md)) |
| Multiplayer | Keep a LAN game going when its host leaves | `sv_host_transfer` | checkbox, on by default: another player's machine goes on with the game when the host leaves or is lost ([Host transfer](architecture/host-migration.md)). The host's own decides for a game; unticked on a guest, that machine takes no copy of it and never becomes the host |
| Multiplayer | Their cursors | `cl_ally_cursors` | checkbox, on by default: where your allies point ([Ally Plans](games/warcraft-3/ally-plans.md)). This and the next three are `CVAR_USERINFO`, so the game decides |
| Multiplayer | Their selections | `cl_ally_selections` | checkbox, on by default: a broken ring around what each ally has selected |
| Multiplayer | Their next orders and buildings | `cl_ally_orders` | checkbox, on by default: what each ally is about to order or to build, and where |
| Multiplayer | My cursor, orders and selections | `cl_share_plans` | checkbox, on by default: off shows allies none of this player's |
| Multiplayer | Chat From | `cl_chat_from` | All (0, the default), Allied Only (1), None (2): whose chat lines a game shows. One's own always, and the game's messages; `CVAR_USERINFO`, so the game decides ([Whose chat is shown](games/warcraft-3/chat.md#whose-chat-is-shown)) |
| Multiplayer | Muted Players | `cl_muted_players` | the names muted with `/mute NAME`; a pick unmutes one. Main menu only ([Mute](games/warcraft-3/chat.md#mute)) |
| Sound | Master | `s_mastervolume` | slider 0 to 1; scales everything, music and movies included |
| Sound | Music | `s_musicvolume` | slider 0 to 1; at 0 the soundtrack pauses and resumes where it was |
| Sound | Sound Effects | `s_volume` | slider 0 to 1; the effects bus (combat, spells, movement loops) |
| Sound | Voice | `s_voicevolume` | slider 0 to 1; speech: dialogue, transmissions and unit responses. At 0 unit responses are refused as with Unit Responses off |
| Sound | Ambience | `s_ambientvolume` | slider 0 to 1; day/night ambience and doodad loops |
| Sound | Interface | `s_uivolume` | slider 0 to 1; clicks, alerts, error sounds |
| Sound | Output Device | `s_device` | System Default (`""`) or a device by name; main menu only |
| Sound | Audio Mode | `s_dynamics` | Wide (0, retail's mix), Normal (1), Night (2, for quiet listening) |
| Sound | Mono Audio | `s_mono` | checkbox, off by default: ticked, both ears hear the same mono mix |
| Sound | Sound in Background | `s_background` | checkbox, on by default: unticked, silence while the window is not focused |
| Sound | Subtitles | `cl_subtitles` | checkbox, on by default: unticked hides cinematic dialogue and the whole gameplay subtitle line unless the map forces it. The cinematic speaker name stays visible. |
| Sound | Unit Responses | `s_responses` | checkbox, on by default: unticked, a unit's spoken reply to its player's selection or order is not played |

Retail's Sound and Music checkboxes and their cvars `s_sound` and `s_music` are gone: a slider at zero is the off switch.
Game Port has its own code in `options_menu.c`, every other row is one of `options_controls[]`. How often a solo game saves
itself (`sv_autosave`) is on no page: its pop-up stands under the list of [Load Saved Game](games/warcraft-3/automatic-saves.md).

## The mix

`client/cl_sound.c` hands the s_* cvars to the mixer as one `soundMix_t` every frame (`S_SetMix`); the mixer
(`sound/s_sound.c`) applies it from its next block.

- **Buses.** Each channel plays on one `soundBus_t`, scaled by its volume: a game-sent one-shot by its policy flags
  (`S_PolicyBus`: `SOUND_VOICE` or `SOUND_RESPONSE` voice, `SOUND_INTERFACE` interface, else effects), an entity loop
  by `EF_SOUND_AMBIENT` (`CL_AddEntities`, `client/cl_view.c`), a menu or launcher sound (`S_PlaySound`,
  `S_PlaySoundFile`) interface, a menu screen's loop (`CL_MenuAmbient`, [campaign ambient](games/warcraft-3/campaign-ambient.md))
  ambient. Music and movies are streams with their own volume; the master scales them too.
  `EF_SOUND_EVERYWHERE` plays a loop unpositioned. The flags are bits of existing fields: no wire change.
- **One block.** `S_MixBlock` sums streams and channels in floats, then `S_FinishMix` applies Mono, Audio Mode, the
  master (ramped across the block from the last block's gain, so a slider or focus change never clicks) and the
  limiter, and converts to 16 bits. Retail-level mixes come out unchanged: sums below `S_KNEE` (0.8 of full scale)
  pass untouched, and above it bend smoothly toward full scale instead of clipping flat.
- **Audio Mode** is a stereo-linked peak compressor (`s_ranges`: threshold, ratio, makeup in dB; 5 ms attack,
  150 ms release). Wide is off; Normal is -20 dB 2:1 +4 dB; Night -32 dB 4:1 +12 dB, which brings a -40 dB whisper up
  about 12 dB and a -6 dB blast down about 7.
- **Output Device.** The main menu lists `S_DeviceName` (SDL's playback devices, through the menu import
  `AudioDevice`); its pick runs `menu_sound_device N`, which stores the name in `s_device`. `CL_SoundFrame` reopens
  the output (`S_SetDevice`) when the name changes; a device that will not open falls back to the default with a log
  line. The in-game dialog has no Output Device: the server cannot list the client's devices.
- **Sound in Background** reads `SDL_GetKeyboardFocus()`: no focused window and `s_background 0` sets the master to 0.
- Tests: `tests/test_sound_mix.c` (`tools/oww.py test sound 'sound_mix*'`).

## How the live rows work

- **Two scroll speeds.** `CL_ScrollFrame` (`client/cl_input.c`) scales the arrow keys' and the stick's direction by
  `cl_camera_scroll_speed` and the screen edge's by `cl_camera_mouse_scroll_speed` before it moves the camera, as
  retail has separate Mouse and Keyboard sliders. Without the mouse cvar the edge uses the keyboard speed.
- **Subtitles.** The game writes cinematic dialogue into `PLAYERTEXT_DIALOGUE`; the client's `SCR_GetStringValue`
  (`client/cl_layout.c`) returns it empty while `cl_subtitles` is 0. Gameplay transmissions use a combined speaker
  and dialogue line. The client sends its preference through `userinfo` so the game can omit that line for the
  viewer, subject to [the map's override](games/warcraft-3/triggered-dialogue.md).
- **Unit Responses.** The game marks a unit response (the request-carrying sound `G_PlaySound` sends for a selection
  or an order, `games/warcraft-3/game/audio/g_sound.c`) with the policy flag `SOUND_RESPONSE`. The client tells the mixer
  `S_MuteSounds(SOUND_RESPONSE)` while `s_responses` is 0, and `S_PlaySoundPolicy` refuses such a sound with
  `SOUND_REJECTED`, which the game already handles: the portrait does not talk and the next response can be queued.
  Death sounds and the Ready sound of a trained unit carry no request and still play. The flag travels in the existing
  16-bit policy flags of the sound message, so the wire format is unchanged; an older client ignores the bit.

## Enhanced Tooltips

1.29.2 (registry `Gameplay\tooltips`, a probe map with a Barracks and no Blacksmith, a Paladin with items) shows
each tooltip in a short form while the option is off:

| Tooltip | Off | On adds |
|---|---|---|
| Command button | name and cost line | the description |
| Button with an unmet requirement | name and `Requires:` list, no cost line in either form | the description |
| Item | name, sell price, "Drop item on shop to sell", "Left-Click to Use" | the description |
| Resource bar (gold, lumber, food, upkeep) | none | the whole tooltip |
| Attack and armor icons | the stat lines | the attack or armor type's description |
| Hero attributes | "Hero Attributes:" and the names, the primary one marked | each attribute's effects |
| Hero button, idle workers | the same text | nothing |

The game writes both forms in one text: the detail sits between `UI_TOOLTIP_DETAIL_BEGIN` and `UI_TOOLTIP_DETAIL_END`
(`common/shared.h`, bytes 0x0e and 0x0f), and `CL_TooltipText` (`client/cl_scrn.c`) drops it while
`cl_enhanced_tooltips` is 0 and only the two bytes while it is 1; a tooltip left blank is not drawn. Every hover
tooltip, the gamepad radial's included, passes through `SCR_DrawAuthoredTooltip`, so this is the one place. Each
player's own client decides, so a LAN guest's setting works without the host knowing it.

The game marks: the ubertip in `UI_FormatTooltipLevel` (`hud_commands.c`; commands, items, shops), the whole of each
resource tooltip (`hud_console.c`, a BEGIN with no END runs to the end), the type descriptions and each attribute
effect (`hud_infopanel.c`). A requirement line stays outside: `UI_AppendTooltipRequirement` turns what the ubertip
held into detail and puts the line before it (a requirement list) or after it (a locked Hero level, another disable
reason), and the formatter keeps an ubertip that marks its own detail. Tests:
`games/warcraft-3/game/tests/t_tooltip_detail.c`, `tests/test_net_tooltip_detail.c`.

### Where the short form goes

With the option off, 1.29.2 draws the short form in a box of its own, as wide as its text: the box's bottom-left
sits on the hovered button's top-right, and at the screen's edge it moves left (or down) only as far as it must to
stay on the screen. Measured at 800x600 (issue [#778](https://github.com/saschb2b/open-work-work/issues/778)):

| Hovered | Button | Box |
|---|---|---|
| Train Footman | 618..656 x 462..500 | 658..738 x 438..465 |
| Ankh of Reincarnation (inventory) | 554..589 x 485..520 | 589..727 x 441..485 |
| Set Rally Point (card's right column) | 750..788 x 513..550 | 718..798 x 493..509, moved left |
| Idle workers, info-panel attack icon | | the same rule |

With the option on, ordinary tooltips fill the bottom of the box above the command card. The Hero XP bar uses a compact
box beside the bar with either setting. In the 1024×768 `input-tips.j` stage 5 control its visible border begins
around (634, 617), just above and to the right of the bar. Moving the pointer within the bar keeps the box there.

`SCR_LayoutUpdateFrame` keeps the hovered frame's rectangle beside its text. A leading `UI_TOOLTIP_NEAR_SOURCE`
marker selects that anchor in either detail mode. Both compact forms reuse `CL_BriefTooltipRect` to fit the box to the
canvas and wrap within the authored presenter's width. The client strips the marker even on the gamepad radial, where
there is no mouse source and the presenter supplies the box. Tests: `tests/test_net_brief_tooltip.c` and
`client/cl_tooltip_anchor_test.inc`.

### Unmet requirements

1.29.2 lists every requirement a command lacks under its name and draws no cost line, with the option on and off.
Measured at 800x600: a Barracks with nothing else gave Train Knight "Requires:", " - Lumber Mill", " - Castle",
" - Blacksmith" (its `Requires=hlum,hcas,hbla` order; a building the player has drops out), then the description; a
Priest's Dispel Magic and Inner Fire, their training missing, showed "Requires:" and " - Priest Adept Training" or
" - Priest Master Training" and no mana line, where Heal showed its 5 mana. The heading is GlobalStrings.fdf's
`REQUIRESTOOLTIP` (`|Cffffff00Requires:`, ROC and TFT), whose yellow the lines share.

The command card (`G_DisableCommandButton`, `hud_unit.c`; trained units, buildings in the build menu, researches,
building upgrades) asks `G_UnmetRequirements` (`g_building.c`) for the list, which walks the same Requires fields as
`G_RequirementsSatisfied` without stopping at the first; a research-locked ability lists its research the same way
(`G_AddResearchRequirementTooltip`). Either sets the button's `unmet`, and `UI_FormatCommandTooltip` leaves the cost
line out. Another reason (the Hero limit, a busy building) still follows the description, and an order's error still
names the first missing requirement ("Requires Lumber Mill"). An amount above one shows as " x2", unmeasured. Tests:
`games/warcraft-3/game/tests/t_requirements_tooltip.c`.

## Ambient and movement sounds

The game authors every loop as an entity's `s.sound` (the client loops it while the entity is in the snapshot), its
volume as `s.sound_damp` (protocol 36), and every one-shot's bus as a policy flag.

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
  file's sound index its row's policy (`G_SoundIndexTakeLabel`). After loading a save, setting parameters
  on a raw file resolves its path again because another sound may now occupy its old index.
  A custom map's imported speech without a
  DialogSounds label stays on the effects bus.
- **Volume.** A loop plays at its row's authored `Volume` (0..127, linear as one-shots use it: AmbientMusic's 5,
  HumanKnightMovement's 55). `G_UpdateLoopVolumes` (`g_sound.c`, every frame after `G_RunEntities`) sets each
  entity's `s.sound_damp` from `G_SoundIndexVolume(s.sound)`, whoever set the loop; the client plays it at
  `(255 - sound_damp) / 255` (`CL_AddEntities`). The field is "damp" so that an unset 0 is full volume. It needed
  protocol 36. The ambience files are mastered as loud as effects (`AshenvaleDay.wav`: peak full scale, RMS about
  -20 dBFS), which is why the row's level matters. Test: `t_loop_volume.c`; on the wire `tests/test_net_loop_volume.c`.

## Removed retail rows

Retail rows that set nothing the engine has are hidden. Every other Gameplay row is live and keeps its FDF place. The
Sound page keeps retail's title only and has lines of its own ([the builder](options-pages.md#the-builder)): retail's
stack a checkbox, a label and a slider for each volume, too tall for six of them.

| Row | Why it is gone |
|---|---|
| Chat Support | Picked an IME language for 2002's chat box; read nowhere. Its cvar `ui_chat_support` is deleted. |
| Ambient Sounds | An on/off switch; the Ambience slider replaces it ([Ambient and movement sounds](#ambient-and-movement-sounds)). |
| Movement Sounds | Movement loops always play, on the effects bus; the Sound Effects slider covers them. |
| Sound Provider | Chose Miles, EAX or Dolby drivers; the SDL mixer is the only backend. Its cvar `s_provider` is deleted. Output Device replaces it. |
| Environmental Effects | EAX reverb on a sound card; obsolete. |
| 3D Positional Audio | Hardware 3D audio; the mixer always pans and attenuates by position (`S_SpatializeChannel`). |

## In-game Options

How the dialog and its controls' actions work is in [In a game](options-pages.md#in-a-game). Its Gameplay page
(`hud_menu_gameplay.c`) is retail's `GameplayPanel` with the main menu's rows:

- **Checkboxes.** Enhanced Tooltips, Subgroup order modifier key, the Formation toggle and Always show Health Bars
  keep their places. Automatically Save Replays is a copy of Health Bars below it, its label `AUTOSAVE_REPLAY`
  (retail's main-menu string).
- **Read-only rows.** Custom Keyboard Shortcuts and Difficulty are copied below Automatically Save Replays into their
  own places, because a window resolves an anchor only to a frame written before it and the copy is written after the
  original. The copies become `hud.options.CustomKeysValue` and `hud.options.DifficultyLabel`. In 1.29.2 at 800×600 (measured 2026-12-13), Sentinels, Rise of the Naga started
  from Campaign on Hard shows `Difficulty: Hard` below Custom Keyboard Shortcuts. Loading Human02 with `-loadfile`
  hides the row ([#1014](https://github.com/saschb2b/open-work-work/issues/1014)), as does a melee
  game ([#706](https://github.com/saschb2b/open-work-work/issues/706)). The Campaign screen sets `wc3_campaign_launch`
  only around its synchronous `map` command. `G_InitMapDifficulty` records the session in `level.setup.campaign_session`.
  A restart, scripted level change or saved game carries it with the difficulty. `UI_ShowGameMenuDifficulty` reads
  that flag when writing the dialog and shows the current difficulty (GlobalStrings `EASY`, `NORMAL`, `HARD`, `INSANE`)
  or hides the row. Custom campaigns still show the row, and directly loaded stock missions still
  use the campaign preference for scripts. Both behaviours remain unmeasured.
  Under Wine a campaign mission waits on its loading screen for a key other than Escape (Return), and Escape
  then skips the intro, in a `--fullscreen` run (`tools/oww.py retail`). Custom Keyboard Shortcuts reads `On` or `Off` (GlobalStrings `ON`, `OFF`), set for
  each player as the dialog is written (`UI_ShowGameMenuCustomKeys`): the option as their map loaded, `Off` for a
  player at another machine, whose card keeps the data ([Custom Keyboard Shortcuts](games/warcraft-3/custom-keys.md)).
  The option takes effect at the next map, so a game cannot change it, as in 1.29.2.
- **Game Speed** changes the game's speed in a single-player game ([Game speed](#game-speed)).
- Game Port is the main menu's alone: it binds the listening socket at startup.

### Game speed

The slider is the game's state, not a client cvar, so it is a command slider (`hud_menu_speed.c`,
[the action](architecture/client-windows.md#server-authored-cvar-controls)): `command_slider wc3_game_speed 0:0 0.5:1
1:2`, retail's `SliderMinValue 0` to `SliderMaxValue 2` in steps of 1. As the page is written the game sets the slider
to its speed (`level.setup.speed`: Slow 0.6x, Normal 0.8x, Fast 1.0x, `g_game_speed.c`) and
`GameSpeedValue` to GlobalStrings' `SLOW`, `NORMAL` or `FAST`. The client moves the slider between those stops and,
on release, sends `wc3_game_speed N`; `CMD_GameSpeed` applies it through `G_SetGameSpeed` and writes the page again
when the speed changed.

Measured 2026-12-13 in 1.29.2 (`tools/oww.py retail`, a probe map showing `GetGameSpeed` and a counter of game
seconds, 800x600):

| Case | Slider | Game seconds per 10 s | Page opened again |
|---|---|---|---|
| Single player, at start | Fast, live | 10 (`GetGameSpeed` 2) | |
| Dragged to the left end, OK | Slow | 6 (`GetGameSpeed` 0) | Slow |
| `SetMapFlag(MAP_LOCK_SPEED, true)`, dragged to Slow | moves to Slow | 10 (still 2) | Fast |

So the slider is a request the game may refuse: `MAP_LOCK_SPEED` refuses it and the slider stays where the player
left it until the page opens anew. A LAN game was not measured. There the slider is grey (`EscMenuSliderDisabledBorder`
and `EscMenuSliderDisabledThumbButton` in `war3skins.txt`) and the command does nothing, since the host chose the speed
for everyone in the lobby (`BZ_COMPAT_GUESS` in `hud_menu_speed.c`). Tests:
`games/warcraft-3/game/tests/t_game_speed_menu.c`, `t_slider_track.c` and `tests/test_net_window_command_slider.c`.

Tests of the page: `games/warcraft-3/game/tests/t_options_gameplay.c` (`tools/oww.py test wc3-engine
'wc3_options_*'`); the inverted checkbox in `tests/test_net_window_checkbox.c` (`tools/oww.py test core
'net.window_cvar*'`). The other pages' are in [How the Options pages are built](options-pages.md#verification).
