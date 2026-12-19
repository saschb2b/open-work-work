# Warcraft III Pause And Modal UI

## Contract

Open Work Work separates application/network progress from deterministic Warcraft III simulation time.

- `server/sv_main.c` owns the authoritative simulation pause gate. `SV_SetPaused(true)` stops `SV_RunGameFrame()`; it does **not** stop `SV_ReadPackets()` or client transport.
- `SV_SetPaused` publishes the authoritative state through the shared `paused` cvar, matching Quake II's client/server pause contract without widening snapshot structs.
- `games/warcraft-3/game/` owns Warcraft pause policy. `PauseGame` and single-client Quest-dialog ownership are combined before calling the generic `game_import.SetPaused` hook.
- `client/cl_window.c` owns transient server-authored modal windows such as Quest, Menu, Allies, Log, and Game Result. A topmost modal consumes input outside itself before persistent HUD/world handlers run.
- `client/cl_input_w3.c` owns WC3 camera/selection gestures. A modal cancels active pan, minimap drag, selection drag, hover, arrow scrolling, and edge scrolling.
- `client/cl_view.c` keeps submitting the cached world while `paused`, but does not rebuild the scene and sets `viewDef.deltaTime` to zero. UI and transport remain live while world animation and model-owned effects stay frozen.

Do not implement global pause by setting every unit's `paused` flag or by pausing every JASS timer. Those are object-level mechanics with different semantics.

## Server Data Flow

```text
PauseGame(true) / single-client Quest dialog opens
    -> G_SetScriptPaused / G_SetQuestDialogOpen
    -> G_RefreshPauseState
    -> gi.SetPaused(true)
    -> SV_SetPaused(true)
    -> SV_Frame keeps reading packets
       but does not call SV_RunGameFrame
```

For client-owned pause-owning modal windows, serialization precedes pause acquisition:

```text
UI_WriteWindow -> client parses and opens svc_window
    -> first modal without UI_WINDOW_NO_PAUSE sends pause 1
    -> G_SetClientModal(..., WC3_MODAL_CLIENT, true)
    -> G_RefreshPauseState
```

A window may combine `UI_WINDOW_MODAL | UI_WINDOW_NO_PAUSE` when it must capture world/camera input without freezing the
simulation. The Warcraft III Allies dialog and the result fallback use that combination; the latter preserves the existing
script-owned `PauseGame(true)` result lifecycle rather than acquiring a second client pause. Pause synchronization scans all
windows for a remaining pause-owning modal rather than assuming the topmost modal owns pause.

`UI_WINDOW_NO_ESCAPE` is separate from modal/pause ownership. The result window uses it so Escape is consumed without closing
the fallback; Continue/Load/Restart/Quit must run their explicit continuation commands before the window disappears.

Do not acquire the modal pause owner in the command that writes the window. The local client shares the authoritative
`paused` cvar and can observe it before reliable window delivery; modal-list synchronization makes the popup itself the pause
boundary. Closing a modal recomputes the list and sends `pause 0` only after the last modal is gone, matching Quake II's menu
stack lifecycle.

Modal FDF containing `DecorateFileNames` art must be serialized between `UI_SetCurrentClient(client)` and
`UI_SetCurrentClient(NULL)`. Esc-menu button backgrounds, borders, and highlights are symbolic war3skins keys; without the
recipient's race context they resolve to empty art even though the window packet, geometry, and pause handshake are valid.

`EscMenuMainPanel.fdf` declares `EscMenuBackdrop` outside `EscMenuMainPanel` because Blizzard's Esc-menu controller creates
and parents it at runtime. `EscMenuMainPanel` is authored with `SetAllPoints`, while the active `MainPanel` owns the assigned
`0.288 x 0.384` content size. Copy that size to `EscMenuMainPanel` and center it before serialization; otherwise title and
button anchors resolve against the full client canvas even though the separately sized decoration is correct. Center the
backdrop under that bounded controller and parent `MainPanel` beneath it so backdrop wire/draw order precedes controls. Hide
`EndGamePanel`, `ConfirmQuitPanel`, `HelpPanel`, and `TipsPanel` when opening the main menu; each is a sibling subtree and
otherwise overlaps the visible main panel.

