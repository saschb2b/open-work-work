# JASS Timers

How `CreateTimer`, `TimerStart` and the timer-expire events run in the game module, and what 1.29.2 does with
periods shorter than the server frame. Timer dialogs, the HUD countdowns that show a timer, are in
[timer dialogs](timer-dialogs.md).

## Ownership

| Piece | Where |
| --- | --- |
| Timer pool `level.timers[MAX_TIMERS]`, `gtimer_t` | `games/warcraft-3/game/g_local.h` |
| Start, pause, resume, destroy, `G_RunTimers` | `games/warcraft-3/game/core/g_timer.c` |
| Natives (`TimerStart`, `TimerGetElapsed`, `PauseTimer`, ...) | `games/warcraft-3/game/api/api_misc.h` |
| Expiry triggers (`TriggerRegisterTimerExpireEvent`) | `jass_calltriggerwithtimer` in `games/warcraft-3/jass/jdo.c` |

A timer is a countdown in ticks of 0.1 ms (`TIMER_TICKS_PER_MS`, 64 bits): `duration` is the period, `remaining`
the time left. `G_TimerTicks` turns a script's seconds into ticks, rounded to the nearest one, and `G_TimerSeconds`
turns them back for `TimerGetElapsed`, `TimerGetRemaining` and `TimerGetTimeout`. `G_TimerStart`,
`G_TimerPause` and `G_TimerDestroy` bump `generation`, which drops a callback queued for an older run. A save
stores the countdown as it is, so a loaded timer resumes with exactly the time it had left; there is no
clock-absolute deadline to rebase. It also stores each timer's latest start order, the level's last assigned order,
and any negative script timeout, so a new start after loading can join a tie behind the existing timers.

