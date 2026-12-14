# Haunted and Entangled Gold Mine income

When an Acolyte's or a Wisp's gold comes in, measured in 1.29.2 (December 2026, issue
[#1680](https://github.com/saschb2b/open-work-work/issues/1680)). Neither worker carries gold: the mine pays the
player directly. The rest of gathering is in [economy and unit presentation](economy-and-unit-presentation.md), and a
Peasant's trips are in [harvest timing](harvest-timing.md).

## Measured

`tools/parity/probes/econ-trip.j` and `econ-harvest.j` use Lost Temple, with the race's melee starting units and one
worker ordered to `harvest` the haunted or entangled mine at 1.0 s:

| Worker | First gold, 1.29.2 | Then |
|---|---|---|
| Acolyte | 6.35 to 6.40 s, about 4.9 s after it reaches the mine at about 1.5 s | every 5.0 s |
| Wisp | 6.35 to 7.00 s, 4.35 to 5.0 s after it enters the mine at 2.0 s | every 5.0 s |

Five workers bring one load a second. Rerun with `python3 tools/oww.py parity tools/parity/probes/econ-trip.j --record`.

## Haunted Gold Mine (`Abgm`)

`blight_mine_think` in `games/warcraft-3/game/skills/s_goldmine.c` pays `DataA` gold every `DataB` × max / active
seconds. With stock data that is 10 gold every 5 s for one Acolyte, down to every 1 s for five. `mineOverlay_t.income_time`
is the last payment. While no Acolyte is active it follows the clock, so the first Acolyte is paid one whole interval
after it starts.

## Entangled Gold Mine (`Aegm`)

`entangled_mine_update` ticks every `DataB` (1 s) and moves `active_interval_index` round the hold's slots (`Aenc`
`DataA`, 5). A tick on the slot of a Wisp inside pays `DataA` gold. While the mine is empty, the index rests on slot
0, the slot just served. A Wisp that enters takes slot 0 and waits a whole round, 4 to 5 s by the phase of the
1 s tick, which is 1.29.2's 4.35 to 5.0 s.

## Before #1680

Both clocks ran on with nobody mining. The first gold came on the clock's next mark: an Acolyte that started 2.3 s
into it was paid 2.7 s later, and a Wisp 1 to 5 s after it entered. The test is
`games/warcraft-3/game/tests/t_first_mine_income.c`.

| First gold in `econ-trip.j` | 1.29.2 | Before | After |
|---|---|---|---|
| Acolyte | 6.35 to 6.40 s | 5.05 to 5.10 s | 6.10 s |
| Wisp | 6.35 to 7.00 s | 4.15 to 4.20 s | 5.20 s |

The rest is not the pay rule:

- **Acolyte.** Here it takes its ring slot about 0.3 s earlier
  ([#1817](https://github.com/saschb2b/open-work-work/issues/1817)), and both engines pay about 4.9 s after that.
- **Wisp.** The probe's lumber Wisp is refused its tree here
  ([#1675](https://github.com/saschb2b/open-work-work/issues/1675)), boards the mine at 1.1 s and is paid 4.1 s
  later. 1.29.2's gold Wisp enters at 2.0 s.
