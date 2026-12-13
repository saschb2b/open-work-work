# How often a unit swings

When 1.29.2 starts a unit's next swing, measured with a creep Blademaster whose attack animation outlasts his weapon
cooldown (December 2026, [#874](https://github.com/saschb2b/open-work-work/issues/874)), and how Open Work Work matches
it. The code is `ai_melee`, `attack_swing_again`, `attack_melee_cooldown` and `ai_melee_cooldown` in
`games/warcraft-3/game/skills/s_attack.c`; the damage, cooldown and range rules are in
[attack damage](attack-damage.md).

## The rule

- **A swing starts at the first 100 ms tick at which its weapon cooldown (`cool1` over the attack-speed divisor) and
  the previous swing's backswing (`backSw1` over the divisor, from its hit) have both run out**, and the unit faces
  its target. The attack animation does not hold it: the rest of a longer animation is cut by the next swing.
- A level 10 creep Blademaster (`cool1` 1.77, 39 agility at 0.02 a point: a divisor of 1.78) swings every 0.994 s.
  His `HeroBladeMaster.mdx` Attack sequences last 1.133 to 1.167 s.
- An animation shorter than the cooldown ends first: the unit stands in the "stand ready" move until the cooldown
  runs out, as before.
- A shot (missile, artillery) already entered recovery at release, so it never waited for its animation.

## Measured

`tools/parity/probes/ai-cast-wind-walk-after.j`, the life the Blademaster's Footman lost in each of the first six
seconds:

```bash
python3 tools/oww.py parity tools/parity/probes/ai-cast-wind-walk-after.j
```


| | 1 s | 2 s | 3 s | 4 s | 5 s | 6 s |
| --- | --- | --- | --- | --- | --- | --- |
| 1.29.2 | 46 | 54 | 48 | 44 | 37 | 46 |
| Open Work Work before | 48 | 49 | 51 | 0 | 52 | 45 |
| Open Work Work | 53 | 41 | 46 | 48 | 42 | 48 |

Before, a swing ended at its animation's end (the attack move's endfunc, on the tick after the animation's last frame),
so the Blademaster swung every 1.2 s and a second without a hit came every 6 s.

## Tests

`games/warcraft-3/game/tests/t_attack_swing_rate.c`, through the real thinkers: a 1.0 s cooldown under a 1.167 s
animation swings every 1.0 s and hits three times in 3 s; agility brings it to 0.994 s; a backswing past the cooldown
still holds the next swing; an animation shorter than the cooldown stands ready between swings.

## Whole ticks

A swing's damage point and its recovery are `wait`s in float seconds, counted down once per 100 ms tick by
`unit_waittick` (`games/warcraft-3/game/g_ai.c`, through `unit_runwait` and `attack_cooldown_elapsed`). It compares
what is left in whole milliseconds, so a wait runs out on tick `ceil(wait / 0.1)`: a 0.3 s damage point on the third,
0.33 s on the fourth. Before ([#923](https://github.com/saschb2b/open-work-work/issues/923)) it compared floats, and
`0.3f - 0.1f - 0.1f` is still above `0.1f`: the hit landed on the fourth tick, a 0.6 s recovery took seven, and a
missile weapon of 1.0 s cooldown shot every 1.1 s. With a 0.4 s animation the hit due at 0.3 s came after the
animation's end and was lost.

`tools/parity/probes/attack-tick-wait.j` (December 2026) times swings (`EVENT_PLAYER_UNIT_ATTACKED`) and hits
(`EVENT_UNIT_DAMAGED`) of a Forest Troll (`nftr`: missile, Cool1 1.6, dmgpt1 0.3) and a Grunt (`ogru`: Cool1 1.6,
dmgpt1 0.33) on a paused Footman 128 away, in hundredths of a second:

| | 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| Troll, swing to swing | 1.60 | 1.60 | 1.60 |
| Troll, swing to hit | 0.41 | 0.50 to 0.60 | 0.40 to 0.50 |
| Grunt, swing to swing | 1.60 | 1.60 | 1.60 |
| Grunt, swing to hit | 0.33 | 0.40 | 0.40 |

1.29.2 times both on a finer clock than our tick: its first swing came 0.08 and 0.15 s after the order. The Troll's
1.2 s recovery happened to count down exactly, so its cadence was right before; its release was a tick late.
`games/warcraft-3/game/tests/t_attack_tick_wait.c` asserts the hit on the third tick, a missile shot every tenth, and
a short swing waiting out its recovery in six ticks.

## Not matched yet

- **Swings start on a tick.** 1.29.2's Blademaster swings every 0.994 s, ours on every tenth tick, 1.0 s.
- **Damage points round up to a tick**: a Grunt's 0.33 s hit lands at 0.4 s, 1.29.2's at 0.33 s
  ([whole ticks](#whole-ticks)).
- **How retail plays the cut animation** (sped up by the attack-speed bonus, or cut) is not measured; Open Work Work
  plays it at its own speed and cuts it.
