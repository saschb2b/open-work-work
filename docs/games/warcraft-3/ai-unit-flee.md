# When a computer's unit steps back from a fight

A melee computer (`SetUnitsFlee`, `SetHeroesFlee`, both on in `Scripts\human.ai` and the other race scripts) has a
wounded unit step back from the enemy that hits it. It does not send it home. This page has the rule 1.29.2 follows, the
measurements behind it and what is still open. The rule is `G_BotFleeHit` in `games/warcraft-3/game/ai/g_bot_flee_step.c`,
the length of the step `S_FleeStep` in `skills/s_attack_flee.c`. Tests: `t_bot_step_cases.c`, `t_bot_flee_hit.c`,
`t_bot_flee_band.c`, `t_bot_flee_away.c`.

## The rule

A unit steps back in the instant of a hit, before the hit hurts it, and at no other time. That goes for a Hero as well. It
steps again at the next hit once the step is over, and in between its captain sends it back into the fight
([What follows a step](#what-follows-a-step)). The rule is read in the code of 1.29.2's `Warcraft III.exe` (image base
0x400000): 0xb65920 answers the hit, 0xba94a0 decides, 0xb67ce0 has the length. It agrees with every case
[recorded](#every-kind-of-unit).

**Who can.** A unit of a computer whose script has not released it (`RemoveGuardPosition`), with its policy on:
`SetHeroesFlee` for a Hero, `SetUnitsFlee` for all others. It has to see its attacker and be free to walk. An image, a
summoned unit, one on its `move`, one on Hold Position and a type with `canFlee` 0 never step back. An attack counts and so
does a spell. The damage over time of a buff does not.

**When.** "Its range" is that of its weapon for the attacker and "his" the range of his for it. Life is what it had before
the hit.

| The unit | Steps back |
|---|---|
| has no weapon | always |
| is slower than 100, or its attacker has no weapon | never |
| is hit by one that cannot come after it: a building, one on Hold Position or held in place | if its range is the longer one. Under a net on him also if it is fighting somebody else |
| any | from 200 to 210 life |
| his range is under 200, or its own over 200 | from 300 to 310, 400 to 410, 500 to 510 and 600 to 610 |
| is no Hero | under 150 |
| is a Hero | from 300 to 310 and 400 to 410, under 200, under a third of his maximum. One who shoots also whenever a Hero strikes him hand to hand |

**How far.** Straight away from the attacker under a `move` (851986), and 851974 at its end. A Hero under 200 life or a third
of his maximum goes 1200. The others go 100 further than the attacker reaches: 190 from a Footman, 500 from a Rifleman,
550 from a Gryphon Rider, 800 from a Guard Tower. From an attacker without a weapon it is 300. A unit hit from its own spot
goes the way it looks. One that [has nothing to hit back with](flee-when-hit.md) and stands idle goes as far, whatever its
life and the policies.

**What comes first.** 1.29.2 asks the unit's abilities in the order of their list, and the step is the walk's answer, the
last one (0x6678c0). So [the spells that answer a hit](ai-spell-casting.md) come before it: a unit walks away under
its Mana Shield, and a meal ends as it begins. No step breaks a teleport that has begun.

| Constant | Value | Source |
|---|---|---|
| `STEP_LIFE` | 150 life before the hit | steps at 148, never at 150 or 152 (fightfleeB) |
| `STEP_BAND` | 10 above the hundred, its end included | steps at 409.9 and 605, never at 410.1 or 610 (fleebandB). A script's 410 has a hair more by the time of the hit, the full 410 of a Gargoyle has not and steps |
| `STEP_SHORT` | 200, the range that divides fighters from shooters | read |
| `STEP_SLOW` | speed 100 | read |
| `BOT_FLEE_HERO_FRACTION`, `FLEE_HERO_LIFE` | a third of the maximum, 200 life | Mountain King and Paladin run at 32%, not at 34% (#868); Archmage at 195, Paladin at 210 of 650 |
| `FLEE_HERO_RUN`, `FLEE_STEP_MARGIN`, `FLEE_RUN` | 1200, 100 past his range, 300 | recorded |

## Measurements

### Every kind of unit

`tools/parity/probes/ai-hit-step.j` strikes six units of a computer at a time on Plunder Isle, each with one life and once
for 5, all in one instant (#3395). Life in the table is that before the blow, of a maximum of 420 for a Footman, 535 for a
Rifleman and 835 for a Knight.

| Struck by | Step | Who steps | Who stays |
|---|---|---|---|
| a Footman 100 away | 190 | Footman 409, Knight 609, Peasant 200, Wisp 110, Water Elemental 100, Mountain King 405 and 605 | Footman 411, Knight 611, Rifleman 350, Mountain King 340, Archmage 440 |
| the same | 1200 | Mountain King 230, Archmage 195, Paladin 210 | |
| a Footman on Hold Position | 190 | Knight 611, Rifleman 310, Mountain King 340 | |
| a Rifleman 300 away | 500 | Footman 100 and 205, Rifleman 405, Gargoyle 410 | Footman 405, Knight 505, Mountain King 505 and 605 |
| a Gryphon Rider 300 away | 550 | Footman 205 and 350, who cannot hit him | Rifleman 350 |
| a Guard Tower 500 away | 800 | Mortar Team 205 and 350, Footman 205 | Footman 405, Rifleman 450, Archmage 440 |
| a Mountain King 100 away | 200 | Archmage 440 | |

- A Mountain King with 405 life went 500 from a Rifleman: the band counts for a Hero whatever the ranges.
- A Footman hurt by a spell stepped like one that was struck. One struck from its own spot went 190 the way it looked.
- A Mountain King with 100 life stayed 300 from a Footman who did not strike him. Ours ran.
- A Footman released by its script and one on its `move` stayed.
- With both policies off nobody stepped but an idle Mountain King struck by a Gryphon Rider, 1200.

Ours had every unit step 189, from a shooter as from a fighter. A Hero ran on a scan every quarter second while an enemy
stood within 800 of him.

### Units held at one life

Probes `fightfleeA` and `fightfleeB` were run with `tools/oww.py retail` on 1.29.2. They are generated by
`build/probe/run.py` and `gen.py` (the homing kit, spliced into Plunder Isle). The setup:

- Player 2 is a Human computer running the melee AI.
- Each scene makes six units of the computer fresh. Each is held at one life through `SetWidgetLife` every 0.05 s,
  and each has an adjacent enemy Peasant (player 1, 20000 life) attacking it.
- Every order, hit and attack event is logged.

Each cell lists the units' step moves in that scene; "-" means no step.

| Unit (maximum life) | 120 | 140 | 144 | 146 | 148 | 150 | 152 | 154 | 160 | 180 | 250 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Footman (420) | 5 | 6 | 5 | 4 | 6 | - | - | - | - | - | - |
| Rifleman (535) | 5 | 6 | 5 | 4 | 6 | - | - | - | - | - | - |
| Knight (835) | 6 | 6 | 6 | 2 | 6 | - | - | - | - | - | - |
| Mortar Team (360) | 5 | 5 | 5 | 5 | 5 | - | - | - | - | - | - |
| Footman (200, `BlzSetUnitMaxHP`) | 5 | 6 | 5 | 5 | 6 | - | - | - | - | - | held at 200: 6 |
| Footman (1000) | 5 | 6 | 5 | 6 | 6 | - | - | - | - | - | - |

- Every step was a move 188 to 190 long, straight away from the unit's own Peasant, who reaches 90.
- Every step came in the same frame as a hit on that unit.
- The Footman of 1000 life steps at 14% and the one of 420 at 35%: the threshold is an absolute life, not a share of
  the maximum.
- #868's earlier per-type thresholds (35% for a Footman, 39% for a Rifleman, 40% for a Mortar Team) are all about
  145 to 150 life.

### Earlier runs

- `tools/parity/probes/ai-flee-pickup.j` (#584). A second sweep and a held-fraction run followed (#868 comments).
- The Hero numbers come from these: the 1200 step starts between 32% and 34%.
- They also showed the scattered high-life steps explained under [The bands above 150](#the-bands-above-150).

### The bands above 150

Probes `fleebandA` and `fleebandB` (2026-12-14, the same kit, `build/probe/run.py`) hold each unit at one life,
14 s a scene, a hit every 2 s. A star marks a life that stepped on every hit:

| Units | Lives held |
|---|---|
| Footman (420) | 398, 399.9, 400\*, 401\*, 403\*, 406\*, 409\*, 409.5\*, 409.9\*, 410, 410.1, 410.5, 412, 420 |
| Rifleman (535) | 500\*, 503\*, 506\*, 509\*, 512, 515 |
| Footman (420) | 199.9, 209.5\*, 209.9\*, 210 (2 of 7 hits), 210.1, 210.5 |
| Footman, maximum set to the life held | 175, 190, 200\*, 210\*, 220, 250, 300\*, 350, 400\*, 420 |
| Footman (200) | 196, 197, 198, 199, 199.5, 200\* |
| Knight, Rifleman, Mortar Team (maximum 200) | 200\* |
| Knight (835) | 200\*, 205\*, 300.5\*, 400\*, 405\*, 500\*, 505\*, 600\*, 605\*, 610, 699, 700, 709, 750, 799, 800, 809, 810 |
| Footman (2000) | 1000, 1005, 1009, 1010, 1050, 1100, 1105, 1200, 1500, 1900, 1909, 2000 |

Free from full life, six Footmen stepped at 400.2 to 408.1 and at no other life, and three Riflemen at 501.1 to
509.5. So every high step seen before falls in a band: the walking Footman's 409 of 420 (#1372), the free scene's
406, 401 and 509, the 200 Footman at full life, and #868's Knight at 60% (501 of 835) and Footman of 1000 at 60%,
50% and 40%. 1.29.2's code compares with those numbers (0xba94a0). `t_bot_flee_band.c` checks the edges.

## What follows a step

The captain that leads the unit says what it does next: the attack captain for one in a wave, the
[defence captain](player-ai-home-army.md) for one at home. Ours left the unit standing where the step had brought it until
it saw an enemy by itself ([#1372](https://github.com/saschb2b/open-work-work/issues/1372)). Read in the code of 1.29.2's
`Warcraft III.exe` (image base 0x400000):

| Rule | Where |
|---|---|
| A unit whose order is `move` does not step back from a hit: not on its way to its captain, not on its way home and not during a step | 0xba953b |
| Nor does a unit whose player does not see the attacker. A Footman with 402 life that was hit out of the fog from 1500 off did not (`ai-home-army.j`, scene 5) | 0xb65a4e |
| At a hit the step comes after the unit's own spells, then the alarm of its town, then the answer of its captain. Each is an order, and the last one is walked | 0x6678c0, 0xb65b15, 0xac3890 |
| When its order ends, the unit gives 851974, and in that instant its captain says what is next. One that is not near the captain gets `move` on it. One that is near gets `attack` where the captain's enemy stands now. Without an enemy it gets the captain's last order, on the captain, while that is on its way, and nothing at all once it is at its goal | 0xad8830 |

`tools/parity/probes/ai-captain-step.j` records it on Plunder Isle: three Footmen of a computer, one of them held at 100
life, and an enemy who attacks only this one from 5.0 s on. The script removes him at 15.0 s.

| Scene | 1.29.2 |
|---|---|
| At home, he stands beside them | the captain takes him by itself at 5.0, `attack` for all. First hit at 5.67: the step and `attack` in one instant for this one alone, as the town's alarm sends whoever does not strike. Five more hits: the step, 0.8 to 1.2 s later 851974 and `attack` |
| The same, he is invulnerable | at the first hit the step, then `AImove` to him for all three, the alarm. He is the captain's enemy from the next look on, though nobody can hurt him. Later hits: the step, then 851974 and `attack` |
| Made 1500 from the home, hit on the `move` to its captain | no step. The captain takes him, `attack` for all. The next hit comes out of that `attack`: the step, 851974 and `move` on the captain. Half a second later it is near the captain, and gets `attack` |
| The same, he is invulnerable | nothing, 1083 from the hall |
| In a wave on its way | `attack` for all at 5.0. Seven hits: the step, 0.8 s later 851974 and `attack` |
| The same, he is invulnerable | each hit out of the `AImove`: the step, 851974 and `AImove` on the captain, who walks on. Two hits on the way home, a `move`: no step |
| He is removed | `AImove` for all to his last place, where they stay, if the captain had taken him before he hit anybody. Back to the goal they had if the town's alarm had called them |

The rules also explain the 366 unit steps of fleebandA, fleebandB, fightfleeA and fightfleeB, each followed to the unit's
next order:

| Next order | Steps | When | Who gives it |
|---|---|---|---|
| `attack` in the hit's own frame, or up to 0.23 s later | 68 | with the step, before the unit has moved | the captain that takes the attacker, or the town's alarm. Other units of the scene get it in that frame too: those who strike nobody |
| `attack` part of the way | 74 | 0.05 s to 1.7 s, median 0.52 s, many at a whole second of the AI's | the captain's round, which finds the unit near again (0xace208), or its look, which takes the next enemy |
| 851974, then `attack` (197) or a `move` on a widget (21) in the same frame | 218 | 0.34 s to 4.6 s, median 0.80 s, 51 of them short of the step's end, blocked by another unit | the captain, at the end of the step. The widget is the captain itself, which walked from the home to the fight at about 260 a second |

### In the engine

`attack_hit_early` in `skills/s_attack.c` answers a hit before its damage event: the unit's own spell (`S_TryUnitAIHitCast`),
then the step (`G_BotFleeHit`). A damage trigger reads the step's order already. `attack_hit_reacts` has the two answers after
the event: `G_BotTownHit`, `G_BotCaptainHit`. `G_BotFleeStep` publishes the step as a point `move` to both trigger scopes and
remembers it for a unit that a captain leads (`BOT_HOMING_STEP`, `own_point`). When the step ends, `G_BotStepEnded` asks the
captain (`G_BotCaptainNext` in `ai/g_bot_captain_orders.c`). Tests: `t_captain_step.c`, `t_flee_point_order.c`.

A computer whose script leads nobody at home, without `StopGathering` or `CreateCaptains`, keeps the older answer. In a stock
melee repeat with one Footman chasing another, steps at 3.523 and 3.664 s both gave way to a point attack at 4.008 s, and
`G_BotHomeFight` resumes the attack on the gathering tick when the unit is still on its own step and its original attacker
is the only unit pursuing it. A replacement order or a completed step is left alone (`t_home_step_answer.c`).

## Left open

- 1.29.2's captain says what is next at the end of any order of a member's, a script's too. Ours does at the end of a step
  and of its own orders to the units at home.
- A worker's step ends with 851974 in 1.29.2 and its job in the same instant. Ours gets the job at the next harvest pass.
- A computer's unit that a Hero of its own side hurts without attacking it runs as well, from the enemy it is fighting or
  else from the Hero (0xb65a75). Ours stays.
