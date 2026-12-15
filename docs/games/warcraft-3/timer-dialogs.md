# Timer Dialogs And Mission Countdowns

Open Work Work implements ordinary Warcraft III mission countdowns as a JASS timer plus the stock `TimerDialog.fdf` presentation. Campaign code such as a Human05-style survival countdown does not need a mission-specific HUD.

## Runtime Ownership

The simulation timer remains authoritative ([JASS timers](jass-timers.md) has how it counts and expires):

```text
CreateTimer / TimerStart
        |
        v
GTIMER.duration / remaining
        |
        +--> expiration callback and timer-expire events
        |
        v
TIMERDIALOG handle
        |
        v
UI\\FrameDef\\UI\\TimerDialog.fdf
```

A `TIMERDIALOG` stores only presentation state and a pointer to the existing `GTIMER`. Destroying or hiding a dialog never destroys, pauses, resumes, or reschedules the associated timer.

The fixed `level.timer_dialogs[MAX_TIMERDIALOGS]` registry gives JASS light handles stable map-lifetime addresses. Each slot stores the timer association, title, optional title/time colours, and a client visibility mask.

## Implemented Natives

The ordinary campaign path is implemented:

- `CreateTimerDialog`
- `DestroyTimerDialog`
- `TimerDialogSetTitle`
- `TimerDialogSetTitleColor`
- `TimerDialogSetTimeColor`
- `TimerDialogSetRealTimeRemaining`
- `TimerDialogDisplay`
- `IsTimerDialogDisplayed`

`TimerDialogDisplay` follows the existing `currentplayer` convention. Inside a local-player branch it changes only that Warcraft player-number visibility bit; outside a local branch it applies to every client slot's `ps.number`. Client slot indexes and Warcraft player numbers are not interchangeable, so the all-client mask is built by mapping each slot to its player number. The visibility mask is presentation state and does not alter the gameplay timer.

Titles pass through `G_LevelString()` before being copied into dialog state, so ordinary `TRIGSTR_` mission strings use the existing map-string resolution path.

RGBA arguments are clamped to byte range before they reach the FDF string frames.

