# Target choice

Whom a unit takes on by itself, when it turns to another enemy, and what a hit changes. An `Attack` order on a unit keeps
its target and asks none of this.

1.29.2's rule was read in its program: the addresses are those of `Warcraft III.exe` 1.29.2. The probes
[named below](#checked-against-the-game) agree with it. The code is `games/warcraft-3/game/units/target_choice.c`, the
tests are in `games/warcraft-3/game/tests/t_target_choice.c`.

## The weight

Each enemy in range gets a number of 64 bits (0xb23c30). Every bit answers one question about it. The greater number wins,
so the highest question that two enemies answer differently decides, and between equal numbers the nearer enemy
(0xb1bfd0). Zero means never.

A player's units ask the questions marked P and no others:

| Bit | | The answer is yes when |
|---|---|---|
| 63 | | the enemy is not invulnerable and no Entangling Roots hold it |
| 62 | | the seeker's attack type does 0.7 or more against its armour |
| 61 | | it belongs to a player |
| 60 | | nobody summoned it, or it is an illusion |
| 59 | P | it is not armed and busy with an enemy of mine |
| 62 and 58 | | it is a Healing Ward or a Stasis Trap, or, near my reach, an unfinished tower or the Hero of Target Heroes |
| 55 to 57 | P | [a shell](#shells) hits it well; 7 for every other weapon |
| 54 | P | it is armed |
| 53 | P | it is not armed and busy with a stranger |
| 52 | | its siege weapon is at a fortified friend |
| 51 | | it is a worker that builds |
| 49, 50 | | the seeker does 1.5 times the damage to it, or twice, and it stands |
| 48 | | it fights a friendly Hero |
| 47 | | as 27 |
| 46 | | as 26 |
| 45 | | my poison would be its first |
| 44 | | no Ensnare holds it |
| 42, 43 | | the seeker does 1.5 times the damage to it, or twice, and it can walk |
| 41, 34, 33 | | its life is below 100, 200, 300, and it is no worker |
| 40, 35, 32, 31 | | the seeker does 1, more than 0.6, 0.4 or 0.2 times the damage to it |
| 36 and up | | the level of a neutral unit |
| 30 | P | its armour is not Fortified |
| 29 | P | it can walk; a net, a stun, a pause and sleep are left aside. A computer counts Serpent Wards in |
| 28 | | it can walk and flies |
| 27 | P | it is no worker, and one of its weapons hits me |
| 26 | P | my weapon reaches it from where I stand |
| 25 | | I am faster |
| 24 | P | I fight it already and it is in my reach |
| 23 and 22 | P | it fights me |
| 22 | P | it fights a friend, or it is stunned |
| 21 | P | both of us fly |

What the words mean:

- **Armed** is a unit with a weapon that it could use now. A paused, a disarmed and an unfinished one is unarmed.
- **A friend** is one whose player shares spells with mine, and any unit of my own player.
- **An enemy of mine** is one that my player does not treat as an ally, and **a stranger** whoever is neither friend nor
  enemy. So whom a third player keeps busy comes last.
- **A computer** is a player whose slot a computer has when the game starts, with or without a script (0x47e510), and
  Neutral Hostile, whose strength is Normal. `SetPlayerController` makes nobody one.
- **Bits 31, 32, 35, 40, 42, 43, 49 and 50** need a melee script (`SetMeleeAI`). `SetCampaignAI` ends them.
- **The game's difficulty** opens the others: from Normal on 33, 34, 41, 46, 51 and the Hero and the tower of 58, from
  Hard on 52, 60, 62 and the [types](#types-a-computer-knows), the two wards among them. A melee script counts Normal as
  Hard. A computer that plays on Easy asks as in an easy game.
- **A creep below level 7** asks nothing about armour, life or reach (31 to 35, 40 to 43, 46, 49, 50, 58, 60, 62), nor
  bits 28 and 53.

### Shells

A weapon of type `artillery` or `aline` counts who stands within the outermost ring of its splash round the target, of the
types its splash list names. Friends are the units of its own player and of those it answers calls for help of. The table
is at 0x10eb3c0. A list that names enemies but no friends always gives 7.

| Friends | 1 enemy | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 or more |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 | 7 |
| 1 | 2 | 4 | 5 | 6 | 6 | 6 | 6 | 6 | 6 | 6 | 6 | 6 | 6 |
| 2 | 0 | 1 | 3 | 4 | 5 | 5 | 5 | 5 | 6 | 6 | 6 | 6 | 6 |
| 3 | never | 0 | 1 | 2 | 3 | 3 | 4 | 4 | 5 | 5 | 5 | 5 | 5 |
| 4 | never | never | 0 | 0 | 1 | 2 | 2 | 3 | 3 | 3 | 4 | 4 | 5 |
| 5 | never | never | never | 0 | 0 | 0 | 1 | 1 | 2 | 2 | 2 | 3 | 3 |
| 6 | never | never | never | never | never | 0 | 0 | 0 | 0 | 1 | 1 | 2 | 2 |
| 7 | never | never | never | never | never | never | never | 0 | 0 | 0 | 0 | 0 | 0 |
| 8 | never | never | never | never | never | never | never | never | never | never | never | never | 0 |
| 9 or more | never | never | never | never | never | never | never | never | never | never | never | never | never |

### Types a computer knows

| Bit | Type |
|---|---|
| 20, 19, 13 | an Altar that revives a Hero, one that I fight and reach, any other |
| 18 | Ancient of Wonders, Tomb of Relics |
| 17, 16 | Moon Well with more than 50 mana, any other |
| 16 | Farm, Orc Burrow, Ziggurat and its towers |
| 15 | Entangled and Haunted Gold Mine |
| 14 | the halls of all four races |
| 12 | Hunter's Hall, Lumber Mill, Scout Tower, War Mill, Graveyard |
| 11 | whatever else trains units |

## Who is asked

The search (0xb1c1e0) goes from edge to edge over the seeker's acquisition range. Left out are (0xb1dfb0):

- whoever no weapon of the seeker hits, is invulnerable, invisible or in the fog, or stands inside its minimum range,
- for a seeker that cannot walk or is on **Hold Position**, whoever its weapon does not reach,
- an **idle neutral unit** farther away than its own acquisition range and the seeker's collision radius together, if it
  has a weapon and the seeker can walk. So a unit with a range of 800 passes a camp that would not come for it,
- for a creep, a building more than 1500 from the place it guards, and a **flyer that is on its way or fights**. It takes
  one that hovers, idle or on Hold Position, and for 3 s after a hit any (0xb22a00).

## When a unit looks

An idle unit looks every 0.5 s at [its own phase](neutral-creep-guard.md#acquisition-timing). A unit in a fight of its own
goes on looking (0xb1c4f0), while it walks, swings and waits: 0.5 s after the look that found its target, then every
second. It asks half as far as an idle one, or as far as its weapon reaches if that is farther. Whoever is heavier takes
the place of the target at once. A swing short of its hit is undone, with its cooldown.

Bits 26 and 24 are why a fighter mostly stays: the enemy it fights and reaches outweighs every other that answers the
questions above in the same way, one that fights back too.

**A hit** (0xb19bd0, 0xb249c0) turns a unit that fights by itself to the enemy that hit it when that enemy is heavier than
its target, or as heavy and nearer. It leaves the clock of the looks alone, so a unit that took somebody on for a hit
looks round again as soon as an idle one would. A worker does not turn, nor does a unit with an `Attack` order on a unit.
A unit on an attack-move's way has no target to lose and turns to any enemy that it can strike; to others it counts as
one that fights nobody. In ours its goal is an entity without a unit's state (`Waypoint_add`), so ask
`S_AttackMoveWalking` before you take `goalentity` for a target. What a buff costs after its caster has left the world is
a hit from nobody and turns nobody. Nobody answers, idle or not, when the enemy stands more than 2000 away (0x112d800),
out of the weapon's reach of one that cannot walk or is on Hold Position, or where a shell would [never](#shells) go.

**A call for help** of [a player's unit](guard-position.md#call-for-help-between-a-players-units) or of
[a camp](neutral-creep-guard.md#who-answers) goes to the same place, so it turns whoever fights a worse enemy as well
(0x67e330, 0xac62a0).

## In the engine

| | |
|---|---|
| `G_TargetWeight` | the weight |
| `G_FindNearestEnemy` | the best enemy within a range: idle units, attack-move, patrol, follow, Hold Position, towers, creeps |
| `G_LookForBetter` | the look of a fighter, asked in each step of its attack (`attack_lets_go`) |
| `G_TurnsToHitter`, `attack_answers_from` | a hit's: whether the enemy is worth it, and near enough |
| `S_AttackCalled` | the answer to a call for help, sent by `G_UnitCallForHelp` and a camp's `creep_answer` |
| `unitOrders_t.target_look` | the time of the next look, saved (version 350) |

Before, ours sorted three classes, took the nearest enemy of the best one and stayed with it. Two guesses made up for it
in part: a chase changed for an enemy 100 nearer that it could strike, and a creep for one that hit it or its camp. Both
are gone, with `AI_RETARGET_MARGIN`.

What stays beside the rule:

- A chaser whose way standing bodies shut [turns to an open enemy](crowd-melee.md#the-rule), and one on its way round them
  leaves its target only for a heavier one.
- A creep whose fight ends [takes the next enemy](neutral-creep-guard.md#when-the-target-dies-or-is-lost), else whoever
  still attacks it or its camp, and one that a Monster Lure called keeps the ward.
- `SetSmartArtillery` does not touch the choice. In 1.29.2 it is a mark of the attack captain (0xacd8d1) that sends its
  siege units at a fortified foe. Ours only stores it.

## Checked against the game

Each number is how many cases end as in 1.29.2, before and since the rule.

| Probe | What it asks | Before | Now |
|---|---|---|---|
| `target-choice.j` | 46 rooms with two enemies for a player's unit, a Mortar Team or a creep; a better one that comes later; hits; flyers | 22 | 44 |
| `target-choice-computer.j` | 16 rooms for the units of a computer with a melee script | 5 | 13 |
| `acquire-fortified.j` | 25 pairs of armed, disarmed and paused buildings, machines and Footmen for a Water Elemental | 25 | 25 |
| `acquire-swap.j` | 16 chases whose target moves away while another one comes near | 16 | 16 |

The first two run on [an empty map](creep-opening-spells.md#which-enemies-each-spell-wants), the second with a computer as
Player 1:

```sh
build/bin/maptool -scenario build/gen.w3x -data "$(cat .wc3data)/War3.mpq" -player 1,2,2 -save build/duel.w3x
python3 tools/oww.py parity target-choice --ensure --timeout 300 --stock "$PWD/build/gen.w3x"
python3 tools/oww.py parity target-choice-computer --ensure --timeout 300 --stock "$PWD/build/duel.w3x" \
  --import Scripts/target-choice-computer.ai=tools/parity/probes/target-choice-computer.ai
```

The two of the first probe hang on which phase a unit's clock has. Two of the second (c1, c7) do so on the random
[wait before a chase](attack-reaction-delay.md#taking-an-enemy-on): 0.5 s after they took their first enemy a Footman and a
Knight have walked 72 and 62 here and about 124 and 160 there, so the second one is not in reach yet at their first
look. In the third (c15) 1.29.2's unit leaves for the next room, probably on a call.

`acquire-fortified.j` with the armour type changed (`--import war3map.w3u=FILE`, `udty` Large for the Siege Engine, Farm and
Tower, Fortified for the others) showed first that Fortified counts and "is a building" does not.

**The end of a windup.** With `sw_wind` set, `acquire-swap.j` moves the target away at the first `attacked` event. A Witch
Doctor and a Berserker still hit it at 750, a Water Elemental at 600: a shot that has begun reaches farther than one that
starts, and is not called off when its target steps out of the ordinary range.

**Among a player's own.** In `ally-defend.j` a creep that a Footman's call sent at his Farm leaves it for the Footman at
4.3 s and hits him at 5.6 s. Ours takes the Farm at 0.5 s and the Footman at 2.0 s, and used to stay at the Farm (#2313).

**Summons** (#1834, `hero-effects-*.j`): six disarmed enemies stand round the caster, and each of nine kinds goes for the
same ones first now. Eight did since armour counts (`acquire-fortified.j`). The Hawk took a Footman before the Gryphon Rider.

## Not matched yet

- A unit that finds nobody tries the last enemy that hit it, up to 2000 away (0x7c of its attack). Ours forgets that enemy.
- A creep on its way home answers a hit while it itself is within `MaxGuardDistance` of its place. Ours also asks where the
  attacker stands.
- Which phase a unit's clock has ([acquisition timing](neutral-creep-guard.md#acquisition-timing)), so who of a camp looks
  first.
