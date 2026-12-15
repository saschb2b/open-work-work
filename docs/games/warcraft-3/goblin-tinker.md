# Goblin Tinker: Cluster Rockets, Engineering Upgrade, Robo-Goblin and Demolish

The Tinker, Robo-Goblin, Pocket Factory, and Clockwerk Goblin were introduced
after the 1.07 TFT baseline; see [Warcraft III data version history](data-version-history.md).

## Source data and scope

This implementation uses the active TFT ability rows and the Goblin Tinker MPQ research report. The normal hero is `Ntin`; its mechanical form is `Nrob`. The source and destination share `HeroTinker.mdx`, with `Morph`/`Morph Alternate` and alternate idle/attack/death sequences. Neither form is the Clockwerk Goblin model. Pocket Factory already has a dedicated handler and is integrated with the Engineering variant lookup.

`ANeg` level 1/2/3 supplies movement speed +10%/+20%/+30% and attack damage +2/+4/+6. The authored `DataC`..`DataF` replacement chains cover Pocket Factory (`ANsy` to `ANs1..3`), Cluster Rockets (`ANcs` to `ANc1..3`), Robo-Goblin (`ANrg` to `ANg1..3`), and Demolish (`ANde` to `ANd1..3`). The stock rawcode pairs are kept together in the gameplay module; numeric stats are always read from the active SLK rows. The *learned* `ANeg` hero rank selects the variant; merely displaying an unlearned candidate skill does not activate it. Direct custom-map variant rawcodes remain unchanged.

## Cluster Rockets

`ANcs` and the Engineering aliases are point-targeted; `Area` increases from 200 through 230, 260 and 290. Mana cost 70, cooldown 6 seconds, and range 800 remain shared. The missile art and missile speed come from the ability function data; the stock speed is 700.