FDF label offsets are serialized as `SHORT` values scaled by `UI_FRAMEPOINT_SCALE`, matching frame-point offsets. Decode the
scale in `SCR_LayoutDrawString`; adding the raw integer moves inherited Esc/Quest button labels tens of UI units off-screen,
while zero-offset titles continue to render and disguise the shared text-path regression.

While paused, `sv.time` and `sv.framenum` remain frozen. At `FRAMETIME` cadence the server still sends a snapshot packet with the frozen frame/time. This traffic is deliberate: `client/cl_main.c` disconnects after `CL_TIMEOUT_MSEC` (10 seconds) without a server packet, so returning from `SV_Frame` before transport would turn a long pause into `Connection to host timed out.`

On resume, `SV_SetPaused(false)` rebases only `sv.next_frame_msec` to the current monotonic `svs.realtime`. Wall-clock time spent paused is therefore discarded instead of becoming a burst of catch-up simulation frames, while transport/application realtime never moves backward.

## Client Render Pause

Quake II rebuilds `cl.refdef` only when unpaused and submits the cached refdef while paused. Open Work Work follows that lifecycle, with one additional requirement: WC3 MDX particle emitters run from `R_DrawEntities()` during `RenderFrame`, not while the client constructs its entity list. A cached entity list alone therefore still re-enters emitters.

Paused world submission must set `viewDef.deltaTime = 0`. Otherwise an emitter held on an active animation frame repeatedly accumulates and drains particles in `R_EmitParticles`; Instruments then reports the main thread continuously in `MDLX_RenderHeadEmitter -> R_EmitParticles -> R_SpawnParticle`, and the application appears hung at full CPU. Keep the raw client clock current during pause so resume receives only the next real frame delta rather than the whole paused duration.

### The HUD clock in a pause

