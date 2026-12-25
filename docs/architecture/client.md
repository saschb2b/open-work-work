# Client Architecture

The client (`client/`) is the presentation layer of OpenWarcraft3. In the normal renderer path it owns the SDL2 window, the OpenGL context, the input system, and the connection to the server. It never runs game logic — all simulation takes place on the server.

## Startup

The client is initialised by `CL_Init` in `cl_main.c`, which:

1. Binds the OpenGL renderer through `R_GetAPI`.
2. Initialises the renderer.
3. Initialises the client-side UI library with `M_GetAPI`.
4. Registers client-side console commands.
5. Installs menu or gameplay key bindings depending on startup mode.

Startup mode is selected in `common/main.c` from the `map` and `connect` cvars:

- no `map` and no `connect` — menu mode, client-side UI only
- `map` set — listen-server mode
- `connect` set — remote-client mode

The initial menu command comes from `ui_start_command`, defaulting to `menu_main`.

## Main Loop

`CL_Frame(DWORD msec)` is called once per rendered frame by the platform layer (`common/main.c`). It performs the following steps in order:

```c
void CL_Frame(DWORD msec) {
    cl.time += msec;
    menu.Refresh(msec);   // 1. update active client-side UI screen
    CL_Input();         // 2. sample keyboard / mouse
    CL_ReadPackets();   // 3. apply incoming server messages
    CL_SendCommand();   // 4. execute commands and forward to server
    CL_PrepRefresh();   // 5. build scene for the renderer
    SCR_UpdateScreen(); // 6. draw world, UI, and console
}
```

### 1. CL_ReadPackets

Drains the loopback or UDP receive buffer and dispatches each message by its `svc_*` opcode:

| Opcode | Handler | Effect |
|--------|---------|--------|
| `svc_spawnbaseline` | `CL_ParseBaseline` | Initialise entity `s` field from delta |
| `svc_packetentities` | `CL_ReadPacketEntities` | Apply per-frame entity delta |
| `svc_configstring` | `CL_ParseConfigString` | Update model, image, and font configstrings |
| `svc_frame` | `CL_ParseFrame` | Receive server frame timing |
| `svc_unit_ui` | `CL_ParseUnitUI` | Forward selected-unit data to the UI library |
| `svc_map_list`, `svc_map_info`, `svc_game_list`, `svc_player_list` | list handlers | Feed menu/list UI screens |

### 2. CL_Input

`CL_Input` pumps SDL events through key bindings and shared pan/look/zoom/selection controls. All game builds
use this one implementation. Direct touchscreen contacts use the same UI and binding
path alongside ordinary mouse and keyboard events; see [SDL2 touch input](touch-input.md). Bindings and independent config options select behavior; there is no RTS/orbit mode.
The [gamepad controls](../games/warcraft-3/gamepad-controls.md) share the mouse position with right-stick
aiming, native controller touchpads and Steam Input. A controller shortcut looks up the current layout at
press time and sends the button's existing click command. Drawing its prompt reads the same binding.
Controller changes are typed `INPUTCMD` operations: focus XY, orbit Euler/distance, or movement bits/milliseconds.
Game commands such as selection and abilities continue through `clc_stringcmd`.