A negative timeout schedules at the same minimum period as zero. `TimerGetTimeout` returns the negative input.
`TimerGetElapsed` is zero until expiry, then returns that input. Retail measured −1.0 at expiry and afterward, with
the zero timer reading zero throughout ([#1947](https://github.com/saschb2b/open-work-work/issues/1947)).

`G_TimerExpire` re-arms a periodic timer before its callback and expiry triggers run, so `duration - remaining` is 0
there. 1.29.2 reads the whole timeout instead: 0.500 in a 0.5 s periodic callback on all 82 expiries
(`tools/parity/probes/moon-well.j`, #1796). `TimerGetElapsed` answers the timeout when the timer is the one whose
expiry runs (`jass_getcontext(j)->timer`) and no time has passed since the re-arm; later in the period, or after a
wait in the callback, it counts up from 0 as before.

On Lost Temple (TFT, 1.29.2), call `SetCameraPosition(512, -512)` at the end of `main`. Read the target
with `GetCameraTargetPositionX/Y` immediately, in a zero timer and at 0.25 s. The three readings were
(-6784, -2752), (512, -512) and (512, -512). Before #2315 the zero timer still saw the start.
`G_StartScripts` now applies completed camera positions after the initial JASS pass, before `G_RunTimers`.
The getters still read `ps.vieworigin`. Timed pans and controllers keep their ordinary frame updates.
`wc3_camera_startup.*` covers the two paths.

On an empty 52×52 map retail's first sample varied from about (491, -491) to (512, -512).
The game uses the completed position for an instant move. It does not model variable render time during loading.
An ordinary timer that moves the camera and schedules another zero timer is a separate case. See the
[timing controls](https://github.com/saschb2b/open-work-work/issues/2315).

## Periods shorter than a frame

The server frame is `FRAMETIME`, 100 ms. `G_RunTimers` runs once a frame and plays that 100 ms through the timers
in time order:

1. Find the running timer with the least time left that ends within what is left of the frame (`G_NextTimer`).
   On a tie, the earliest start wins. Restarting a timer gives it a new place in that order.
2. Count every running timer down to that moment (`G_AdvanceTimers`), so `TimerGetElapsed` and
   `TimerGetRemaining` read the moment of this expiry.
3. Expire it: reload a periodic timer, then run its callback and its expiry triggers **at once**, each until it
   finishes or waits (`jass_resume` on the new coroutine; `jass_calltriggerwithtimer` runs trigger actions
   immediately). A callback that starts, pauses or destroys a timer changes what step 1 finds next.
4. Repeat; then count the rest of the frame off every timer.

The same pass delivers ranged instant shots and Storm Bolt impacts between timer expiries (#2420, #2337).
`skills/s_hit_clock.c` gathers candidates once at frame start from the current swing's damage point or the
bolt's remaining horizontal distance divided by its speed. The list is temporary. Equal deadlines keep timers
first and then entity order. Each hit rechecks the move and deadline because a prior callback can interrupt
the swing, remove the victim or move it. New moves and changed deadlines still get the normal entity pass.
The cooldown keeps its carry between swings. Only the instant hit counts from the observed attack event.

Lost Temple, 1.29.2 and native, with `tools/parity/probes/rifle-hit-clock.j`: six Riflemen started 31 ms apart,
three interrupted on their first attack. All 24 hits followed the attack event by 170 ms (`hrif.dmgpt1`).
Previously one took 138 ms and 23 took 200 ms. With `storm-bolt-clock.j`, poll BPSE every 20 ms after EFFECT.
At 100 and 150 units both engines first saw the stun at 120 and 160 ms respectively. Both used to take 220 ms
here. Use distance at EFFECT because placement can shift the units. Height affects the drawn path only.
The tests in `t_hit_clock.c` read a running timer from the damage trigger and cover removal before impact.
The original unpaused #2337 pairs still differ in placement and movement. A bolt at 134 units now shows
BPSE after 140 ms and one at 433 after 440 ms (previously 220 and 520). Retail measured 160 ms at 146 and
410 ms at 451, with the second victim moving to 442. The stationary controls isolate travel from movement.

A period never reloads below `TIMER_MIN_PERIOD`, one tick (0.1 ms), so a 0.0 s or a 0.00005 s periodic timer expires
10000 times a second, as in 1.29.2, instead of stalling the frame.

Units, missiles and buffs still move once a frame: a map that slides a unit on a 0.02 s timer moves it five times
between two frames, and the client draws the last position. That is the same picture retail gives at 10 frames a
second of simulation, but it is not a finer simulation.

Until issue #811, `G_RunTimers` took one frame off each timer and expired it at most once, so every period
under 0.1 s ran at 10 Hz, and the callbacks were queued and all ran at the frame's end with the frame's time.

### Measured in 1.29.2

Probes `tools/parity/probes/timer-subframe.j` (2 s) and `tools/parity/probes/timer-subframe-order.j` (1 s), each
a one-player map with nothing else on it:

| Timer | Expiries | Notes |
| --- | --- | --- |
| 0.02 s periodic | 100 in 2.000 s | every expiry saw a `TimerGetElapsed` of its own (0 repeats) |
| 0.0 s periodic | 20012 in 2.000 s | 20012 distinct elapsed times; never hangs |
| 0.00005 s periodic | 10002 in 1 s | same as 0.0001 s: the period floor is 0.1 ms |
| 0.0001 s periodic | 10002 in 1 s | |
| 0.0005 s periodic | 2000 in 1 s | |
| 0.001 s periodic | 1000 in 1 s | |

A 0.05 s timer (`b`, started first) and a 0.03 s timer (`a`) expired in this order, with the reference timer's
elapsed time: `a0.0300 b0.0500 a0.0601 a0.0900 b0.1000 a0.1201 b0.1500 a0.1500 a0.1801 b0.2000 a0.2100 a0.2401`.
Retail runs each expiry at its own moment, in time order, and the timer started first goes first on a tie.

A second probe restarted one of two tied 0.5 s timers and started a 0.45 s timer last. Retail fired the 0.45 s timer
first, then the original 0.5 s start, then the restart. Five timers started in reverse creation order likewise
fired in start order (`tools/parity/probes/jass-timers.j`, [#1947](https://github.com/saschb2b/open-work-work/issues/1947)).

Open Work Work matches these ordering and cadence checks (`t_timer_subframe.c`, `t_timer_floor.c` and
`t_jass_timer_start_order.c`). Retail's
two extra expiries per second (10002 rather than 10000) are not modelled. Until issue #879 the countdown was in whole
milliseconds and a 0.0 s timer fired 1000 times a second here.

Run them again with:

```bash
D=$(cat .wc3data)
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save new.w3x
build/bin/maptool -script new.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -j tools/parity/probes/timer-subframe.j -save timer-subframe.w3x
python3 tools/oww.py retail timer-subframe.w3x --result timer-subframe.txt --timeout 180
grep -o 'PR [^"]*' build/retail/timer-subframe.txt
```

The same with `timer-subframe-order.j` and `--result timer-subframe2.txt`.

## Script sleeps

`TriggerSleepAction` issued inside a timer expiry counts from the expiry's position within the frame
(`level.timer_at`). When that deadline falls before the frame ends, the thread can resume in the upcoming script
pass. During a resumed slice outside a timer expiry, the native requests the first script frame strictly past its
deadline. This gives another exact 1.0 s wait a cadence of 1.1 s. The VM saves the remaining delay as before.
`PolledWait` in `Blizzard.j` checks a timer between sleeps and inherits the sleep cadence.

The probe `tools/parity/probes/jass-sleep-phases.j` registers actions for three timed events and
starts each group of sleeps together. These are elapsed seconds in 1.29.2, read from a reference timer.

| Timer expiry | Sleep 0.020 | Sleep 0.033 | Sleep 0.050 | Sleep 0.099 / 0.100 / 0.101 |
| --- | ---: | ---: | ---: | ---: |
| 0.300 s | 0.100 | 0.100 | 0.100 | 0.100 |
| 0.337 s | 0.063 | 0.063 | 0.063 | 0.163 |
| 0.375 s | 0.025 | 0.125 | 0.125 | 0.125 |

Eight consecutive 1.0 s sleeps from a resumed thread took 8.7985 s in retail and 8.8000 s here. Some sequential
short waits still differ, including 0.050 s (0.200 s in the retail sequence and 0.100 s here). The matched rows
and phase measurements are tracked in [#1946](https://github.com/saschb2b/open-work-work/issues/1946).

### Sleep order measured in 1.29.2

On TFT Lost Temple, start a thread at 0, 1.337, 2.375, 3.300, 4.337 and 5.375 seconds. After a 0.1 s wait,
launch two children with `ExecuteFunc`. Each child and then the caller sleeps twice, logging its name and a
reference timer after each wait. Use 0.05 s for the first three groups and 0.1 s for the rest. In two runs all
24 wakes of the trio had one timestamp and the order child one, child two, caller. Elapsed times varied.

The VM used to visit the oldest coroutine first. For 0.05 s the caller ran first, and for 0.1 s each child
counted from the initial script phase and woke a frame early. `jass_resume` carries the resumed phase through
the immediate call. `jass_runevents` checks the newly appended threads for the same deadline and dispatch
and puts a waiting caller behind them. The saved list already preserves this order.

The [dialog control](https://github.com/saschb2b/open-work-work/issues/2275) separates wake order from the
pause itself. Repeat the first dialog of `tools/parity/probes/dialog-pause-timing.j` at 0, 8.337, 16.375 and
24.300 s, holding each for two wall seconds. Immediately before display, start a six-second sleeper and a peer
that waits 0.1 s then six seconds. Have the caller launch another six-second sleeper after its own 0.1 s wait,
just before it waits six seconds. In eight trials the peer and caller reached the long wait together, in that
order, 0.025 game seconds before the button event. Both resumed 0.10 to 0.30 game seconds after the event.
Both fresh sleepers kept their long waits, even the one started at the same instant as the caller's long wait.
The display-to-freeze interval varied. A common wake on dismissal would break both controls.

## Regression coverage

`games/warcraft-3/game/tests/t_timer_subframe.c` (`wc3_timer_subframe.*`): expiries per period for 0.02, 0.03 and
0.25 s and a one-shot 0.01 s timer, expiry triggers per period, the retail order of a 0.03 s and a 0.05 s timer
with a distinct elapsed time for every expiry, a 0.0 s period, and a callback that pauses its own timer.
`wc3_jass.paused_timer_drops_queued_expiration_action` in `t_game.c` covers a timer paused by another timer's
callback earlier in the same frame.
`wc3_jass_script_sleep_timing.*` checks expiry offsets, repeated whole-frame waits, and zero and negative script
sleeps.
`wc3_jass_sleep_order.*` checks two consecutive ties and an independent longer wait.
