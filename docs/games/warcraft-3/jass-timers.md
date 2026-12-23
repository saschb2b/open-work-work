# JASS Timers

How `CreateTimer`, `TimerStart` and the timer-expire events run in the game module, and what 1.29.2 does with
periods shorter than the server frame. Timer dialogs, the HUD countdowns that show a timer, are in
[timer dialogs](timer-dialogs.md).

## Ownership

| Piece | Where |
| --- | --- |
| Timer pool `level.timers[MAX_TIMERS]`, `gtimer_t` | `games/warcraft-3/game/g_local.h` |
| Start, pause, resume, destroy, `G_RunTimers` | `games/warcraft-3/game/core/g_timer.c` |
| Script turns and the waits due on each | `games/warcraft-3/game/script/wait_clock.c` and `games/warcraft-3/jass/jwait.c` |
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

`TriggerSleepAction` runs on a script clock. One turn takes 100 real ms at the nominal game speed.
`G_ScriptStep` derives the game time per turn from `G_GameSpeedTickMsec`. The simulation frame stays at
100 game ms. On TFT Lost Temple, start four consecutive one-second waits and a separate one-shot at the
same time. A 25 ms periodic timer counts pulses alongside a 100 s reference timer.

| Speed | Turn in game ms | Repeated 1 s wait in game seconds | One-shot timer |
| --- | ---: | ---: | ---: |
| Fast | 100 | 1.100 | 1.000 |
| Normal | 80 | 0.880 | 1.000 |
| Slow | 60 | 0.660 | 1.000 |

These are the recurring intervals in 1.29.2. The first wait depends on where it starts within the turn.
At 1.500 s on Fast the waking script saw 59 pulses and the tied one-shot saw 60 in both retail runs.
Running all sleepers after the timer pass reversed that order and missed turns at slower speeds.
`G_RunTimers` now visits turns alongside expiries, with a wake first on a tie. The VM takes the due
batch before executing it, ordered by deadline then sleep order. An ordinary event drain cannot deliver
a second turn. A speed change rescales just the outstanding portion of each wait at the next frame.

Use the expiry or turn position (`level.timer_at`) as the start time. Convert the request at timer
precision first because the literal 0.1 can parse as 100.0000076 ms. A resumed wait normally crosses
its deadline, giving 11 turns for 1.0 s. The turn accepting a dialog includes the caller's pending
one-turn wait. `PolledWait` in `Blizzard.j` checks a game timer between sleeps. A save has each thread's
remaining game milliseconds and whether it waits on the script clock. A sound wait or AI `Sleep` keeps
using game time.

The probe `tools/parity/probes/jass-sleep-phases.j` registers actions for three timed events and
starts each group of sleeps together. These are elapsed seconds in 1.29.2, read from a reference timer.

| Timer expiry | Sleep 0.020 | Sleep 0.033 | Sleep 0.050 | Sleep 0.099 / 0.100 / 0.101 |
| --- | ---: | ---: | ---: | ---: |
| 0.300 s | 0.100 | 0.100 | 0.100 | 0.100 |
| 0.337 s | 0.063 | 0.063 | 0.063 | 0.163 |
| 0.375 s | 0.025 | 0.125 | 0.125 | 0.125 |

Eight consecutive 1.0 s sleeps from a resumed thread took 8.7985 s in retail and 8.8000 s here.
On 2026-12-15 two runs matched 69 of 72 elapsed times each within 1 ms. At 0.300 s, 0.101 and 1.000 took
0.100 and 1.100 s in both retail runs, 0.200 and 1.000 here. At 0.375 s the third mismatch switched from
0.133 to 0.020. A second control launched 33 timer actions and 33 `ExecuteFunc` children together.
At 0.300 both groups took 0.200 for 0.101 in two runs. At 1.300 both took 0.100.

The original `jass-timers.j` sequence took about 0.2, 0.3 and 0.4 s for 0.05, 0.15 and 0.25.
Run its sequence from a 0.5 s timer alongside nine peers, each repeating one delay after the same
0, 0, 0.001, 0.010 and 0.020 s opening. The same three waits then took 0.1, 0.2 and 0.3 s in
two retail runs, as here. Removing the 25 ms periodic timer kept those three results. Adding a fixed
extra turn to fractional waits would break these controls.

