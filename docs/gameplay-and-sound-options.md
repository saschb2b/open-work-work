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

## Removed retail rows

Retail rows that set nothing the engine has are hidden, and the rows below take their FDF slots with
`OptionsMenu_TakePlace` (see [Options rows](video-and-graphics-options.md#options-rows)): Always show Health Bars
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
