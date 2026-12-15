# Snapshot cost

What each player's snapshot costs the host per tick, how to measure a change to it, and what made it expensive
([#1269](https://github.com/saschb2b/open-work-work/issues/1269)). The tick budget and the `snapshots` part are in
[server tick](server-tick.md).

## Why per-edict work is expensive

Divide and Conquer has about 8,500 edicts and 6,000 of them are destructables (trees). Each of those carries an
allocated `unit_state` with no status in it, and `edict_t` is large, so every field a per-edict loop reads in another
cache line, or in the separate `unitState_t`, is a cache miss per edict per recipient. On the loaded reference machine
that is tens of nanoseconds each: a loop over every edict that reads three or four cold lines costs about a millisecond
a tick. Removing calls without removing reads moved the time, it did not remove it (a status check inlined into the
tint pass cost the same).

So the snapshot path asks a question of scenery only when scenery can have the answer:

| Question | Who asks it per edict | Scenery skips it because |
|---|---|---|
| Banish, Phase Shift, hero dissipation fades (`G_ClientVertexColor`) | the game datagram's tints, per recipient | doodads and destructables are never Banished, Phase Shifted or dissipating |
| Invisibility (`S_UnitIsInvisibleToPlayer`: Shadow Meld component, invisibility flags and statuses) | `G_FowPlayerCanSeeEntity` for edicts in a seen or explored cell, per snapshot | scenery is never invisible; explored trees were most of the calls |
| Faerie Fire and Shadow Strike marks (`G_FowFaerieFireRevealsUnit`) | `G_FowPlayerCanSeeEntity` for fogged edicts, per snapshot | both mark units only; trees on unexplored ground were most of the calls |

`G_FowPlayerCanSeeEntity` answers the replay observer (`BZ_REPLAY_OBSERVER`, one past the last player) before its item
lookup, since the recorder's full view asks it of every edict.

Snapshot priority only needs to know whether a minimap contact exists. In `G_MinimapContact`, after the explicit
markers, unit eligibility, Hero and suppression rules, every remaining branch returns a contact. Ranking stops
there. The surviving entity still gets its precise mine, building or unit icon during customization. Hover text
uses the overlay's bound parent directly because that binding itself satisfies `goldmine_is_overlay_type`.
No per-unit cache is needed. On Divide and Conquer (`--ticks 900 --warmup 300 --profile --under SV_SendClientMessages
--profile-us 500`), overlay queries fell from 0.8% to 0.3% of send samples. The replays differed only at byte 29.
Total snapshot medians were 1.52 and 1.71 ms under different loads, so this measures less classification work
without establishing a wall-time improvement.

## Measuring a change

`perf` is refused on the reference machine (`kernel.perf_event_paranoid` 4), so CPU samples come from a preloaded
library ([#1475](https://github.com/saschb2b/open-work-work/issues/1475) puts it into the tool):

1. Seed the game RNG locally (`G_SeedRandom` in `g_main.c` to a constant; never committed) and build release.
2. Copy `build/release` aside for each side (`cp -a build/release build/perf/release-base`), so a later build does not
   change the binary under test.
3. Run each side with an `LD_PRELOAD` sampler: `setitimer(ITIMER_PROF)` every 1 ms, `backtrace()` into a buffer in the
   SIGPROF handler, the samples and `/proc/self/maps` written at exit. Resolve with `addr2line -f` and count samples
   under a frame (`SV_SendClientMessages`, `SV_ReplayFrame`, `G_StageTints`, ...).
4. For a change too small for the noise, make one probe build that applies it on odd frames only
   (`level.framenum & 1`), run it once, and compare the median `snap_build` of odd and even ticks in the tick CSV
   (`build/logs/tick-<map>-1.csv`, column `frame`): both halves see the same load. The unchanged build's ratio is
   1.00 ± 0.01.
5. Otherwise interleave the runs (base, change, base, change) and compare shares, not absolute ms: on a machine at
   load 30–80 the same binary measured 1.6 and 2.4 ms a tick of tint pass in two runs. Dividing by `G_RunFrame`'s
   samples, which the change does not touch, steadies the comparison.
6. Byte-compare the two `LastReplay.owr` files from the same seed: the 8,192-byte header differs only in the date
   (bytes 28-29), and the deflated record stream after it must be identical. Build both sides from the same `dev`
   commit: a branch cut after a later fetch plays a different game, and its replay differs from the first full-view
   keyframe on.

A process-wide `ITIMER_PROF` lands its signal on whichever thread it chooses, so absolute CPU per tick from these
samples overstates the server thread; the tick report's `snapshots` (wall time) is the absolute figure.

## Results

| Change | Measured as | Effect |
|---|---|---:|
| Tint pass asks only units for fades | `G_StageTints` CPU a tick, interleaved runs | 1.6–2.4 ms to 0.4–0.5 ms |
| `G_FowPlayerCanSeeEntity` asks scenery neither for invisibility nor marks | `snap_build` (odd/even median) | -17% to -27% |