Static analysis of `Warcraft III.exe` 1.29.2 explains both the recurring turn cadence and the
run-to-run variation ([#1946](https://github.com/saschb2b/open-work-work/issues/1946)):

- `TriggerSleepAction` (`0x4ae850` → `0x8cd210`) records the float timeout and yields the JASS VM
  (status `3`). `CTriggerAction` (`0x4fbdd0`) starts a `CAgentLongTimer` (`0x7fb820` → `0x7fb940`)
  on the real-time timer heap (`[0x115e9ec + 0x48]`) with `max(d, 0.0001f)` (`0x10db050`), with no
  fixed rounding or `+0.1 s` offset in `TriggerSleepAction` itself.
- The real-time timer heap advances on asynchronous wall-clock render frames (`0x5ea690` →
  `0x7f4820(&dt)`) whenever modal pause (`[CGameUI+0x298]`) is clear, so `PauseGame(true)` does not
  stop it while F10 and modal dialogs do.
- On expiry (`0x4f7ba5`), `CTriggerAction` sends net action `0x62` (`TriggerSleepComplete`,
  `0x4d7a80` → `0x4d36a0` → `0x5ae190`), which resumes the thread on the next network turn
  (nominally 100 real ms in single-player: 100/80/60 game ms on Fast/Normal/Slow, stepping in 25 ms
  simulation sub-frames).
- Because wall-clock render frames are uncoupled from game ticks, retail's game-time sleep duration
  is non-deterministic and even non-monotonic: on Lost Temple with a 100 s reference clock (avoiding
  the `1/128 s` = 7.8125 ms float32 quantization of `jass-timers.j`'s `100000.0` timer), sequential
  waits of `0.020`, `0.025` and `0.030 s` measured `0.2000`, `0.1000` and `0.1000 s`, and `0.101`
  and `0.125 s` measured `0.2250` and `0.2000 s`. Open Work Work models this deterministically as
  `floor(msec) + 1` game ms on the script-turn clock for resumed/script-turn waits (giving
  `floor(d / 0.1) + 1` turns, e.g. 11 turns for `1.0 s` = `1.10 / 0.88 / 0.66 s`) and `ceil(msec)`
  for non-resumed waits from timers and queued frame events (`api_trigger.h`, fixing earlier integer
  truncation on sub-millisecond and speed-scaled event waits).

### A sleep inside an expression

In 1.29.2 a statement waits for a function that sleeps wherever it calls it: `set x = f()`, `local integer y = f()`,
`return f()`, `if a and f()`, `elseif f()`, `exitwhen f()`, `f()` as an index, as an argument or in the middle of a sum.
After the sleep it goes on with the right value. What stood to the left of the call was read before it and is kept.
`tools/parity/probes/sleep-in-expression.j` has sixteen such threads, and ours writes the same 58 rows in the same
order ([#3393](https://github.com/saschb2b/open-work-work/issues/3393)). Only the first 0.3 s wait was a turn longer in
that run of 1.29.2, which depends on where it starts, as above.

A function that a native calls back is another matter: for a group's unit or a force's player, as a condition or as a
filter. 1.29.2 cuts it off at its sleep and never wakes it, neither the native nor the thread behind it waits, and a
condition that sleeps counts as false.

A thread here had frames only for the functions that a `call` or a plain `if f()` had started. Every other expression
ran to its end on another stack that could not wait, so a sleep in it dropped the rest of the function and of all its
callers without a word. [AMAI](player-ai-amai.md), a computer the community wrote, builds, trains and expands through
such calls and stood still at the first one. Now a thread has one stack of frames for statements and expressions alike
(`jexec.inc`), a sleep only stops stepping it (`jass_resumecoroutine`, `jthread.inc`), and a save has the frames and the
values that wait on them. Such a thread also skips World Editor's `debug` lines in a function that an expression calls.
They ran there.

### Sleep order measured in 1.29.2

On TFT Lost Temple, start a thread at 0, 1.337, 2.375, 3.300, 4.337 and 5.375 seconds. After a 0.1 s wait,
launch two children with `ExecuteFunc`. Each child and then the caller sleeps twice, logging its name and a
reference timer after each wait. Use 0.05 s for the first three groups and 0.1 s for the rest. In two runs all
24 wakes of the trio had one timestamp and the order child one, child two, caller. Elapsed times varied.

A matching Lost Temple control replaced `ExecuteFunc` with two `TriggerExecute` calls and a synchronous
`IssueImmediateOrder` (`EVENT_UNIT_ISSUED_ORDER`) from the resumed thread, sleeping `0.10 s` and `0.50 s`
twice. In 1.29.2 all four threads woke together on the same turn (`+0.200 s` for `0.10 s`, `+0.600 s` for
`0.50 s`) in sleep order `1, 2, 4, 3` on both wakes (`12431243`).

The VM used to visit the oldest coroutine first, and later only carried the resumed phase through
`ExecuteFunc` (`j == previous_coroutine->state`). For `TriggerExecute`, `TriggerExecuteWait` and
synchronous events triggered by a resumed thread, the child started in the initial phase and woke a turn
early (`+0.100 s` / `+0.500 s`) ahead of its caller. `jass_resume` now propagates `previous_coroutine->resuming`
to every coroutine synchronously resumed by a resumed caller; timers and queued frame events enter with
`previous_coroutine == NULL`. `jass_runevents` checks the newly appended threads for the same deadline and
dispatch and puts a waiting caller behind them. The saved list already preserves this order.

The [dialog control](https://github.com/saschb2b/open-work-work/issues/2275) separates wake order from the
pause itself. Repeat the first dialog of `tools/parity/probes/dialog-pause-timing.j` at 0, 8.337, 16.375 and
24.300 s, holding each for two wall seconds. Immediately before display, start a six-second sleeper and a peer
that waits 0.1 s then six seconds. Have the caller launch another six-second sleeper after its own 0.1 s wait,
just before it waits six seconds. In eight trials the peer and caller reached the long wait together, in that
order, 0.025 game seconds before the button event. Both resumed 0.10 to 0.30 game seconds after the event.
Both fresh sleepers kept their long waits, even the one started at the same instant as the caller's long wait.
The display-to-freeze interval varied. A common wake on dismissal would break both controls.

To separate the age of a wait from the hold duration, start older sleepers before a timer shows the
dialog. Also start waits of 0 through 0.300 s at 0.025 s intervals of requested duration at display.
On each wake start a fresh child and have both request six seconds. Record the reference timer and pulse
count at each request, button and wake. Repeat without a dialog and with 0.7, 2 and 7.5 wall seconds held.
Across the three holds, 18 of 39 parents reached their second wait on the opening turn in one retail
run, 17 in a repeat and 21 here. In all three runs exactly those parents resumed early, in reverse
request order. All 39 children kept the full wait even through the longest hold. In a separate sweep
an already overdue sleeper delivered on that turn kept its next wait too.

`level.pause.dialog` records the opening time plus one until the next turn finishes or the choice closes.
`wait_batch` records the original order of due requests whose deadline crossed the opening. Only a member
of that batch that waits again can resume early. `dialog_held` carries the release into the next simulation
frame even without a button trigger. The button preceded the tied timer and followed the final opening wake
by 25, 20 and 15 game ms on Fast, Normal and Slow. The next turn follows the button.

An idle partial turn cannot accept the pause. To check this, show the first choice after two 0.1 s
waits, then open another from a 5 s timer with no sleepers due. Count income on a 0.1 s periodic timer.
In two retail runs the first choice opened at 0.300, the long wait began at 0.400, the button ran at
0.425 and the caller woke at 0.525. The second button ran at 5.1499 with 51 income ticks. Accepting at
the empty 5.025 turn lost the last tick.

Repeat with a new zero wait at display, followed by a two-second wait. The button then ran at
5.275 or 5.300 in retail. Add a thread at 4.860 that waits 0.100 and then the same two seconds.
Both threads now reached the second wait at 5.025, the answer ran at 5.050 and only the newer
thread resumed early. The older one woke at 7.175. The same split held at 8.337 and 11.375.
`wait_overdue` lets an outstanding deadline from before display finish a partial turn. A new
zero wait alone has to wait for a complete turn. Retail's variable lag can still change how many
deadlines fit in an opening.

For `PauseGame(true)`, at 0.1 s start 0.7 and 2 s waits. At 0.540 s start another pair, request the
pause, start a third pair and let a separate sleeper release the pause. Repeat at 4.577 and 8.615 s with
holds of 0.15, 0.95 and 2.65 s respectively. Retail and native stopped at 0.550, 4.600 and 8.625 on Fast,
with 21, 183 and 344 pulses. A 0.05 s marker started with each pause fired only after release.
`jass_freezewaits` excludes the unused portion of the server frame. The [paused frame](pause-and-modal-ui.md)
advances only waits that existed before each elapsed turn. A newly started wait cannot inherit that time.

## Regression coverage

`games/warcraft-3/game/tests/t_timer_subframe.c` (`wc3_timer_subframe.*`): expiries per period for 0.02, 0.03 and
0.25 s and a one-shot 0.01 s timer, expiry triggers per period, the retail order of a 0.03 s and a 0.05 s timer
with a distinct elapsed time for every expiry, a 0.0 s period, and a callback that pauses its own timer.
`wc3_jass.paused_timer_drops_queued_expiration_action` in `t_game.c` covers a timer paused by another timer's
callback earlier in the same frame.
`wc3_jass_script_sleep_timing.*` checks expiry offsets, repeated whole-frame waits, zero and negative script
sleeps, `PolledWait`, and non-timer event wait rounding across Fast, Normal and Slow speeds.
`wc3_jass_sleep_order.*` checks two consecutive ties, `TriggerExecute`, `TriggerExecuteWait`, synchronous
events from resumed threads, and an independent longer wait.
`wc3_jass_sleep_in_expression.*` checks a sleep in every place an expression can stand, in calls inside calls, in
conditions and callbacks, with the values already worked out kept over it, also through a save and load in the middle.
`wc3_jass_wake_clock.*` covers the speed sweep, in-flight speed changes, dispatch ties, explicit pause,
menu ownership and restoring a sound wait alongside a script wait. `wc3_jass_dialog_clock.*` covers
different ages, hold lengths, button order, a cancelled opening and two connected players.