`TimerDialogSetRealTimeRemaining` replaces one dialog's displayed countdown with a wall-clock deadline. Other dialogs
sharing its timer still read the simulation timer, and restarting or pausing that timer leaves the override alone.
The override continues during `PauseGame` through the server's paused presentation callback. Positive overrides
display whole seconds rounded down and settle at `00:00:00` on expiry. Passing zero or a negative value explicitly
clears the digits until another positive value is set. Measured on 1.29.2 in
[#2017](https://github.com/saschb2b/open-work-work/issues/2017#issuecomment-7720904305).

## HUD Presentation

`UI_LoadHudTimerDialogs()` binds the stock generated `TimerDialog_t` tree from:

```text
UI\\FrameDef\\UI\\TimerDialog.fdf
```

Every dialog displayed to a player is drawn, in **one row** at the top-right of `hud.corner`, the full-width HUD
anchor: at the screen's edge on a 16:9 screen, while the leaderboard and the
[multiboard](multiboard-and-texttag.md#hud) hang at the 4:3 HUD's edge under the resource bar, where a dialog shown
after them overlaps them ([boards and timer dialogs](multiboard-and-texttag.md#boards-and-timer-dialogs)). This
is 1.29.2's layout, measured on a probe map (a copy of `(2)BootyBay.w3m` that creates and displays a 90 s "Short"
dialog, then a 3725 s "Long" one; issue #474):

- the first displayed dialog is rightmost, the next one to its left, and so on;
- each is the stock frame at the file's own width (`0.17`), and the pitch is one width with no gap;
- all share one top edge.

The row's top edge uses the same `0.035` vertical offset as the first Hero shortcut, with the Hero controls' `0.006`
edge inset mirrored to the right edge of the screen. Row order is slot order in `level.timer_dialogs`, which is
creation order until a destroyed dialog's slot is reused. The backdrop, title and value keep the file's own anchors:
the value right-aligned `0.01` inside the right edge, the title from `0.01` inside the left edge.

`UI_WriteTimerDialogs()` writes the one stock `TimerDialog_t` tree once per visible dialog into the same layer,
moving the root's `TOPRIGHT` point a width further left each time. `UI_CopyFrameBase` gives every write of a
`frameDef_t` a new frame number, and children resolve their parent and anchors to the latest write, so each copy
owns its title and value.

The runtime updates:

- `TimerDialogTitle`
- `TimerDialogValue`

through the dedicated `LAYER_TIMERDIALOG` server-authored layout layer. The new layer is appended after existing WC3 layers so older numeric layer assignments do not move.

A dialog starts hidden. Once displayed, `G_UpdateTimerDialogs()` checks connected clients after JASS timer/event work each server frame. It resends the timer layer only when:

- a dialog was displayed, hidden, created or destroyed for that player;
- title or colour state was dirtied; or
- the displayed whole second of **any** dialog the player sees changed. `level.timer_dialog_shown_seconds[]` keeps
  the last second per dialog slot, so a tick of the second dialog in the row resends the row too.

This avoids rebuilding unrelated HUD layers every frame.

The displayed value is zero-padded `HH:MM:SS`, hours shown at zero too, as 1.29.2 draws it: a probe map (a copy of
`(2)BootyBay.w3m` with a 90 s and a 3725 s dialog, run in retail on a hidden display as in
[retail camera tracing](retail-camera-tracing.md#a-scripted-probe-on-a-hidden-display)) showed `00:00:39` and
`01:01:14`, and Sheep Tag 8.0's countdown reads `00:19:29`. We drew `MM:SS` before.

```text
00:30:00
00:09:07
01:01:14
00:00:00
```

Hours are not capped at two digits. The formatter uses the timer's remaining millisecond countdown; the timer callback remains governed solely by `G_RunTimers()`.

`UI_ShowInterface(false)` already hides every normal HUD layer except `LAYER_CINEMATIC`, so the timer dialog follows the existing cinematic/interface visibility policy without special-case code.

A timer dialog displayed while the map's `main()` runs stays hidden, as in 1.29.2; see
[Map Initialization](leaderboards.md#map-initialization).

### Title and time

1.29.2 ends the title where the time's box begins and cuts a longer title with "...". Measured 2026-12-14 at
1280x720 with `tools/parity/probes/timer-dialog-title.j` (its header has the commands):

| Title | 1.29.2 drew |
|---|---|
| `Next Payload Spawning:` (Footmen Frenzy FFA) | `Next Payload ...` |
| `A much longer title than the dialog has room for:` | `A much longer ti...` |

The cut falls between characters, a space before the dots kept. The kept text ended 0.078 and 0.093 right of the
title's start. The time's `0.06` box begins 0.09 from it (`0.17 - 0.01 - 0.07`), so the title's right edge is about
that box's left edge, not `TimerDialog.fdf`'s `RIGHT, "TimerDialogValue", RIGHT, -0.01`. That anchor reaches over
the time. Drawn there whole, Footmen Frenzy FFA's title ran into its countdown (`Spawning:00:04:59` overlapping).

`UI_LoadHudTimerDialogs` sets the title's `RIGHT` on the value's `LEFT` and `UILABEL_ELLIPSIS` in its label. The
client (`SCR_EllipsisText`, `cl_layout.c`) draws a text wider than its frame as the longest prefix that fits with
`...` after it. A cut never splits a `|c` colour code, a `|r` or a UTF-8 character (protocol 71). Tests:
`wc3_timer_dialog_title.*`, `client_layout.an_ellipsis_label_*`.

## Reconnect And Save/Load

`G_ClientBegin()` writes the current timer-dialog layer so a connecting/reconnecting client receives the authoritative presentation state.

Save format version 23 persists:

- all fixed timer-dialog slots and `inuse` lifecycle state;
- timer association through `F_TIMER` relocation;
- title and colour state;
- client visibility mask; and
- JASS `timerdialog` handle identity through a stable slot-index codec.

The `svc_layout` payload and real-time override are transient. After `ReadGame()`, each restored dialog shows its
bound timer again, as measured in 1.29.2, and the game republishes the restored presentation on the next frame.

## Known Limits

`TimerDialogSetSpeed` remains intentionally unsupported. It consumes its arguments but does not modify the gameplay timer or presentation until retail display-rate semantics are pinned down confidently.

A dialog's width is the file's `0.17`, as in retail; a title too long for it is not widened but cut with "..."
([title and time](#title-and-time)). More dialogs than fit
across the screen run off its left edge: the probe showed two, and retail behaviour past the screen width was not
measured. Row order follows slot order, so a dialog created into a destroyed dialog's slot takes that slot's place
in the row; whether retail orders by creation or by display was not separated (the probe did both in the same order).

A board first displayed while the client sees a dialog is not drawn until a dialog the client saw is hidden or
destroyed; one laid out at that moment while another dialog still shows hangs one dialog height below the row,
however many dialogs it holds (`UI_TimerDialogLeaderboardOffset`). Boards drawn before a dialog keep their own top.
See [boards and timer dialogs](multiboard-and-texttag.md#boards-and-timer-dialogs) (#485).

Title and colour state are shared authoritative dialog state. Only display visibility currently has per-client local-state semantics.

## Regression Coverage

The WC3 engine tests cover:

- non-null timer-dialog allocation from JASS;
- local visibility and `IsTimerDialogDisplayed`;
- the real-time override continuing during pause, normal timer behavior, and restoration of the bound display
  after reload (`wc3_timer_dialog_real_time.*`);
- title and clamped/independent RGBA state;
- destroying a dialog without destroying its timer;
- zero-padded `HH:MM:SS` countdown formatting (`wc3_timer_dialog_hours.*`);
- the row of several dialogs, its order, pitch and shared top edge, and a resend when any of them ticks
  (`wc3_timer_dialog_row.*`, against a fixture `TimerDialog.fdf` 0.163 wide); and
- a long title cut with "..." where the time's box begins (`wc3_timer_dialog_title.*`, and the client's cut in
  `client_layout.an_ellipsis_label_*`); and
- save/load restoration of timer-dialog state and JASS alias identity.

See [JASS Native Coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md), [Save/Load](save-load.md), and the engine-wide [UI System](../../architecture/ui-system.md).
