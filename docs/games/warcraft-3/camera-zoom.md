# Warcraft III Reforged camera zoom

Open Work Work keeps Reforged's player-controlled camera zoom policy separate from scripted JASS camera fields.

## Retail policy represented here

The player preferences are:

- default camera distance: `1650` by default;
- maximum camera distance: `3000` by default;
- interactive minimum: `1250` unless a map forces another value.

Warcraft III W3I format 32 adds default/max zoom override values and format 33 adds the minimum value.  The values are authoritative only when the corresponding map flags are set:

- `force_default_camera_zoom` (`0x100000`);
- `force_maximum_camera_zoom` (`0x200000`);
- `force_minimum_camera_zoom` (`0x400000`).

`CL_GameCameraZoomPolicy()` resolves the effective player-controlled range.  Player preferences are read from archived `wc3_camera_default_distance` and `wc3_camera_max_distance` cvars.  Enabled W3I force values replace the corresponding preference and the resulting policy is normalized so `minimum <= default <= maximum`.

After map media is ready, the shared client sends those two local preferences as a typed input before `begin`. The
server accepts that preference during signon, stores it for the WC3 player, and applies the effective default in
`G_ClientBegin`. This initializes the first camera sample with the selected default, unless
[the map's `main` chose a distance](#a-distance-set-in-main). W3I forced values still take precedence. The generic
client has no WC3 cvar names; the game supplies preferences through `CL_GameCameraPreferences()`.

`CL_GameDefaultCamera()` supplies the built-in camera fallback. Server-side `ResetToGameCamera` resolves the connected player's `wc3_camera_default_distance` and `wc3_camera_max_distance` preferences through the same W3I policy, so a map-forced default still takes precedence. This makes cinematic exits such as Human02's intro reset to the player's configured gameplay zoom.

## Player controls

The WC3 default config binds:

- mouse wheel up/down to interactive zoom;
- Page Up/Page Down to the same zoom policy through the keyboard path;
- F5 to `cmd herokey 4 zoom`. It selects the fifth Hero, as in 1.29.2, and returns to the effective player/default
  distance for a player without one (`G_HeroKeyZooms`, `G_ResetCameraZoom`). It only did the latter before (#3146).
  `zoomdefault` does that alone, for a key or a gamepad button of its own;
- touchscreens: deliberate two-finger opposing pinch (outward to zoom in,
  inward to zoom out), using the same player-controlled camera distance limits.
  `cl_touch_pinch_sensitivity` defaults to `0.3`; moving both contacts together
  pans without zooming even when their SDL motion events arrive separately.

Wheel zoom is ignored while the pointer is over a gameplay UI layout or client-managed window. Page Up/Page Down remain keyboard controls when a nonmodal window is open; modal windows block them through the normal gameplay-input gate.

The generic `zoom` command asks the selected game for its zoom policy before falling back to the legacy generic `camera_min_distance` / `camera_max_distance` cvars.  The WC3 config currently uses `zoom_speed 100` world units per discrete key/wheel notch.  That step is an Open Work Work input-tuning value, not a claimed retail constant; the retail-compatible constraints are the resolved min/default/max values and controls.

## Scripted camera fields are intentionally separate

`SetCameraField`, `AdjustCameraField`, camera setups, and cinematic camera state are not clamped to the player's interactive zoom range.  Blizzard documents maximum zoom as limiting how far the player can zoom with interactive controls, while custom maps historically use camera natives for authored distances outside normal player zoom settings.

Therefore the architecture is:

```text
mouse wheel / Page Up / Page Down / touchscreen pinch
    -> CL_GameCameraZoomPolicy
    -> clamp to effective min/max

F5 of a player without a fifth Hero (G_HeroKeyZooms)
    -> effective default

JASS camera fields
    -> authored value, no player-zoom clamp, 1.29.2's engine limits
```

### Engine limits on scripted fields

1.29.2 has fixed limits of its own, apart from the player's zoom range. A camera takes a field within them, whether it
comes through `SetCameraField`, `AdjustCameraField` or `CameraSetupApply`. A camerasetup keeps what it was given.
Measured with `tools/parity/probes/camera-field-caps.j` (#1305). `GetCameraField` reads angles back in radians.

| Field | A camera takes | A camerasetup keeps |
|---|---|---|
| Target distance | 100..10000 (12000 reads 10000, 50 reads 100) | the value; a negative one as 0 |
| Far Z | 100..10000 | the value |
| Field of view | 20..120 degrees | the value |
| Z offset | -4096..4096 | the value; a negative one as 0 |
| Angle of attack, rotation, roll | wrapped, not capped (AoA 400 reads 40 degrees) | the value |

`G_CameraCapTaken` in `games/warcraft-3/game/api/api_camera.h` applies them; `wc3_camera_field_caps` tests every
row. Before, a map's 12000 distance drew a wider view and minimap outline than retail's.

In retail 1.29.2 (`build/chat-probe2.w3x`, #2760), a zero-duration `SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2800, 0)`
reads back `2800.0` from `GetCameraField` immediately on the next JASS line, whereas a timed transition
(`SetCameraField(..., 2500, 2.0)`) still reads back the starting value (`1650.0`) until time advances.
`G_SyncCameraStateImmediate` in `api_camera.h` syncs zero-duration `SetCameraField` and `CameraSetupApply` writes onto
`player_t` immediately while leaving timed transitions to `G_RunClients` (`wc3_chat_commands.camera_field_immediate_readback_matches_retail`).

### A distance set in main

`main` runs while the map loads (`G_StartScripts` in `G_LoadMap`), before any player begins. `G_ClientBegin` wrote the
player's default distance over the one `main` had set, so such a map started at 1650
([#3006](https://github.com/saschb2b/open-work-work/issues/3006)). Measured in 1.29.2 with
`tools/parity/probes/main-camera.j`, `GetCameraField` read every half second from `main` on:

| `main` calls | 1.29.2 reads |
|---|---|
| `SetCameraField` distance 1000, 0 s | 1000 from `main` on |
| `CameraSetupApply` of distance 1200, angle of attack 320 | 1200 and 320 from `main` on |
| `SetCameraField` distance 1000, 6 s | 1650 in `main`, 1532 after 1 s, 1205 after 4 s, 1000 from 6 s on |
| The first one, then `ResetToGameCamera(0)` | 1650 from `main` on |
| `SetCameraField` angle of attack 340, 6 s | distance 1650; attack 304 in `main`, 310.5 after 1 s, 328.7 after 4 s, 340 from 6 s on |

`ResetToGameCamera(0)` reads back at once too, as `SetCameraField` does; ours used to read the old values until the
next frame. `level.camera_preferences[player].scripted` remembers a distance the script gave that player's camera
(`G_CameraDistanceScripted` in `player/camera_prefs.c`); `ResetToGameCamera` gives it back to the player's default, or
to [each machine's own](coop-campaign.md#options-of-each-machine) on a shared co-op seat. The flag
matters only until the player begins, so a save does not hold it: a loaded game keeps its camera
(`wc3_save.post_load_signon_preserves_saved_camera`). `wc3_camera_main_distance.*` runs `main` for a host and a guest
and lets both begin after it.

## Startup coverage

`wc3_api.client_begin_applies_local_camera_default_before_map_scripts` exercises the typed preference through the real
`ClientInput` and `ClientBegin` callbacks and verifies both the user default and a forced W3I default. The shared
`typed_controller_input_roundtrip_and_validation` test covers serialization and invalid values; the server network
test verifies that the preference is accepted before spawn while ordinary input remains gated.
