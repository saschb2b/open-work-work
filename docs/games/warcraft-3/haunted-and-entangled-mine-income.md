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
- **Wisp.** The probe's gold Wisp boarded at 1.1 s here, without moving, and was paid 4.1 s later. 1.29.2's
  enters between 1.5 and 2.0 s. The boarding reach was the cause; see [Where a Wisp boards](#where-a-wisp-boards).

## Where a Wisp boards

A Wisp ordered to harvest an Entangled Gold Mine boards once its pathing cell (its place floored to 32) lies within
160 of the mine's centre on both axes: -160 <= dx < 192, and the same for dy. That is a box, not a circle, and it
reaches further north and east than south and west. `tools/parity/probes/wisp-board-range.j` measured it in 1.29.2:
each Wisp is made facing the mine at an offset, ordered in, and sampled every 0.05 s.

| Wisp made at | 1.29.2 boards it at | Before #1680 |
|---|---|---|
| (0, 170) | (0, 170), at once | at once |
| (0, -170) | (8, -156), after 0.10 s | at once |
| (250, 0) | (187, 14), after 0.25 s | at once |
| (-260, -260) | (-151, -151), after 0.60 s | at once |

`cargo_target_in_range` in `games/warcraft-3/game/skills/s_cargo.c` takes the reach as Aenc's range plus the mine's
data collision (120 + 50 = 170). Cell corners are multiples of 32, so this is the measured ±160. Only stock data was
measured, so any reach from 160 to 191 fits as well. The Wisp walks toward the edge of the mine's 8x8 no-walk core
(`cargo_prepare_board_approach`), which lies inside the box, and boards where the box begins.

Before, the reach was 136 (range 120 and the Wisp's collision 16) from the core's footprint, 264 from the centre on
an axis, so a Wisp up to 264 away went in on the order. `econ-trip.j`'s Wisp now enters at about 1.2 s and is paid at
6.20 s (1.29.2: 7.00 s). Two gaps remain:

- 1.29.2's Wisp, made facing south by `MeleeStartingUnitsNightElf`, takes about 0.5 s turning toward the mine before
  it moves. Ours turns faster.

A Wisp inside the mine under its own Harvest order reads `harvest` (852018) from `GetUnitCurrentOrder`. The Wisp's
remembered resource target and its issued Harvest target must still identify the same mine in whose cargo hold it
sits. A Wisp explicitly loaded by the mine reads zero, as does a Zeppelin passenger with no current order.
The existing cargo and order records preserve this distinction on reload.
[#2195](https://github.com/saschb2b/open-work-work/issues/2195)

A Peon boarding an Orc Burrow is different: a circle of range + both collisions (about 208), centre to centre. Ours
boards from 225 ([#2158](https://github.com/saschb2b/open-work-work/issues/2158)).
