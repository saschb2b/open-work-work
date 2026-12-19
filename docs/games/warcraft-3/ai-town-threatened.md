# When A Computer's Town Is Threatened

`TownThreatened()` is the AI native that Blizzard's melee scripts and most custom AI scripts ask before they launch an
attack, keep pursuing one or choose what to build. It answers whether an enemy's **hit** threatens the computer's
town right now. Implementation: `ai/g_bot_threat.c` (`G_BotTownHit` from `attack_hit_reacts`, `G_BotThreatTick` from
the AI frame). Tests: `t_town_threatened.c`.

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
| Hits on an ally of the computer | no |
| A building, a worker or a unit the script does not lead | true anywhere on the map |
| The computer's army | true only near one of those |

**The army** is every unit a captain took with `AddAssault`. Once the script has called `StopGathering`, as
`common.ai`'s `InitAI` does, it is also every unit made since, workers apart. A unit older than the script and in no
captain is not army. Without `StopGathering` a new Footman counted wherever it was hit.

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

## Open

Tracked in [#2952](https://github.com/saschb2b/open-work-work/issues/2952).

- A melee computer with no army or a single Footman sometimes kept the answer until the attacker died, from the second
  hit that a look saw. It did not happen with three Footmen. Ours always ends it.
- After a hit on the army the end shifts by up to 2 s, also for later answers. Ours keeps to the table.
- A second `CreateCaptains` call ended answers 1.2 to 3.9 s after the hit. Ours counts from the first call.
- Campaign defenders hunting an attacker far away once held the answer for 56 s.
- Without `StopGathering` a computer's first Hero was army without a captain in one run. Ours is not.
- Units released with `RemoveGuardPosition` by a script that called `StopGathering` are not measured. Ours no longer
  counts them as army.

## Reproduce

```bash
python3 tools/oww.py parity town-threatened --ensure \
    --import Scripts/town-threatened.ai=tools/parity/probes/town-threatened.ai
```