1.29.2 holds the world, its effects and the day clock in a pause and keeps the HUD's models moving, under the game menu
and a choice dialog alike (#2108, Booty Bay at 1024x768): the portrait talks, the autocast border runs, the minimap's
camps pulse and a signal on it plays out. They all read the scene's clock here, so they froze, and a signal stayed until
the pause ended.

`viewDef_t.hud_ahead` is the pause time the HUD ran through so far, and `hud_step` is this frame's. `V_RenderView` adds
the real time of each paused frame, so the HUD's clock never jumps when a pause starts or ends. `CL_HudTime` stamps the
minimap pings, and `R_HudTime` plays portraits, sprites, pings and the camps' pulse. Anything of the world stays on
`viewDef.time` and `deltaTime`. Tests: `client_camera.a_pause_holds_the_scene_and_the_huds_clock_runs_on`,
`mdx_ui.hud_models_play_on_while_the_scene_stands_still`. Measure it again:

```sh
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-pause-hud.j tools/parity/probes/input-pause-hud.txt --side retail --size 1024x768
```

Only the host's program sets the `paused` cvar, so a LAN guest's HUD does not get this clock in a
[multiplayer pause](#multiplayer-pause) (read from the code, not run).

## Warcraft Pause Sources

`G_RefreshPauseState` in `games/warcraft-3/game/core/g_main.c` combines these sources.

| Source | State | Behavior |
|---|---|---|
| JASS `PauseGame(flag)` | `level.script_paused` | Global authoritative pause requested explicitly by map script. |
| Quest, F10 and other local modal windows | `level.modal_paused` | Only a sole connected client can pause play this way. |
| [JASS choice](jass-dialogs.md) | `level.modal_paused` and `level.pause.dialog` | A choice opened from running script lets the next script turn finish before acquiring the pause. |
| [Multiplayer pause](#multiplayer-pause) | `level.pause.by` | The match stays paused until released. |
| Finished match | `score_transition.terminal` | Releasing another owner cannot restart gameplay. |

## Multiplayer pause

Measured in 1.29.2 on LAN (two instances, Booty Bay, 2026-12-13, issue
[#554](https://github.com/saschb2b/open-work-work/issues/554)):

| What | 1.29.2 |
|---|---|
| Game menu in a multiplayer game | Pause Game first, Save Game, Load Game disabled; End Game's Restart Mission disabled |
| Pause | `PAUSE_GAME_NOTIFY`: "aguesty paused the game. <2 timeouts remaining>" to everyone, the name in its player colour |
| Timeouts | 3 a player: <2, <1, <0; then that player's Pause Game is disabled |
| Resume | any player resumes any pause, even one with no timeouts left: `RESUME_GAME_NOTIFY` "ahosty has resumed the game." |
| Referee | pauses with `PAUSE_GAME_NOTIFY_NO_TIMEOUT` ("obsy paused the game."), no count; the players' Resume is disabled during it |
| Observer | Pause and Resume disabled |
| While paused | every world dims to 0.40 of its brightness, the HUD does not; no selection and no order takes; chat works |
| The menu | stays open on the pauser's screen with Resume Game; open menus elsewhere turn Pause Game into Resume Game and back |
| F10 / Return to Game | closes the menu; the game stays paused |
| Auto-resume | none within 75 seconds |
| Score screen | Elapsed Time leaves the paused time out |

How it runs here:

| Piece | Where |
|---|---|
| `menu_pause_game` / `menu_resume_game` (the button), the timeouts, the lines, the dim | `games/warcraft-3/game/core/g_pause.c` |
| Who may press it (`G_PauseAllowed`): observers never, referees always, a player while it has timeouts | `g_pause.c` |
| Orders and selection refused while paused (`G_PauseRefuses`, a list of commands) | `g_pause.c`, called first in `G_ClientCommand` |
| Lines given while paused (the pause line, chat) written after the command, since the frame that writes messages does not run (`G_PauseFlushMessages`) | `g_pause.c`, called last in `G_ClientCommand` |
| The button: hidden in single player, Pause Game or Resume Game in multiplayer | `MenuConfigurePause` in `hud/hud_menu.c` |
| Open menus rewritten on pause and resume: `level.pause.menu_main` marks clients whose menu was last written on its main panel, and the rewrite carries `UI_WINDOW_REFRESH`, which the client drops when that window is closed | `G_PauseMenuShown`, `UI_RefreshMainMenu`, `client/cl_window.c` |
| The dim: `player_t.cinefade` 0.6, the black overlay the client draws over the 3D view only (`SCR_SetupViewBlend`), already on the wire | `g_pause.c` |

`level.pause` is not saved, so a loaded game starts unpaused with every player's three pauses. Whether 1.29.2 keeps the
count across a loaded multiplayer save is not measured (a guest could not join a loaded game under Wine).

Tests: `wc3_lan_pause.*` (`games/warcraft-3/game/tests/t_lan_pause.c`), `client_window.refresh_*`
(`games/warcraft-3/tests/test_client_window_refresh.c`); between two processes
`tools/lan_pair.py --guest native --pause`.

Each WC3 client tracks `quest_dialog_open`. Disconnect clears that ownership and recomputes pause state, preventing an abandoned modal from leaving the server paused.

## Modal Window Input

`CL_WindowModalActive()` is true when the client window list contains a modal window. `CL_WindowMouseEvent()` dispatches only
to the topmost modal and returns consumed even for clicks outside its bounds; `CL_WindowKeyEvent()` likewise scopes hotkeys to
that modal. Windows are retained from `svc_window` packets and removed locally by the client-owned close actions.

While a modal is active:

- mouse clicks are dispatched only to the active modal window;
- window hotkeys are dispatched only inside the active modal window;
- clicks in transparent space outside a modal are still consumed by the window manager;
- selection, Smart orders, minimap recenter/drag, control groups, middle-button pan, arrow-key scrolling, and edge scrolling are suppressed;
- any world drag already in progress is cancelled.

Persistent `svc_layout` layers remain a separate HUD path. New transient gameplay dialogs should use `svc_window` rather than
adding another modal layout layer.

### What an open window changes

Measured in 1.29.2 on 2026-12-19 (single player, Lost Temple, 1024×768,
[#2957](https://github.com/saschb2b/open-work-work/issues/2957)). The key that opens a window also closes it. Every
other window key does nothing there:

| Open window | Its key | The other keys tried |
|---|---|---|
| Game Menu | F10: the main panel closes, a page goes [back](in-game-menu.md#escape) | F9, F12: nothing |
| Quests | F9 closes it | F10, F12: nothing |
| Message Log | F12 closes it | F9, F10: nothing |

The window takes every key, so `bind F10 "cmd menu"` never runs while one is open and F10 did nothing here.
`UI_SetWindowKey` (`hud/hud_window_state.c`) gives the window a frame of no size with that hotkey and the action of
the window's own closing button. The client needs no rule for it. Such a frame takes no click, and the gamepad's
stick skips it. Allies (F11) and the multiplayer Messaging dialog (F12) follow the same rule, but a multiplayer game
was not measured.

While a window or a script's dialog is open, 1.29.2 also greys the HUD under it, and lights it again as the last one
closes:

| Greys | Stays |
|---|---|
| the four upper buttons, which also lose their key names | the minimap and its buttons |
| every command button, passives and cooling spells included | a button's number, autocast border and active outline |
| the items | the empty slots, item charges |
| the Hero icons and the idle worker icon | a Hero's unspent points, life and mana bars |

`G_SetClientModal` calls `UI_HudBlockedChanged` as the viewer's first window opens and the last one closes. It
sends those layers at once, since a paused game runs no tick that would. Their writers ask `UI_HudBlocked`, show the
DIS icon and leave out the click. Only the upper buttons did this before, and only under a script's dialog. Allies
and Messaging do not report themselves to the server (`UI_WINDOW_NO_PAUSE`), so the HUD stays lit under them. So
does the Cancel button while the player picks a target. Neither was measured.

Tests: `wc3_window_state.*`, `wc3_menu_escape_back.f10_*` and `client_window.its_own_key_*`. The scenes against 1.29.2:

```sh
cd tools/parity/probes
python3 input-probe.py input-menu-keys.j input-menu-keys.txt --size 1024x768
python3 input-probe.py input-menu-keys.j input-menu-options.txt --size 1024x768
python3 input-probe.py input-menu-grey.j input-menu-grey.txt --size 1024x768
```

## Time Semantics

The server skips `ge->RunFrame()` and holds `sv.time` still during a pause. Game timers, spells and camera
deadlines stay put. With only `PauseGame(true)` active, `G_PausedScriptTurns` consumes the elapsed time
supplied by `ge->PausedFrame` one turn at a time. This lets a sleeping trigger call `PauseGame(false)`
even while its reference timer stays frozen. A menu, a held choice, a LAN pause or a terminal result
also stops the [script clock](jass-timers.md#script-sleeps). Check ownership between turns because the
first wake in a batch can change it. See `wc3_jass_wake_clock.*`.

Each paused turn also runs the queued events and counts as a finished run, as a game frame does (`G_RunEvents`,
`jass_runevents`). Both were missing (#2994). A thread's first sleep waits for one finished run (`wake_run`), so one
started by a chat line could pause the game, sleep and never wake. Escape's trigger came only after the pause, so it
could not end one. In 1.29.2 four sleeps of one second held the game for about 4.3 s, which fits four times 11 turns,
with the game clock standing still. Test: `wc3_pause_from_event.*`.

**What the player can still do under `PauseGame`.** In 1.29.2 a right click, Hold's H, F1, a box over two units and the
number pad's 7 did nothing under the pause, also not once the game went on. Escape raised
`EVENT_PLAYER_END_CINEMATIC` at once. `G_PauseRefuses` (`core/g_pause.c`) drops what orders or selects, as in a
[multiplayer pause](#multiplayer-pause), and lets Escape pass. Test: `wc3_control_lock.*`. The scene against 1.29.2:

```sh
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-pause-orders.j tools/parity/probes/input-pause-orders.txt
```

1.29.2 times text messages out on real time whatever paused the game (#809). Measured
2026-12-13: Footman Frenzy's victory dialog after `PauseGame(true)` (its opening lines gone at 35 s), a script
dialog's pause (probe `dp.w3m`, #833) and the F10 menu (probe pz1: a 25 s `DisplayTimedTextToPlayer` line gone after
30 s in the menu). Instead the server calls `ge->PausedFrame(msec)` every `FRAMETIME` of real time while paused
(never under an external clock), and `G_PausedFrame` (`g_pause.c`) moves each showing line's `end_time` back by the
time stood still (`UI_AgeTextMessages`), then writes the faded layer. Early in a game an end may move before time 0;
`MessageAlpha` compares by wrap-around, and a faded line stops moving. Tests: `server_paused_frame.*`
(`test_server_paused_frame.c`), `wc3_paused_messages.*` (`t_paused_messages.c`). Not measured: a multiplayer pause,
and whether game speed scales a message's own duration.

`PauseTimer` / `ResumeTimer` remain separate JASS timer work; their native bodies are still stubs in `games/warcraft-3/game/api/api_misc.h`. Global pause does not make those object-level natives implemented.

`SuspendTimeOfDay` is a separate implemented clock control: it freezes only ordinary Warcraft daily-cycle progression and does not call the global server pause gate. `SetTimeOfDayScale` remains incomplete. See [Time Of Day](time-of-day.md).

## Known Pitfalls

- **Do not stop `SV_Frame` wholesale.** The server must continue `SV_ReadPackets()` so the close command can arrive and must continue sending traffic so clients do not time out.
- **Do not let paused wall-clock time become resume work.** Rebase `sv.next_frame_msec` when leaving pause; keep `svs.realtime` monotonic for application/network timing.
- **Do not use only frame hit-testing for a modal.** Transparent modal areas must still block world input, and camera edge/arrow scrolling has no pointer hit-test at all.
- **Do not globally pause multiplayer because one Quest dialog opened.** Quest ownership is local presentation; only the single-client session policy maps it to a simulation pause.
- **Do not equate modal input with simulation pause.** `UI_WINDOW_NO_PAUSE` exists for dialogs such as Allies that must block world input while time continues.
- **Do not make mandatory result/decision windows Escape-dismissable.** Use `UI_WINDOW_NO_ESCAPE` when explicit button commands own the continuation.
- **Do not conflate `PauseUnit` with global pause.** `PauseUnit` is WC3 entity state and intentionally has narrower gameplay semantics.
- **Do not keep rebuilding or advancing the world refdef while paused.** Cached MDX entities still execute model render code, so submit them with zero `deltaTime` or particle emitters can saturate the main thread.

## Verification

Build and test:

1. Start a single-player campaign map and begin movement/combat/construction.
2. Open Quests. Verify unit/combat/construction state and `sv.time` remain unchanged while rendering/UI stay responsive.
3. Leave Quests open for more than 10 seconds. Verify no timeout/disconnect occurs.
4. While Quests is open, verify arrow keys, edge scroll, middle-button pan, minimap drag, selection, Smart orders, and control groups do nothing.
5. Click Done. Verify the dialog closes, the next simulation step resumes normally, and there is no fast-forward burst.
6. Reopen/close Quests repeatedly to verify pause ownership does not become stuck.
7. In a multi-client session, open one player's Quest dialog and verify the authoritative simulation continues.
8. Exercise a map calling `PauseGame(true)` and release the pause through a client/server action that calls `PauseGame(false)`; verify the same scheduler and timeout behavior.

## See Also

- [UI Flow](architecture/ui-flow.md)
- [JASS Native Coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md)
- [Triggered Dialogue](triggered-dialogue.md)
- [Runtime Architecture](../../architecture/runtime.md)
