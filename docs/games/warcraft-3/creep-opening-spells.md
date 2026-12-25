# The spells creeps open a fight with

1.29.2's creeps throw their hostile spells as a fight begins and at hits, never in turns of their own. The rule of each
spell, which a computer's units share, and the code are in
[when a computer's units and creeps cast in a fight](ai-spell-rules.md). This page has what was measured of creeps alone.
Which creeps a fight calls is in [neutral creep guard](neutral-creep-guard.md#who-answers).

## The moments

A creep with such a spell orders it at once at the enemy in question. Out of range it walks up to it and casts.

| Moment | The one in need |
| --- | --- |
| It is hit, by the last blow too | itself |
| A mate of its camp takes on an enemy or is hit | itself |
| A creep of another camp calls near it | the caller |
| It takes on an enemy by itself and a mate stands near it | the mate |

Near means within `[Misc] CreepCallForHelp` (600) to the caster's edge. When a creep takes on an enemy or is hit, every mate
of its camp calls, also one that is paused, unarmed, a building or busy with another enemy. A caller hears itself. The
finder of an enemy does not call, so it hears of him from its mates alone. For the sake of another a bolt is
[for a Hero only](ai-spell-rules.md#at-one-enemy). A creep that is hit asks its spells first, then its mates call, then it
calls itself.

A moment that passes is gone. A creep whose spell was not ready, or that had no enemy to its liking, throws nothing until
the next one. So one lone creep that sees a Footman only fights it.

A creep calls at most every half a second. At a hit on a mate 0.492 s after its first call no boulder came, from 0.500 s
on they did (40 trials with Hurl Boulder and Firebolt). Ours used to throw at that hit too.

## Which enemies each spell wants

What the [rules](ai-spell-rules.md#at-one-enemy) make of a Footman of 420 life, a Peasant of 220 and a Paladin of 650:

| Spell | Footman | Peasant | Paladin |
| --- | --- | --- | --- |
| Sleep (`ACsl`, `AUsl`), [with two fighters near](#sleep-wants-two-fighters) | yes | no | yes |
| Cyclone (`ACcy`), Charm (`ACch`) | yes | no | no |
| Purge (`ACpu`) | yes | yes | yes |
| Hurl Boulder (`ACtb`), Firebolt (`ACfb`), Frost Bolt (`ACcb`), Storm Bolt (`AHtb`) | with 150 to 250 life, when the creep itself is in need | the same | yes |
| Drain Life (`ACdr`) | yes | yes | no |
| Cripple (`ACcr`), Polymorph (`ACpy`), Hex (`AChx`), the creeps' Entangling Roots (`Aenr`) | no | no | no |

Measured with `creep-opener.j` (#2267, #3255), the Paladin as the Hero. Run it on an empty map:

```bash
D=$(cat .wc3data)
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save build/flat.w3x
build/bin/maptool -jassgen build/flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -save build/gen.w3x
python3 tools/oww.py parity tools/parity/probes/creep-opener.j --stock "$PWD/build/gen.w3x" --record --timeout 240
```

67 of 69 rows agree in both engines, 58 of 65 before #3255. In one of the others the priest's Cyclone comes with its look for
who is near, some moments before the priest sees the Footman himself. In the last one 1.29.2's creep orders its own Ensnare
(`ACen`) at the Paladin, though its target list says `nonhero`. Ours refuses that order. Whether the net flies in 1.29.2
was not looked at.

The engine used to know these moments for eight spells and cast the rest in ordinary turns, at whatever enemy was near. So
its creeps threw Cripple, Hex and Entangling Roots at a Footman whom 1.29.2's leave alone, and Ensnare late or never. Tests:
`wc3_creep_opener.*`.

## One spell a second

All creeps of a map share one timer for the spells they order at a target, whatever camp they are of. After one creep orders
one, no other creep's order is given for a second. War Club and spells without a target are not held up. A computer has
[the same timer for its units](ai-spell-rules.md#when-a-spell-is-asked). `spell_ai_order_ready` (`s_spell.c`) keeps the
creeps' on Neutral Hostile's player edict. Orders from a script and the caster's own cooldown are separate.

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
counts as one when it is that near. Peasants and buildings without a weapon do not count, Militia and armed buildings do.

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
throws. The Paladin draws a boulder at any hour: as the golem goes at him its mates call for it, asleep or not, and for the
sake of a mate a bolt is for a Hero. Without the trolls nobody calls it and it waits for a hit.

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
| 500 | 1 / 0 / 2 | 1 / 0 / 2 |
| 525 | 2 / 1 / 1 | 1 / 0 / 1 |
| 550, 575 | 1 / 1 / 0 | 1 / 1 / 0 |

Who sees the Peasant first decides. Where the golem did, it heard of the Peasant from the Berserker alone and went to
melee, since a Peasant is no Hero. At 550 and 575 only the Berserker could see it, so the golem itself called and threw. Up
to 525 both can, and their scan phases decide. Those differ here at 525. `creep_guard_is_assailant` checks weapon reach for
held attackers, or the golem would treat the Peasant's unreachable Hold Position attack as an assault on its camp. Test:
`t_camp_boulder_acquire.c`.