- `DataA`: damage **per damage interval**, 11.25/18.75/27.5 at spell ranks 1/2/3, dealt unrounded: every wave logs
  exactly `DataA` on every unit, a Scout Tower included (`tools/parity/probes/cluster-rockets.j`, #1991). Before
  #1991 each wave was rounded so the cast summed right (11, 12, 11, 11; `wc3_cluster_rockets_fraction.*`). After
  the four waves, 1.29.2 logs one more `EVENT_UNIT_DAMAGED` of 0 at about the first wave + `Dur`, on the stunned
  units only, not the tower: that is the stun ending (#1788), not a fifth wave.
- `DataB`: 0.25-second interval.
- `DataC`: the presentation-only number of rockets, 6/12/18. Each rocket does **not** independently apply `DataA` damage.
- `DataD`: shared damage budget per interval, 105/195/300. Damage is scaled to this budget and capped by it, in fractional points.
- `DataE`: structure damage multiplier, 1 in stock TFT.
- `DataF`: 1.01-second damage-sequence window, yielding four 0.25-second pulses.
- `BNcs`: 1.01-second stun applied to eligible **ground** victims; air targets can take damage when allowed by `targs` but are not stunned.
  A volley stuns a unit once, for `Dur` from the first rocket that hits it: later rockets damage a stunned unit
  without renewing the stun. Measured by `tools/parity/probes/hero-effects-neutral2.j` (round Cluster Rockets): the
  Footman's first rocket at 1.27 s, its stun gone by the 2.40 poll, though rockets landed until 2.02. Before #1832
  every rocket restarted it, 1.8 s in all (`wc3_cluster_rockets_stun.*`).

Cluster Rockets is a **channel** (`AB_SPELL | AB_CHANNEL`). Its waves come on the schedule Healing Spray inherits from
it. There are `DataF` / `DataB` waves, rounded down (4 in stock). Wave k lands at EFFECT + 0.79 s + k × `DataB`. The
Tinker keeps casting (`GetUnitCurrentOrder` stays `clusterrockets`) until `DataB` + 0.48 s after the last wave, when
FINISH and ENDCAST fire. That is EFFECT + 1.27 s + waves × `DataB`: 2.27 s in stock. A stop, a move or a stun ends the
channel at once (ENDCAST, no FINISH), and no wave lands after it, not even the first. `CLUSTER_WAVE_FIRST_MS` and
`CLUSTER_WAVE_TAIL_MS` (`s_skills.h`) hold the two constants for both spells. Validation refuses data with no whole
wave (`DataF` < `DataB`), because only the waves' thinker ends the channel.

Measured in 1.29.2 (issue #1386, `build/retail/crock*.j`): a Tinker ordered by script fired at a paused enemy Footman.

| Case | Waves after EFFECT | ENDCAST after EFFECT |
|---|---|---|
| Stock, Footman 189 away | 0.81 / 1.06 / 1.31 / 1.56 | 2.29 |
| Stock, 700 away | 0.77 / 1.02 / 1.27 / 1.52 | 2.26 |
| `DataB` 0.5 (`-obj ANcs.Ncs2:1=0.5`) | 0.81 / 1.31 | 2.29 |
| `DataF` 2 (`-obj ANcs.Ncs6:1=2`) | 8 waves, 0.81 to 2.56 | 3.28 |
| `stop` 0.47 s after EFFECT | none | at the stop, no FINISH |
| Levels 1-3, point 250 away (`cluster-rockets.j`, #1991) | 0.74 / 0.99 / 1.24 / 1.49 | 2.24 |

Ours lands on 100 ms frames: EFFECT at 0.60 for retail's 0.53, waves 0.80 / 1.10 / 1.30 / 1.60 after it.

Before the fix, the engine ended the cast 0.5 s after EFFECT (the backswing), landed the waves from EFFECT + `DataB`,
and let them land whatever the caster did. The heroprobe's ENDCAST at EFFECT + 2.10 s (round 23) came from a Tinker
attacking before the order; the controlled probe above is the reference. Tests: `wc3_cluster_rockets_waves.*` and
`wc3_tinker.*`.

Each successful cast owns a channel thinker (`S_SpellChannelThinker`, `tinker_rockets_think`). Its `class_id` is the
cast's code (`ANcs`); each wave reads the learned Engineering variant's data through `S_TinkerVariant`. Timing,
cursor point, rank and the deterministic visual scatter seed live in serialized edict and channel fields. Caster
ownership is incarnation-safe. The per-pulse budget is shared across eligible targets, and attack spell target filters
exclude friendly targets. Separate non-damaging model projectiles travel to scattered impact points using the existing
projectile movement system, then play their authored death presentations. When retail launches the rockets relative to
the damage waves is unmeasured; the engine launches each wave's share as that wave lands.

## Robo-Goblin

`ANrg` and `ANg1..3` are one-rank ability forms with authored cost 25, cooldown 1 second and 1.5-second morph value. The ability is **not a timed summon**: its no-target orders `robogoblin` / `unrobogoblin` switch `Ntin` and `Nrob` on the **same entity** using `G_TransformUnitType`, preserving Hero level/XP/learned skills, remaining life/mana proportions, owner, inventory, selection, buffs and save identity. Morph selects `Morph` when entering and `Morph Alternate` on return, and enables alternate animation properties for the mechanical form. The reverse command shares the same cooldown ledger as the forward one. Both orders are casts: the `ANrg`..`ANg3` registry rows name `robogoblin` and `unrobogoblin` (`skills/s_skills.c`, as Bear Form names `unbearform`), so either goes through the ordinary no-target cast, pays Cost1 and turns the Tinker at the end of the Dur hold (`A_MORPH_END`). 1.29.2 took `unrobogoblin` from a script with CHANNEL, CAST and EFFECT, paid 25 mana and turned back 1.5 s later (`tools/parity/probes/hero-morphs.j`, #2023); the engine refused it from a script and turned back free and at once from the button. The hold's end (`spell_hold_end`) ends the current order when it is the ability's Order or its Unorder, so the Tinker reads no order after turning back, as after the way out (1.29.2 at t=216); only the Order ended it before. Whether the way back waits for the cooldown is not measured.

On entering robot form, add the current variant's `DataE` Strength (+5/+7/+9/+11); remove exactly that addition on return. `DataF` adds robot armor (+1/+2/+3/+4) in the hero-stat recompute path, not in an accumulating temporary-bonus ledger, on top of the Tinker's own armor, which the form keeps ([a Hero morph keeps the Hero's own stats](unit-stat-modifiers.md#a-hero-morph-keeps-the-heros-own-stats)). Learning Engineering while already transformed changes the Strength difference once and recomputes armor. The `Nrob` UnitBalance row supplies mechanical classification and metal presentation; existing mechanical spell-target restrictions and worker-repair eligibility are reused. Individual retail spell immunities, repair costs and morph switch-frame timing still need retail comparison.

Death ends Robo-Goblin's Strength and armor bonuses before the death callback while keeping the corpse's type `Nrob`.
Revival restores `Ntin` on the same handle before computing revival life and mana. This transition emits no morph
order or spell effect. In 1.29.2 the level-10 stock form dropped from 1250 to 1125 max life and lost 1.0 armor,
including after a script had set armor to zero before the morph. `Aatk` and the learned rank stayed at level 1.
The original 17 s stat change in `hero-morphs.j` came from a lethal hit (#2194). Removing the creeps left all four
live armor and attack controls in form. An explicit `robogoblin` requires `Ntin` and `unrobogoblin` requires `Nrob`.
The command card chooses direction from the current form. Test `wc3_tinker_revive.*` covers a reload while dead,
same-handle revival, both refused orders, and the next valid casts.

## Demolish and Pocket Factory

`ANde` and `ANd1..3` add building-only normal-attack multipliers of 2, 2.5, 3 and 3.5. They are effective only on the mechanical `Nrob` form when it carries Demolish. Apply the multiplier in the shared basic-attack damage path **once**, before regular attack-vs-defense multipliers; no extra splash or spell damage is introduced.

Pocket Factory selects its authored `ANs1..3` record from learned Engineering rank, including `DataA` production interval (stock 5/4/3.2/2.56 sec), `DataB` Clockwerk unit type and `UnitID` factory class. Current factories and missiles retain their source data at launch; future casts use the new Engineering rank. Stock button/learned skill rawcodes remain stable (`ANcs`, `ANsy`, `ANrg`, `ANeg`) so spell costs, cooldowns and hero-skill UI continue to use the learned base code.

## Validation and remaining retail differences

`game/tests/t_tinker.c` supplies synthetic SLK data and regression cases for rank/variant mapping, Demolish values, four Cluster Rockets damage intervals and a mid-salvo save/load. No local compilation or tests were run for this patch.

These are **still unverified** against retail: exact rocket launch frames and scatter/trajectories, damage distribution under simultaneous budget saturation, stun refresh per pulse, whether active salvos survive every interruption, Robo-Goblin unit-classification spell exclusions, 1.5-second morph switch timing and morph sounds, and whether custom-map Engineering changes applied by JASS outside hero learning should trigger an immediate recomputation. The implementation uses one consistent deterministic model for these cases rather than claiming exact retail fidelity.

## Merge hardening (November 2026)

Cluster Rockets reads its actual Engineering Upgrade variant (`ANc1`/`ANc2`/`ANc3`) for all damage, interval, missile count, cap, and lifetime values; the generic `ANcs` rawcode remains the trained ability identity.
