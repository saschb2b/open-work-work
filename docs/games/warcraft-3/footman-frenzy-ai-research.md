# Footman Frenzy Computer Research

Footman Frenzy v5.0 AI (`Footman Frenzy v5.0 AI.w3x`, epicwar) starts one of eight imported clan scripts per
computer player. Players see castles change while attack and armor stay at zero (#2886). That is the map's own
order, the same in 1.29.2. The [player AI](player-ai.md) page covers the natives.

## What each script waits for

All eight wait for the fourth and last castle tier before any research. Level 11 of one line also waits for
level 10 of the other, and a third line waits for both at 20.

| Clan script | Last tier | First line | Second line | Third line |
|---|---|---|---|---|
| FEAR | `h00M` | Attack (`Rhme`) | `Robs` | Armor (`Rhar`) |
| UNDEAD, UNKILLABLE | `h00N` | Attack | `Rugf` | Armor |
| ARCHER | `h00L` | Attack | `R004` | Armor |
| OTHER, WARRIOR | `h00M` | `Robs` | Attack | Armor |
| DEFENDER, SHEEP | `h00O` | Armor | `Rhan` | Attack, never reached |

DEFENDER and SHEEP can never research attack. At `Rhan` 17 their script asks for `R004` 18, which their castle does
not offer, so `Rhan` stays at 17 and attack waits for 20. Both engines stop there.

## Measured runs

Two copies of the map ran in both engines with eleven computers. Extra script lines logged research levels,
upgrade and research events and the AI natives' answers through each player's name.

- **Peaceful, 5000 gold kept in stock.** Every clan followed the table to its end in both engines. FEAR's attack
  10, attack 20, armor 1 and armor 20 finished at 100, 352, 534 and 778 s in 1.29.2 and at 104, 364, 548 and 804 s
  here. Later levels drift because research ends on different sides of a [build pass](player-ai-setproduce.md).
- **The map's own gold and fights, 30 minutes of 1.29.2.** The last tier came after 10 to 28 minutes. Four of
  eleven computers never reached it, three of them because they lost their castle. Of the clans that research
  attack before armor, only ARCHER reached armor, at 28:42.
- **Troops.** At level 20 a Footman made before the research and one made after it show 33-54 damage, 42 armor and
  "20" on both badges in both engines. 100 damage took 27.027 life from the old one beside the castle's Devotion
  Aura and 28.409 from the new one away from it, the same in both.

The runs exposed one engine error: the first research began in a castle still upgrading into the last tier, which
1.29.2 [refuses](building-construction/structure-upgrades.md#requests-while-a-building-is-not-ready). It happened
eleven times in the peaceful run and no longer happens.

One difference remains:

- Clans fight at their bases far more often here. In ten minutes 2541 attacks fell on units within 960 of their own
  building, against 92 in 1.29.2. [`TownThreatened`](ai-town-threatened.md) answers alike while that happens (90% of
  those seconds, 98% in 1.29.2), so it is true for 23% of a 30-minute game here and 4.9% in 1.29.2. It was 67% before
  [#2908](https://github.com/saschb2b/open-work-work/issues/2908). Threatened clans ask for towers first and hold their
  attacks, which can delay the last tier. Why the fights move to the bases is open
  ([#2951](https://github.com/saschb2b/open-work-work/issues/2951)).

A threatened clan that has lost a Cannon Tower ends its build pass there, as in 1.29.2, since
[#2905](https://github.com/saschb2b/open-work-work/issues/2905): nothing can build the tower, and
[`SetProduce` answers false](player-ai-setproduce.md#measured-every-answer). It went on to its research before.
