# When A Computer's Town Is Threatened

`TownThreatened()` is the AI native that Blizzard's melee scripts and most custom AI scripts ask before they launch an
attack, keep pursuing one or choose what to build. It answers whether an enemy's **hit** threatens the computer's
town right now. The same hit sends [the units at home](player-ai-home-army.md) to him, and a serious one the wave too.
Implementation: `ai/g_bot_threat.c` (`G_BotTownHit` from `attack_hit_reacts`, `G_BotThreatTick` from the AI frame). Tests:
`t_town_threatened.c`, `t_home_army.c`, `t_home_army_alarm.c`.

Until [#2908](https://github.com/saschb2b/open-work-work/issues/2908) the engine answered true while any enemy had an
attack order on any unit of the computer. In a 30-minute Footman Frenzy game that was 67% of the time, against 4.9% in
1.29.2. It is 23% now, and the rest comes from more fights at the bases ([the runs](footman-frenzy-ai-research.md)).

## Measured in 1.29.2

All rows come from scripted hits on one computer on `(4)LostTemple`. The AI script wrote the native's answer into the
player's name every 0.01 s and the map script logged each change.

| Question | Answer |
|---|---|
| A script that never called `CreateCaptains` | never true, whatever was hit |
| An enemy with an attack order, or standing in the town | no; the hit itself turns it true within 0.02 s |
| What damage | any hit, attack or scripted, also a lethal one, and one of 0 damage, which ours drops ([#2953](https://github.com/saschb2b/open-work-work/issues/2953)) |
| Whose | an enemy's or a Neutral Hostile unit's, from any distance; not its own, an ally's or Neutral Passive's |
| Which hits count | each unit calls for help once in 3 s, one of a computer whose script runs once in 0.5 s (0x67e330). The hits between two calls count for nothing |
| A building, a worker or a unit the script does not lead | true anywhere on the map |
| The computer's army | true only near one of those |
| A unit of an ally that asks for help | the same: true near something of the computer's own town, whatever the ally has there ([#2954](https://github.com/saschb2b/open-work-work/issues/2954), `ally-defend.j`) |
| A building of an ally without a script | true anywhere on the map after `SetDefendPlayer(true)` ([the answer](player-ai-unit-homing.md#an-allys-building-is-hit)) |

**The army** is every unit a captain took with `AddAssault`. Once the script has called `StopGathering`, as
`common.ai`'s `InitAI` does, it is also every unit made since, workers apart. A unit older than the script and in no
captain is not army. Without `StopGathering` a new Footman counted wherever it was hit. A unit that the script released with
`RemoveGuardPosition` is nobody's (0xac6ae0).

**Near** means within about 899 of the collision (`UnitBalance.collision`) of a living building, worker or other unit
outside the army, measured to the centre of the unit hit:

| Beside | Collision | Counted at | Not at |
|---|---|---|---|
| Farm | 72 | 970.4 | 973.1 |
| Town Hall | 176 | 1072.6 | 1075.2 |
| paused Peasant | 16 | 912 | 920 |
| paused Knight | 32 | 930 | 960 |

The captain's home and the start location do not matter.

**The end.** An answer ends at the next even second of game time, whatever second the script started in. After
`SetMeleeAI` the script also looks at it once a second, counted from `CreateCaptains`. An answer that stands at a look
lasts until the third look after it. `StartMeleeAI` alone does not do this.

| Captains made at | Hit | Ended |
|---|---|---|
| 5.6 s | 19.805 | 20.023, the even second before the first look |
| 5.6 s | 27.102 | 30.625, the third look after 27.625 |
| 5.6 s | 34.406 | 37.625 |
| 6.3 s | 34.406 | 38.320 |
| start of the game | 64.906 | 68.016 |
| start of the game | 69.602 | 70.016 |

The attacker's death or removal ends it at once. While the army fights the attacker within its weapons' reach, the
answer stays. An attacker 900 away held it once the army stood at it, one that the army still walked to did not.

The looks are the defence captain's, which has [the attacker for its enemy](player-ai-home-army.md#when-it-lets-go) from the
first of them on, with or without an army. It keeps to him for three looks after each hit on the town, and for six after it took
an enemy by itself. That explains the answers that lasted longer in the first recordings: each further hit held it for another
three looks, a hit on the army shifted the end, and campaign defenders that hunted an attacker far away once held it for 56 s.

## Open

Tracked in [#2952](https://github.com/saschb2b/open-work-work/issues/2952).

- A second `CreateCaptains` call ended answers 1.2 to 3.9 s after the hit. Ours counts from the first call.
- Without `StopGathering` a computer's first Hero was army without a captain in one run. Ours is not.

## Reproduce

```bash
python3 tools/oww.py parity town-threatened --ensure \
    --import Scripts/town-threatened.ai=tools/parity/probes/town-threatened.ai
```