Shared input sends a game-specific string command only when the selected game's `CL_Game*` hook provides one.
`CL_GameOrderQueueReleaseCommand()` returns `orderqueuerelease` in Warcraft III; a hook that returns `NULL` (as the client
test stubs do) sends nothing, so the command is not sent to servers without its handler. See the [WC3 Shift Order Queue](../games/warcraft-3/order-queue.md#input-protocol).

Player-controlled orbit zoom follows the same boundary. `CL_GameCameraZoomPolicy()` lets a game provide an effective
minimum/default/maximum without putting game data rules in `client/cl_input.c`; WC3 uses it for Reforged preferences
and W3I force-zoom flags. Scripted camera state remains game/server owned. See [WC3 Reforged camera zoom](../games/warcraft-3/camera-zoom.md).

SDL window events remain client-owned. Events that can change the OpenGL drawable (`MOVED`, `RESIZED`, `SIZE_CHANGED`, and `DISPLAY_CHANGED` on SDL versions that provide it) call the mandatory renderer `WindowChanged` export. The renderer only marks drawable state dirty at that point; the next `R_BeginFrame` re-queries the drawable once after event pumping has completed. This preserves the client/renderer boundary and avoids steady-state drawable polling.

Quitting comes in three ways, and all of them run `quit` (`CL_Quit_f`, which tells a LAN host before `Com_Quit`):
the window's close button (`SDL_WINDOWEVENT_CLOSE`), the console or a binding, and `SDL_QUIT`. SDL's own signal
handler turns SIGTERM and SIGINT (a desktop logout, `kill`, Ctrl+C in a terminal) into `SDL_QUIT`; until 0.3.0 the
game's loop dropped it, so a logout or `kill` left the game running until SIGKILL. `CL_InputEvents` handles it
first, ahead of the loading screen and movie filters (test `client_input.sdl_quit_runs_quit`). The launcher
(`CL_LauncherEvent`) and the editor (`ed_main.c`) handle `SDL_QUIT` in their own loops.

### 3. CL_SendCommand

Input writes `clc_input` to the netchannel message buffer. `CL_SendCommand` flushes queued commands through
loopback or UDP; `SV_ParseClientMessage` validates input and invokes the mandatory game `ClientInput` export on
the client's assigned player edict. The game owns movement and camera constraints. See [shared input](shared-input.md).

### 4. CL_PrepRefresh

Builds the render scene:
- Sets the camera view origin and angles from `cl.viewangles`.
- Calls `CL_AddEntities` which iterates `cl.entities` and calls `V_AddEntity` for each visible entity. Entities with the `EF_NODRAW` flag are skipped.
- Client-side temporary effects (`client/cl_tent.c`) add short-lived visual-only entities such as blood splats and hit sparks.

`CL_AddEntities` samples the runtime `cl_debug_entities` diagnostic CVar once
at the beginning of each scene entity batch and passes the resulting Boolean
to `V_AddClientEntity`. This avoids repeated named CVar searches for every
entity when diagnostics are normally disabled. A subsequent scene rebuild
resamples the flag, so console toggles still take effect without storing a
long-lived CVar pointer. Model conversion, interpolation, scene order, and the
existing once-per-second paused-construction diagnostic are unchanged. The
`client_entities.debug_mode_samples_once_per_batch_and_tracks_runtime_toggle`
regression covers repeated entity conversion and toggling between batches.

### 5. SCR_UpdateScreen

Calls into the renderer API:

1. `R_BeginFrame` — clear colour/depth, update matrices.
2. `R_RenderFrame` — draw all entities, terrain, water, particles.
3. `ui.DrawFrame` — draw the active client-side UI screen.
4. Console overlay draws debug text.
5. `R_EndFrame` — present the frame.

### WC3 transient ribbon lifetime

MDX ribbon geometry is authored by a model emitter, but its live edge history is
renderer-owned (`trail_t`) and keyed by render-entity number. This follows the
Quake 3 temporary-effect boundary: the game supplies the emitter/material data;
the renderer owns the transient presentation pool and advances it once per view.

When an entity disappears without a death/decay render (for example, an impact
immediately frees its edict), `games/warcraft-3/renderer/mdx/r_mdx_ribbons.c`
copies each live trail into the global detached-ribbon list. The next view ages
and draws those copies through the normal MDX material path, fading edge alpha by
age until the authored ribbon lifespan expires. If the same entity number is
drawn again, its detached copies are discarded before live emission resumes.

The list is presentation-only: it does not keep an edict alive, alter server
state, or own model assets. `MDLX_ForgetRibbonModel` removes both the model's
live ribbon registry entry and detached copies before model release. The
headless renderer tests cover the one-frame detach delay, expiry, reattachment,
and entity-number reuse paths.

## Camera samples

`playerState.viewangles` is the only view orientation on the wire: Euler degrees in `ROTATE_ZYX` order `{pitch, roll, yaw}`. Do not send a parallel quaternion — Euler→quat is lossless, quat→Euler is not.

`CL_ParsePlayerInfo` copies `vieworigin`, `viewangles`, `distance`, `fov`, `znear`, and `zfar` onto `viewDef.camerastate[]`. When the first snapshot with a valid projection (`fov > 0` and `zfar > 0`) arrives after `CL_ClearState` or `CL_RestartRefresh`, both `camerastate[0]` and `camerastate[1]` are seeded from it so a map that pauses on frame 0 never interpolates at `lerpfrac = 0` against a zeroed camera (`net.first_playerinfo_seeds_both_camera_samples`). Clip planes are required camera samples, same as `fov`: the game must author them on `playerState` through `player_set_lens` so FOV and clip cannot be written apart. Zero is a real value, not a keep-previous sentinel. Gameplay defaults live in `CL_GameDefaultCamera` (`WC3_CAMERA_DEFAULT_*`); Input controls do not invent clip. The game supplies full focus XYZ, including actor eye height where needed. `Matrix4_getCameraMatrix` converts both snapshots with `Quaternion_fromEuler`, slerps, and builds the orbit view with `Matrix4_fromViewQuat`. Do not pack a non-Euler value such as camera height into a component; put a real Euler on the snapshot. Height belongs in `vieworigin.z`.

Terrain-relative cameras keep the camera's smoothed ground plus authored offset in each `camerastate` sample.
`CL_PredictCameraPosition` rebases Z by `cameraHeight(new XY) - cameraHeight(old XY)` before changing either sample's XY.
The same helper handles immediate input and prediction reapplied to an unacknowledged server snapshot.
`playerstate` retains the authoritative sample.

At render time, `Matrix4_getCameraMatrix` replaces the linearly interpolated camera ground with the ground at
the rendered XY. The authored height offset still interpolates between the snapshots. A fixed XY already shares one base.
The client uses the same [smoothed ground](../games/warcraft-3/camera-height.md) as the game when composing a camera sample.
The renderer includes the current terrain deformation at all three sample points, so the adjustment preserves its local
change relative to the interpolation between the two sample locations.
The resulting `viewDef.target` accompanies the projection matrix and is used by drag-plane tracing and shadow focus. The same final
orbit view is inverted once to publish the rendered eye in `viewDef.camerastate[0].eye`; camera-relative effects such as the WC3 sky
model and particles use that eye. `renderer/r_trace.c` owns screen rays and picking. Its drag plane uses the rendered target to
track the camera across changes in ground height. Absolute-height cameras keep ordinary XYZ interpolation.

`viewoffset` and `eyeoffset` are copied onto each `camerastate` sample as well. They are game-evaluated transient offsets
(camera shake): `Matrix4_getCameraMatrix` lerps the two samples, adds them to the look-at target and the derived eye, and
rebuilds the view with a world-up `lookAt`. The client holds no waveform, rate or mode for them, which is the
[game/client boundary](game-client-boundary.md) in practice. Covered by
`client_camera.server_view_offsets_interpolate_onto_target_and_eye` and
`net.playerinfo_view_offsets_roundtrip_into_camera_sample`.

Without offsets the orbit view is also rebuilt with a world-up `lookAt` (`CL_GameCameraUsesWorldUp`), which keeps low
shots upright. A camera looking straight down (Warcraft III's angle of attack 270, pitch -360 on the wire) leaves that
basis no horizontal direction: the eye's float noise chose the facing, and probe tg1 showed the scene turned 180
degrees where 1.29.2 shows the authored rotation up (#957). Within 0.001 of the distance of vertical the client keeps
the orbit quaternion's own view, which already holds the yaw. Covered by
`client_camera.straight_down_keeps_the_rotation_facing_up`.

Regression coverage: `net.camera_prediction_preserves_terrain_offsets` exercises repeated predictions and pending/acknowledged
packets; `client_camera.terrain_offsets_interpolate` checks the actual projection and absolute-height path;
`client_camera.rendered_eye_tracks_orbit_distance` locks the derived eye used by camera-relative rendering;
`renderer_view.pan_plane_uses_rendered_target` checks screen-ray intersections across exact-height changes and a moving rendered
plane. Run `make test` for all three, `make test-client-camera` for the focused projection check, or the in-engine command
`build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'client_camera.*' +com_frame_limit 100`.

Native camera angles convert at the game boundary; see [coordinates and camera angles](https://github.com/saschb2b/open-work-work/blob/main/AXIS.md) for the
Warcraft III camera mapping. The historical `{pitch, roll, yaw}` shorthand describes view Euler
components, not interchangeable native gameplay angles.

## Entity Interpolation

The client keeps two snapshots per entity: `prev` and `current`. `CL_PrepRefresh` blends between them using a fraction derived from `cl.time` and the server frame interval, producing smooth motion even when the client render rate exceeds the server tick rate.

The animation frame is passed on as two samples, `renderEntity_t.oldframe` and `frame`, and the renderer lerps the
poses between them. An entity whose `entityState_t.flags` carry `EF_FRAME_CLOCK` gets `RF_FRAME_CLOCK`, and the game's
renderer turns its two samples into the one frame shown at `lerpfrac`, forward across a loop of its sequence
([doodad animation](../games/warcraft-3/doodad-animation.md#render-rate-frames)). The client itself never evaluates
a frame. Because the renderer writes the frame it shows into the scene entity, and `CL_AddEntities` reuses scene
entities between snapshots, a clock entity joins the moving list and `CL_UpdateMovingEntity` copies both samples
back every frame (`client_entities.a_frame_clock_entity_gets_its_two_samples_every_frame`).

`V_RenderView` keeps a presentation-only scene clock across frames so paused views can submit cached entities with `deltaTime = 0`. When a map pauses before the first active client frame (for example, an opening difficulty dialog calling `PauseGameOn`), `V_RenderView` still builds the initial world `viewDef` once with `deltaTime = 0` before freezing subsequent paused frames (`client_camera.first_paused_world_frame_builds_initial_view`). Map/session server time can restart from zero while the process and renderer remain alive, so `V_AdvanceSceneTime` treats `now < last` as a new render epoch: it resets `view.time` to `now` and emits zero delta for that frame. The non-active preview path applies the same non-wrapping elapsed-time rule. Never subtract a retained `DWORD` scene timestamp from a newly reset map clock without this epoch check; unsigned wrap otherwise looks like roughly `2^32` milliseconds and can burst particles/animations/effects for one frame. The regression is covered by `net.scene_time_rewind_starts_a_new_render_epoch`.

## Console and HUD

`cl_console.c` maintains an in-game console that can be toggled with the tilde key. `cl_scrn.c` coordinates frame presentation and the UI draw pass.

Server-authored layout controls normally dispatch their `onclick` command on left-button release. A command whose first character is
`+` follows the Quake held-command convention instead: `cl_scrn.c` dispatches it on mouse-down, captures the formatted command, and
sends the same command with a leading `-` on mouse-up even if the pointer has left the frame. This is generic input transport; game
modules may use it for press-and-hold controls without adding game-specific branches to `client/`.

Configstrings are also live server state, not connect-time-only metadata. A game-side `gi.configstring()` call reaches
`PF_Confignstring()`, which delegates storage to the generic server-owned `SV_SetConfigString()`. That helper clears
`sv.syncstrings[index]`; `SV_RegisterMedia()` uses the same path when it creates model/sound/image entries. `SV_QueuePendingConfigStrings()`
appends each unsynced value to every current client's reliable message before the normal spawned-client datagram. `PF_Unicast()` calls
the same helper before appending an immediate game payload, because layout authoring can allocate an image/font/model index and then
unicast a frame that references it in the same game callback. This guarantees the `svc_configstring` precedes the dependent layout in
the same outbound message instead of leaving a first-use frame temporarily bound to an unregistered slot.
`CL_ParseConfigString` keeps the already-loaded model/image handle when the resent path is unchanged; begin and same-map load
used to `ReleaseModel`/`LoadModel` every slot. A changed or newly filled slot still binds immediately
so late presentation models (after `CL_PrepRefresh`) stay coherent, except one that is
[only named](named-media.md#named-is-not-loaded) (`CS_LATER`). Do not mutate `sv.configstrings[]` directly for runtime values,
or already-connected clients may retain stale data. Keeping the mutation helper in `server/` also lets standalone server-network
tests cover the real resync implementation without linking the game-import wrapper in `sv_game.c`.

Low fixed configstrings may also carry compact references to resources already owned by a normal precache pool. For example, the
optional generic environment-light slots `CS_TERRAIN_LIGHT_MODEL` and `CS_ENTITY_LIGHT_MODEL` contain decimal `CS_MODELS` indices;
they do not duplicate model paths or create a second loader. The client resolves those references to model handles and copies the
generic `UI_PLAYERSTAT_LIGHT_PHASE` (`stats[30]`, the phase the game lights the world at) onto `viewDef_t`. It does not include a game header to do that. The active game renderer
evaluates those optional inputs into `ENVIRONLIGHT` samples (`terrainLight` / `entityLight`); draw paths consume the samples, not
the MDX handles. See [Environment Lighting](environment-lighting.md).

`CS_SCENE_FOG` is another low fixed generic presentation contract. Its payload is `style start end density r g b`; style 0 disables
scene-distance fog and positive styles enable it. `client/cl_view.c` parses the payload without game headers and reduces enabled values
to `viewDef_t`'s generic linear `fogStart` / `fogEnd` / `fogColor` fields. Richer producer-owned style/density semantics stay outside
the client until the renderer has a proven generic equation for them. Game renderers decide which world surfaces consume the view
sample; see WC3 [Environmental Terrain Fog](../games/warcraft-3/environmental-fog.md) for the first producer.

Server-authored text frames may also bind to live snapshot values instead of forcing a complete layout resend whenever a number changes.
`playerState.stats[16]` is the generic environment/day-phase clock (`UI_PLAYERSTAT_ENV_PHASE`).
`playerState.stats[18..21]` are reserved generic selection-UI slots (current/max health and current/max mana), serialized as the two
existing packed `NFT_LONG` stat pairs. `UI_STAT_SELECTION_HEALTH_TEXT` and `UI_STAT_SELECTION_MANA_TEXT` make `SCR_GetStringValue()`
format those values at draw time. Game modules may populate these reserved slots for a sole-selected entity; client layout code must keep
the binding generic rather than looking up game-specific entity types or rules.

`playerState.stats[23]` is the generic environment-presentation variant (`UI_PLAYERSTAT_ENV_VARIANT`). `FT_SPRITE` may opt into
`UIFLAG_SPRITE_STAT_SEQUENCE`; in that mode `frame.value` names the secondary `stats[]` slot whose value replaces an explicit `#N`
sequence selector before the ordinary `frame.stat` normalized `@ratio` phase is appended. This keeps variant selection generic and
snapshot-driven: the client does not need to know why a game chose sequence 0 versus sequence 1.

## Key Files

| File | Purpose |
|------|---------|
| `client/cl_main.c` | `CL_Frame`, `CL_Init`, `CL_ReadPackets` |
| `client/cl_input.c` | Input sampling, shared `+select` / `zoom` / `group` |
| `client/cl_parse.c` | Server message handlers |
| `client/cl_view.c` | Camera, `CL_PrepRefresh`, `V_AddEntity` |
| `client/cl_tent.c` | Temporary client-side effects |
| `client/cl_scrn.c` | Screen update and UI draw pass |
| `client/cl_console.c` | In-game console |
| `client/keys.c` | Key event dispatch and modifier-aware binding table (`bind SHIFT+1`) |
| `client/cl_control_groups.c` | Numbered control groups on `cl.groups`; `group` / `group add` / `group assign` |
| `common/net.c` | Loopback transport shared by client and server |

## See Also

- [Server-selected effects](server-selected-effects.md) — generic camera samples on the 32-bit player-state mask
- [WC3 cinematics](../games/warcraft-3/cinematics.md) — server Euler lerp, client quat slerp
