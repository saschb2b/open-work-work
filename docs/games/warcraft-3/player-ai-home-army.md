# The Units A Computer Keeps At Home

In 1.29.2 a computer has a second captain, for its defence. It leads whoever is at home: every new fighter that no guard
post wants and whoever a wave leaves behind. It gathers them, takes an enemy near the home and goes with all of them to
whoever attacks the town. Open Work Work gathered each unit by itself and left it standing there until
[#3391](https://github.com/saschb2b/open-work-work/issues/3391), so a hit on the computer's own town moved nobody.

It moves, waits and fights by the rules of the attack captain: [its walk](player-ai-captain-walk.md),
[its group](player-ai-captain-group.md), [its fight](player-ai-captain-fight.md). This page has what differs.

## The rules

Read in the code of 1.29.2's `Warcraft III.exe` (image base 0x400000), which the [recordings](#recorded) bear out.

### Whom it leads

| Rule | Where |
|---|---|
| Once the script has called `StopGathering`, as `common.ai`'s `InitAI` does, every unit that comes into play, but no worker and no building. Whoever is older than that call is the town's | 0xac17c0 |
| A new unit that is no Hero goes to an open guard post of its type instead, with `attack` | 0xac17c0 |
| `AddAssault` takes from it after the wave's own units, the newest first, but no illusion, no busy worker and nobody on an `attack` order. Its first pass leaves out those under half of their life. The second takes them too, or only counts them for a script that called `SetIgnoreInjured` | 0xabaeb0, 0xabb029 |
| `RemoveInjuries` gives it back one of the wave at each call, the worst of those at half of their life or less, but no Hero, illusion or summoned unit. A captain that has come by a Fountain of Health sends all of them there instead | 0xaccb70 |
| `RemoveSiege` gives it back whoever has a siege weapon that reaches over 600 | 0xaccdd0 |
| `IgnoredUnits` counts only those that belong to nobody: the ones a script has released | 0xabca60 |

### Gathering

A new unit counts as [lost](player-ai-captain-group.md#the-rules) until a round finds it near. When the last one missing is
near, all of them get the captain's last order to its goal, also those who stand there already (0xace0f0, 0xacc3b0). That is
the `AImove` a new Footman [gets at his home](player-ai-unit-homing.md#gathering-at-the-home). The order is `move` instead
after a walk home. Nobody is gathered because another one was released.

### The town's attacker

| Rule | Where |
|---|---|
| A hit that [threatens the town](ai-town-threatened.md) sends the captain and all of its units to the attacker with `AImove`, in that instant and wherever they are. The captain listens again from the next even second of game time on | 0xac3890, 0xabb930, 0xac4470 |
| A second attacker changes something only when he is nearer to the captain than the one it knows. It then goes for the Hero of the two, or else for the one with siege damage, or else for the nearer one | 0xac3890, 0xac4260 |
| The wave comes too when the building hit has less than 60 % of its life, or when the enemies within 1200 of the attacker have more than 8 levels in all. A Hero counts half of his, rounded up, and 4. A suicide wave never comes, nor one of fewer than three that is away from its home. A melee script calls the waves of its computer allies in the same way | 0xac3890 |
| For a script that called `SetMeleeAI` he becomes the captain's enemy at its next look, once a second counted from `CreateCaptains`. Nobody gets an order for that | 0xacd6d0 |
| With its units at rest round it the captain sets out after them: 0.56 s in scene 4 of `ai-home-late.j`, where it had come 1171 from its home 4.9 s after the alarm. The recordings with a hit from afar bound it at 0.38 and 0.87 s. While they still come to it, it sets out with them | recorded |
| Whose walk ends before the captain is there gets 851974 and `attack` where the attacker stands. When the captain comes within 200 of him all the others get `attack`, wherever they are | 0xac9560, 0xaca2b0 |
| Without `SetMeleeAI` it only meets him at the end of its walk, as any other enemy near it | 0xacd6d0 |
| A group of either captain's that was called together goes to him with `AImove` once everybody is there, and keeps its goal | 0xace24d, 0xad21a0 |
| Nobody goes for him by himself, answering the call for help, or steps back from him while their player does not see him | 0xb1a100, 0xb65a4e |
| In a fight the alarm sends nobody elsewhere. Whoever does not strike at that moment gets `attack` where the attacker stands | 0xacba90 |
| One that nobody can hurt when he strikes, a Paladin with Divine Shield say, is the captain's enemy all the same. One who becomes invulnerable during the fight is lost, as in [any other](player-ai-captain-fight.md) | 0xacd6d0 |

### When it lets go

| Rule | Where |
|---|---|
| At the third look after the last hit on the town, or the sixth after it took an enemy by itself. A look that finds a weapon of its units cooling down begins the count anew, but not one of the first three after it took him, and only for units that fight hand to hand. Shooters alone let him go every six seconds and take him again in that instant | 0xacd987, 0xb21320 |
| From more than 710.6 off it is at home at once then, and all of them get `move` home. Nearer than that nobody gets an order, and those on their way to him walk on. A further alarm to that place, or to one less than 200 from it, is silent for them too | 0xacb170, 0xacc4a0 |
| When its enemy is dead they go on to the next one near, or gather at its goal with `AImove`. For the town's attacker that is the place where he fell, and it stays there. Fewer than three go home | 0xacd360, 0xacb210 |
| The same when a script removes him and the captain had fought him before he struck the town. If the town's alarm had called it, they go back to the goal it had ([recorded](ai-unit-flee.md#what-follows-a-step)) | 0xacd360 |
| `SetGroupsFlee` does not concern it: it fights on however outweighed it is | 0xad1d00 |

### Alone

| Rule | Where |
|---|---|
| Without a unit left it is at home at once and has its goal there again, but not from less than 710.6 off. It asks for that when it loses one of them, when its fight ends and when its home changes | 0xad1d00, 0xacd360, 0xacdb40, 0xad0630 |
| Nearer it goes on to its enemy or its goal at 522 a second, and turns home from there: from the field at once. At a goal near its home it stays, and whoever is made later gathers there | 0xac9560, 0xad24b0, 0xacb170 |
| At rest it sets out for nobody. The town's attacker becomes its enemy at its next look, no more | 0xacd2b0 |

`CaptainInCombat(false)` and `TownThreatened()` are true for as long as it holds the attacker for its enemy, so for a computer
without an army too each further hit makes them last another three looks.

### Ghouls

| Rule | Where |
|---|---|
| While the town has an attacker, each `HarvestWood` at the main town gives the captain every unit without one that gathers as a Ghoul does (ability class `Ahrl`), out of its work too and also with no tree left. A `HarvestWood` for another town calls nobody | 0xabf1f0, 0xac9090 |
| No wood pass gives a Ghoul work then: it ends at the first `ugho` without any. Peasants and Wisps go on | 0xabf606 |
| Without an attacker a pass takes [the newest first](player-ai-gathering.md#which-worker-a-pass-sends), whichever captain has them. After `SetSlowChopping(true)`, which `common.ai` calls for every campaign computer, it leaves those with a captain alone | 0xabf4f0, 0xabf64e |
| Neither captain takes one that carries lumber ([what the natives change](player-ai-captain-walk.md#what-its-natives-change)) | 0xabaeb0 |

## Recorded

Plunder Isle, points relative to the computer's start location. Its Town Hall stands there, and the home is (256, 288). The
probes are in `tools/parity/probes/` with their `.ai`, each with its command in the header. The enemy is a paused Footman
whose hits are scripted.

`ai-home-army.j`, 22 scenes of 20 s with a melee script's settings and four Footmen at the home. He comes at 6.0 s and hits
for the first time at 6.5 s:

| Scene | 1.29.2 |
|---|---|
| He stands 400 or 600 from the home | all four get `attack` at his place at 6.0. 800 away: nothing |
| 1500 away, he hits one of them, once or six times | `AImove` and `attack` to his place for all of them in that instant. They take him up together at 10.5 to 10.9, the first of them 570 to 700 away |
| 1500 away, he hits the Town Hall once | `AImove` to him for all at 6.5, `CaptainInCombat(false)` true from 7.2. At 10.0 `move` home for all, and both answers are false |
| The same with six hits, one each second | the first three get 851974 and `attack` as each arrives (12.3 to 12.8), the last one `attack` at 13.0. The fight goes on |
| He hits a Peasant beside the hall once | the threat ends at the even second, 7.2. They walk on, and all get `attack` at 11.5, when the captain sees him |
| 2560 away, six hits | at 14.5, three looks after the last one, `move` home and `move` on the captain for all in one instant, and `move` home again a second later |
| 700 away, he hits the hall once | `attack` at 6.0, nothing for the hit. He dies at 18.8: 851974 and `attack` at his place for each of them, then `AImove` to where he fell. The armies of all later scenes gather there |
| A fifth Footman is made at home while the others are on their way | `move` to the captain out in the field, not home, and `attack` with the last of the others at 10.0 |
| 400 away, he is killed or removed 3 s later | 851974 and `attack` at his place for those who fought him, then `AImove` home for all |
| The same, he is moved 1500 away | they follow him |
| Three Knights, 400 away | they fight on |
| Three more Footmen are a wave at rest, six hits at the hall from 1500 off | the home army goes as without it. The wave gets no order at first: he stands in the fog. At 10.5 the others see him and its three go for him by themselves. At 14.5 their captain calls them back with `AImove`, and at 16.5, all together again, they get `AImove` to him |
| The wave is on its way to its goal | the same, and as it comes to its goal at 9.8 it goes on to the attacker with `AImove`. After a single hit the threat is over by then, and it goes home |
| The wave is in a fight on its way | it fights on |
| No army at home | `TownThreatened` at once, `CaptainInCombat(false)` 1.2 s later, both until three looks after the last hit |
| A Footman attacks a Farm 1300 away in earnest | as with six hits at the hall |

`ai-home-late.j`, 8 scenes of 24 s with three Footmen:

| Scene | 1.29.2 |
|---|---|
| A fourth is made 600 from the home at 8.0 | at 8.5 all four get `AImove` to the home, newest first |
| The same, 1500 from it | nothing at 10.0, when he is 972 away. `AImove` for all four at 11.0, when he is 709 away |
| `SetCampaignAI`, one hit from 1500 off | `AImove` to him for all. The threat ends at the even second. All get `attack` at 11.0, when the captain sees him |
| The same, he is removed 3 s later | they walk on. The first to arrive gets 851974 and `AImove` on the captain, and at its next look all get `AImove` home |
| `SetMeleeAI`, one hit from 1500 off, he is removed 3 s later | `AImove` home for all in that instant, both answers false |
| The same from 2560 off | the threat was over before. They walk on, and `AImove` home comes when the captain arrives |
| `SetMeleeAI`, one hit, and in that instant a fourth is made 700 from the home | `AImove` to him for the three. Half a second later the threat is over and the fourth one near: `AImove` home for all four |

`ai-home-shots.j`, 4 scenes of 26 s. He comes at 6.0 and strikes nobody:

| Scene | 1.29.2 |
|---|---|
| Three Riflemen at the home, he stands 400 from it | `attack` at 6.0. At 11.5, 17.5 and 23.5 each of them gets 851974 and `attack` at his place, and then all get `AImove` to the home and `attack` at him, in one instant. `CaptainInCombat(false)` stays true |
| Two Riflemen and two Footmen | they fight on without another order |
| Three Riflemen are a wave, he stands at its goal | the same |
| Three Footmen are the wave, he is moved 1500 away at 14.0 | they follow him and strike again at 19.6 |

`ai-wood-threat.j`, 6 scenes with a Necropolis and a wood pass every two seconds. He comes 1500 west of the home at 10.0 and
hits the Necropolis from 10.5 on, once a second:

| Scene | 1.29.2 |
|---|---|
| Three Ghouls at the trees, six hits | the pass at 10.5 gives each 851974 and `move` on the captain, and in that instant all get `AImove` to him. `attack` as each arrives, at 13.3, 14.2 and 15.7 |
| The same, one hit | the pass at 12.0 calls them. At 14.0 the captain lets him go, and the pass of that instant sends them back to the trees with the ten lumber each has |
| Two Ghouls, and two Abominations at the home | the Abominations set out at 10.5, and the pass at 11.5 has the Ghouls follow. He dies at 24.9, and the pass at 25.5 sends the Ghouls back |
| `SetSlowChopping`, and a wave takes two of three Ghouls | the two stay with it through every pass. The pass at 13.0 calls the third |
| Three Peasants | they stay at the trees |
| No enemy, `SetSlowChopping`, and from 8 s on the script asks for a wave of all three each second | 852660 for each, and for whoever still has lumber again at the next calls. Two have brought theirs home by 10.2 and are taken, the third at 11.2. They stay until `SetSlowChopping(false)`, and the next pass takes all three back |

`ai-gather-held.j` has [who holds the others back](player-ai-released-units.md#gathering-at-the-home), `ally-defend.j` what
[a hit on an ally's building](player-ai-unit-homing.md#an-allys-building-is-hit) does, and `ai-captain-step.j` what the
wounded do that [step back from a hit](ai-unit-flee.md#what-follows-a-step), all with the same captain.

Two clocks run in these recordings, half a second apart in most of them. The looks for an enemy and at his end count from
`CreateCaptains`. The rounds that ask who is near fall on whole seconds of game time.

## In the engine

- `ai/g_bot_home_army.c`: who joins (`G_BotEnlist`, `G_BotTakePost`), what becomes of an order (`G_BotArmyArrive`), the way
  on (`G_BotArmyGoOn`) and home (`G_BotArmyReturn`), and the Ghouls of an attacked town (`G_BotCallGhouls` and
  `G_BotKeepsGhoul`, asked by the wood pass). Everything else is the attack captain's code, asked with
  `G_BotCaptainDefends` where the two differ.
- `ai/g_bot_threat.c`: `G_BotTownHit` weighs a hit on the town, `threat_alarm` sends the captains, `G_BotThreatTick` has the
  captain take the attacker and let him go. `units/call_for_help.h` has who hears a hit and the pause between two calls.
- `G_BotCaptainStrike` in `ai/g_bot_captain.c`: `attack` for all of them once the captain stands before its enemy.
- `ai/g_bot_home.c` keeps each unit of a computer without such a captain, as before: a script that never called
  `StopGathering` or `CreateCaptains`.
- `botThreat_t` and `botCaptain_t` in `ai/bot_state.h` are [saved](save-load.md) with a running AI.

Tests: `t_home_army.c`, `t_home_army_gather.c`, `t_home_army_alarm.c`, `t_home_army_end.c`, `t_home_army_wood.c`,
`t_captain_step.c`, `t_bot_ally_defend.c`, `t_ally_defend_callbacks.c`, `t_town_threatened.c`, `t_player_call_for_help.c`.

## Left open

- 1.29.2's captain is a mover with a size of its own, and its units hold it up on the way and at the enemy as well: it came
  1.7 s after a straight walk in scene 7 of `ai-home-army.j`. Ours only sets out late, and all of them get the `attack` about
  a second earlier.
- An Ancient that `AddAssault` takes also gets the order to uproot and 851974 (0xabb089). Ours stays rooted.
- In one of the attack captain's states, not looked into further, `AddAssault` hands the wave's units under half of their
  life to the captain at home, but no Hero (0xabc940). Ours leaves that to `RemoveInjuries`.
- It orders its group newest first. Ours goes by the places in the formation.
- The last unit to come home gives 851974 twice at the first gathering of most scenes, once later. Ours gives it once.
- A main hall of the computer's that comes into the captain's sight, half as far as its group may spread, while it is over
  710.6 from its home makes that place its home (0xac8de0, unless `SetCaptainChanges(false)`). After the scene with the enemy
  2560 away its units gathered 780 from the home. Ours keeps the home.
- What it sees there it also tells its computer allies (0xac94b0), and it remembers fountains and shops. Ours does neither,
  so its wounded never go to a fountain.
- An ally computer's wave comes in 1.29.2 when any unit of a player without a script is hit near its town (0xabda40).
- `AddAssault` for one form of a unit takes the others as well: a Druid of the Claw as a bear, a Troll Berserker for a Troll
  Headhunter. Ours only takes the type asked for.
- Of two attackers of one rank 1.29.2 goes for the one with the shorter way on foot, ours for the nearer one.
- An idle unit that answers a call for help fights for itself in 1.29.2, and only a unit that finds its enemy by itself has
  the captain take him (0xac62a0). Ours takes whomever one of its group fights.
- If the computer cannot see the attacker at one of its looks, 1.29.2 makes his place the captain's goal for good and sends
  everybody there again each second (0xacb210). Ours follows him without a new order.
- A unit beside an enemy it cannot hurt ends each `attack` at once. 1.29.2's captain then gives it the next one, every 0.36
  s. Ours gives it one.
