# The spells creeps open a fight with

1.29.2's creeps throw some spells as a fight begins and at hits, never in their ordinary turns. `S_TryCreepOpener`
(`games/warcraft-3/game/skills/s_ai_opener.c`) holds this rule and the table of spells. The turns in which units without
a player cast everything else are in [spells cast by computer players and creeps](ai-spell-casting.md). Which creeps a
fight calls is in [neutral creep guard](neutral-creep-guard.md#who-answers).

## The moments

A creep with such a spell orders it at once at the enemy in question. Out of range it walks up to it and casts.

| Moment | The enemy |
| --- | --- |
| A creep of its camp, or a hit beside it, calls it | the one it is called against |
| It is hit and lives | the one that hit it |
| A creep of its camp is hit while it fights already | the one that hit the mate |
| It sees an enemy itself | that one, only if it is a Hero and another creep of its camp is near |

Near means within `[Misc] CreepCallForHelp` (600) to the caster's edge. The mate may be paused, unarmed, a building or
busy with another enemy. The mates a sighting calls have their turn before the creep that saw the enemy, and the victim of a
hit before its mates.

A moment that passes is gone. A creep whose spell was not ready, or that had no enemy to its liking, throws nothing until
the next hit. So one lone creep that sees a Footman only fights it.

Not built: in 1.29.2 a creep that was just called holds back a bolt at anyone but a Hero for half a second. At a hit on
its mate 0.492 s after the call none came, from 0.500 s on they did (40 trials with Hurl Boulder and Firebolt). Ours
throws at that hit too.

## Which enemies each spell wants

Besides its target list (`targs`), each spell has a taste of its own:

| Spell | Footman | Peasant | Hero |
| --- | --- | --- | --- |
| Sleep (`ACsl`, `AUsl`), [with two fighters near](#sleep-wants-two-fighters) | yes | no | yes |
| Cyclone (`ACcy`) | yes | no | no |
| Purge (`ACpu`) | yes | yes | yes |
| Hurl Boulder (`ACtb`), Firebolt (`ACfb`), Frost Bolt (`ACcb`), Storm Bolt (`AHtb`) | with 150 to 250 life | with 150 to 250 life | yes |
| Charm (`ACch`) | yes | no | no |
| Drain Life (`ACdr`) | yes | yes | no |

Cyclone is cast in ordinary turns too, at the same enemies. Ensnare (`ACen`) is cast in ordinary turns alone. Cripple,
Polymorph, Hex, Entangling Roots, Devour, Possession and Forked Lightning were never thrown as openers.

Measured with `creep-opener.j` (#2267), the Paladin as the Hero. Run it on an empty map:

```bash
D=$(cat .wc3data)
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save build/flat.w3x
build/bin/maptool -jassgen build/flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -save build/gen.w3x
python3 tools/oww.py parity tools/parity/probes/creep-opener.j --stock "$PWD/build/gen.w3x" --record --timeout 240
```

58 of 65 rows agree in both engines. The others are ordinary turns after a hit (#3255). 1.29.2's creeps ordered Ensnare
within 0.7 s of the hit, ours later or not at all. Ours cast Cripple, Hex, Entangling Roots and in some runs Polymorph
there, and 1.29.2's never did. `BZ_COMPAT_GUESS`: Siphon Mana (`AHdr`) follows its sibling Drain Life.

The engine used to want a camp mate attacking the same enemy inside the spell's range, or a hit on the caster itself,
and knew this for Sleep and Hurl Boulder only. The other spells were cast in ordinary turns, at whatever enemy was near.
A Dark Troll High Priest (`ndth`) beside a fighting camp seldom slept anybody (#2267). Tests: `wc3_creep_opener.*`.

## One spell a second

All creeps of a map share one timer for these spells and Ensnare, whatever camp they are of. After one creep orders one,
no other creep's order is given for a second. `spell_ai_order_ready` (`s_spell.c`) keeps the timer on Neutral Hostile's
player edict. Orders from a script and the caster's own cooldown are separate.

**Two Rock Golems (#1174).** At fixed noon put two Neutral Hostile Rock Golems 4000 apart. For each golem, put a separate
paused enemy Footman 585 east with current and maximum HP 220. Have each Footman deal 10 normal damage to its golem. In
1.29.2 the second golem issued no Hurl Boulder order at a hit spacing of 0.999 or 1.000 s. From 1.001 through 1.010 s
both ordered, each 0.001 s after its hit. Removing the first caster, even killing it before the effect, did not release
the second one. An order issued by the script or a first golem without mana left the second one free to cast. At 0.600 s
spacing, replacing either bolt with Firebolt or giving Hurl Boulder to a Grunt as the second caster still suppressed the
second order. Both cast at 1.200 s.

**A hag and a priest (#1684).** In fights 4400 apart the priest could answer 1000 ms after the hag ordered Sleep
(`creep-sleep-interval.j`). At 999 ms it could not. The timer uses `S_CastTime()`, so those callbacks remain distinct
inside one frame.

Measure such fights one after another. Fights that run side by side hide each other's casts.

## Sleep wants two fighters

A creep sleeps an enemy only with two enemies that can fight within 1000 of itself, to their edges. The enemy it sleeps
counts as one when it is that near. Peasants and buildings do not count, Militia does.

Both ROC and TFT list `ACsl` with implementation code `AUsl`
(`python3 tools/oww.py data slk AbilityData ACsl code`, repeat with `--roc`). The rule is the procedure's, so the creep
Dreadlord's `AUsl` follows it too. Tests: `wc3_creep_sleep_alias.*`, `wc3_creep_sleep_gate.*` and
`wc3_creep_sleep_trigger.*`.

Run `python3 tools/oww.py parity tools/parity/probes/creep-sleep-pairs.j --record --timeout 90` and repeat with
`creep-sleep-range.j`. At noon on Lost Temple:

- Fifteen scripted hits from one held Footman drew no Sleep from a Storm-hag or a priest, including beside a Gnoll. Add
  another held Footman 350 or 750 west and the first hit draws Sleep on the attacker.
- Varying the western distance with the attacker 200 or 400 east gave the same last positive distance of 1031 and first
  negative of 1032. A Footman's radius is 31.
- The range sweep agrees on all sixteen cast decisions. The nine-hag replay (`creep-sleep-rifle.j`) gives eleven replies
  in both engines, from five hags here against six in 1.29.2.

In `creep-sleep-acquire.j`, a lone Storm-hag and a lone Dark Troll High Priest both acquired a held Footman at 350
without casting in either engine. In two runs of `creep-sleep-rifle.j`, the three sites with no Rifleman 750 west never
cast.

The Dark Troll High Priests in `unit-creep-spells.j` can fight before the probe's order at 1 s, because
[setting acquisition to zero](neutral-creep-guard.md) leaves the type's range in place. All twenty fights start together
there, so [one creep throws](#one-spell-a-second) and the first scans decide which. In 1.29.2 a priest slept the Footman.
Here both priests want to and another creep's Purge has the second. `wc3_troll_sleep_order.*` isolates a hit with a
second enemy present and compares a legal acquisition range of 100.

## Hurl Boulder on Lost Temple

Give a lone unit a Move from (1600, -6400) toward (3728, -7024) on Lost Temple with TFT data (#1125). Leave the Rock
Golem (`ngst`) at (1538, -7131) and its camp intact. In separate 1.29.2 runs the golem chose these attacks. Times are
seconds from creation to the first spell effect or melee hit.

| Target | Midnight | Noon | Noon with the other creeps removed |
| --- | --- | --- | --- |
| Peasant | melee 3.440 and 5.300, no spell | boulder 1.750 | melee 3.380, no spell |
| Footman | melee 2.870, boulder 6.391 after retaliation | melee 2.510, boulder 6.361 after retaliation | melee 2.870, no spell in 12 s |
| Paladin | boulder 1.780 | boulder 1.270 | melee 2.750, boulder 5.845 after retaliation |

The three trolls beside the golem sleep at midnight. At noon a troll sees the Peasant too and calls the golem, which
throws. The Paladin draws a boulder at any hour, because a golem in company throws at a Hero it sees itself. Without the
trolls nobody calls it and it waits for a hit.

On an empty map, start a Footman 585 east of the golem and send it northwest past three Forest Troll Berserkers. With
its maximum set to match its current HP, it drew a boulder at 150 and 250 but neither 149 nor 251. With normal
regeneration and 420 maximum, 249 drew one and 250 had already climbed past the cutoff. Attack on the golem and Hold
Position gave the same band.

At noon, place one Footman 130 east of a lone Rock Golem. At 220 HP, Attack and Hold Position gave the first hit on the
golem at 0.717 and 0.836 s and the order at 0.718 and 0.837. The effect came 0.470 s after each order.

**Reacquisition after a camp alert (#1247).** Run
`python3 tools/oww.py parity tools/parity/probes/golem-reacquire.j --record --timeout 120`.
On Lost Temple at noon, the Berserker stands (100, −100) from the Rock Golem. Both have acquisition 500.
A Peasant appears on Hold Position 0.5 s later. Count only the golem's acquisitions of that Peasant, target
orders 852252 on it and attack starts against it over 3.5 s. Check the actual spawn offsets first.

| Peasant offset east | Retail 1.29.2 acquisitions / orders / swings | Engine |
| --- | --- | --- |
| 450 | 1 / 0 / 2 | 1 / 0 / 2 |
| 475 | 2 / 1 / 1 | 2 / 1 / 1 |
| 500 | 1 / 0 / 2 | 2 / 1 / 1 |
| 525 | 2 / 1 / 1 | 1 / 0 / 2 |
| 550, 575 | 1 / 1 / 0 | 1 / 1 / 0 |

Who sees the Peasant first decides. Where the golem did, it went straight to melee, since a Peasant is no Hero. At 550 and
575 only the Berserker could, and called it. Up to 525 both can, and their scan phases decide. Those differ here, so 500
and 525 come out the other way round. `creep_guard_is_assailant` checks weapon reach for held attackers, or the golem would treat the
Peasant's unreachable Hold Position attack as an assault on its camp. Test: `t_camp_boulder_acquire.c`.
