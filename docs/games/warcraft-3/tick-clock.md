# The steps of 1.29.2's game clock

1.29.2 updates its units about every 5 ms, ours every 100 ms. Scripts and timers wake at their exact time, between
two of those steps. So when a unit is due at the very second a script looks, 1.29.2 has finished it up to 5 ms
**before** that look or finishes it up to 5 ms **after** it, and which of the two follows only from the second it was
begun at ([#2342](https://github.com/saschb2b/open-work-work/issues/2342)).

## The rule

1. The clock is a 32-bit float. Every step adds the float `0.005` (0.00499999988) and cuts the sum toward zero. The
   steps shorten as the clock rises: 4.99916 ms from 16 to 32 s, 4.99725 ms to 128 s, 4.98962 ms to 256 s.
2. At 300 s the clock starts over and keeps what is above 300.
3. Something begun at time `s` that takes `d` seconds counts from the last step at or before `s`. It ends on the first
   step at or after that step plus `d`.

The rule holds for units, Heroes, researches, tower and hall upgrades and revivals alike.
`G_TickClock` and `G_TicksDone` (`games/warcraft-3/game/core/g_tick_clock.c`) compute it without walking the steps.

## Measured

Retail 1.29.2 on (4)Lost Temple, `Preload` rows with the event times, all runs repeatable to the last digit:

| Run | Compared | Agree |
|---|---|---|
| A computer trains five types on two-second passes for 800 s, fine clock | 160 finishes, time | 160, the worst 7 µs off |
| A player's Heroes, researches, Guard Tower, Keep, Castle and a 35 s revival, fine clock | 10 finishes, time | 10, the worst 4 µs off |

Some finishes against the second they were due on:

| Begun at | Takes | Ended |
|---|---|---|
| 0 | 20 (Footman) | 2.66 ms after |
| 22 | 20 | 0.14 ms after |
| 110 | 20 | 1.30 ms before |
| 0 | 26 (Rifleman) | 1.65 ms after |
| 28 | 26 | 1.45 ms before |
| 6 | 140 (Keep) | 0.43 ms after |
| 151 | 140 (Castle) | 3.66 ms before |
| 1 | 60 (Iron Forged Swords) | 4.69 ms after |
| 151 | 60 (Black Gunpowder) | 4.73 ms before |

70 of the 160 finishes of the 800 s run came before their pass. That run was made after the rule was written down,
and passes both places where the clock starts over.

**Pitfall: the clock the probe reads.** A JASS timer started with a timeout of 100000 s resolves 1/128 s, so every
time read from it is a multiple of 7.8125 ms. The 41.99958 and 42.00781 in #2342 are such values. Start a short periodic timer
(50 s) and count its turns to see the steps.

## What the engine does with it

`G_BotRunFrame` runs a computer's scripts ahead of the frame's entities. A unit due on a pass was therefore always
still in training when the script looked, and its successor waited for the next pass, two seconds in
Blizzard's build loop. `G_BotFinishProduction` (`ai/g_bot_trainer.c`) now first ends the trainings, researches, revivals and
upgrades of computer players that 1.29.2 had finished by that time (`G_FinishProductionDue` in
`units/production_early.c`), then runs their events. The rest end on their own turn in the frame, after the script.

- A building with a second item queued is left to its own turn: the next item would otherwise gain a step in the
  frame it starts. `SetProduce` never queues two.
- Triggers and timers of the map still run ahead of a finish due in the same frame, as before. Our events are
  stamped with the frame's time, so the 5 ms never show in an event time.
- Constructions are not covered: no measurement says which step they end on.

`python3 tools/oww.py parity production-ticks --timeout 900 --import
Scripts/production-ticks.ai=tools/parity/probes/production-ticks.ai` compares the pass each order of a computer falls on. All 34 rows match.
Tests: `t_tick_clock.c` (the rule), `t_production_early.c` (upgrades and researches) and `t_ai_train_pass.c`
(Footmen through a real script and frame loop).
