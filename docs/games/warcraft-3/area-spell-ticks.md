# Area spell ticks

How often a periodic area spell deals its damage, and when its first and last tick land. 1.29.2 is measured with
the hero-effects probe kit (`tools/parity/probes/hero-effects-<set>.j`, run by `hero-effects-run.py`, compared by
`hero-effects-cmp.py`). Each spell has its own thinker in `games/warcraft-3/game/skills/`, so none of them share one
periodic damage path. A cadence that is not in the spell's data is a constant beside its thinker. Which units the
area takes in is a separate page: [area spell reach](area-spell-reach.md).

## Bladestorm (AOww)

`DataA` is damage per second. 1.29.2 deals it in five ticks a second, `DataA` / 5 each: 22 at level 1. The first
tick lands 0.2 s after the cast and the last on the expiry: for a Footman (`Dur` 7) that is 0.20 ... 7.00, 35 hits
for 770. AOww has no interval cell, so the 0.2 s is `BLADESTORM_TICK_MS` in `s_requested_abilities.c`
(`whirlwind_think`). Before #1789 ours dealt the whole `DataA` at the cast and then once a second, 7 hits from 0.0
to 6.1. Test: `tools/oww.py test wc3-engine 'wc3_bladestorm_ticks.*'`.
