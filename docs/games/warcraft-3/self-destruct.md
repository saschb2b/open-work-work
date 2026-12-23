# Self Destruct (Kaboom!)

## Contract

`Asds` is `CAbilitySelfDestruct` (parent `AAat`). `Asdg`, `Asd2`, and `Asd3`
are AbilityData aliases whose `code` is `Asds`, so they share
`CAbilitySelfDestruct` and read their own rows through `abilityitem_t.code`.

ROC has `Asds` (DataB=700, no DataE/DataF). ROC has no `Asdg`/`Asd2`/`Asd3`.
TFT overlays `Asds` (DataB=250, DataE=3, DataF=0) and adds the Clockwerk aliases.

Clockwerk Goblins (`ncgb`/`ncg1`/`ncg2`) carry `Asdg`/`Asd2`/`Asd3` in
`UnitAbilities.abilList`. Factory units do **not** carry this ability. Death
detonation is owned by Self Destruct, not by Pocket Factory (`ANsy`) and not by
Clockwerk FOURCC special cases in `unit_die`.

`DataF` (`Explodes on Death`) gates the death path. Stock Clockwerk rows set
`DataF=1`. Stock Goblin Sapper `Asds` leaves `DataF` empty/0 and does **not**
explode when killed.

Kaboom! is an autocast command-card spell (hotkey B, right click for the autocast) on Sappers and Clockwerk Goblins.
`Asds`, `Asdg`, `Asd2` and `Asd3` are registered `AB_SPELL | AB_AUTOCAST` with `SPELL_TARGET_POINT`. A cast always
deals the DataA–E blast where the Goblin stands and kills it, whatever `DataF` says. The walk keeps the selected
entity and its incarnation, follows it and checks it again each tick. Its death, removal or reuse, Stop or another
order cancels the cast.

## What 1.29.2 does

Measured with `tools/parity/probes/kaboom-targets.j`, `kaboom-range.j` and `kaboom-look.j` (#2915).

- **Targets.** The authored `targs` decide. Stock `Asds` names no side, so the Sapper goes off at an own, allied,
  passive or enemy unit, a ward, a tree, crates and a gate. `Asdg` names `enemy,neutral`, so a Clockwerk Goblin refuses
  an own unit, itself, a tree and a ward. A flyer is taken although no row names `air`, and is not hurt. An
  invulnerable unit is refused. A corpse, an item and (for `Asds`) the caster itself stand for the ground there.
  That is the click. A script's order on what the list refuses, a flyer included, goes to the ground under it
  ([what a script may aim a spell at](script-spell-aims.md#spells-with-a-rule-of-their-own)).
- **Ground.** An order or a click at a point walks there and goes off.
- **Reach.** The Sapper went off 94–117 from a unit's centre, 123 from a tree and crates, 100–150 from a Farm, 205–211
  from a Town Hall, 11 from under a Gryphon and 8 from an ordered point. `S_SelfDestructReach` is the full radius plus
  24, the two collision circles plus 16 for a wide building, or contact with the footprint. With a clear line it walks
  straight at the building (`S_SpellStraightApproach`). The route to the blocked centre led to a corner.
- **Autocast.** It walks to the nearest enemy on the ground within the acquisition range: a Grunt at 400 and a Town
  Hall at 600 (its edge is nearer), not a Grunt at 600. An own, allied or passive unit and a flyer are left alone.
- **Damage.** Normal damage of the attack type Spells: 250 took 235.5 from a Grunt (armor 1), 223 from a Footman
  (armor 2), 211.5 from a Spell Breaker and 140 from a Paladin. Spell immunity does not stop it.
- **Death clip.** A cast plays `Death Spell`, which holds the blast. A killed Sapper plays `Death`, which only bleeds
  ([why it flashed](file-formats/mdx.md#squirt-keys-of-skipped-sequences)).
- **An occupied place.** At a point another unit stands on the Goblin gives up beside it, alive
  (`spell-order-rest.j`, #3099). `S_SpellWalksOntoPoint` lets its walk end at the crowd on its goal as a plain move
  does ([crowds at a point](move-crowd-arrival.md)). It kept the order for good.

Gap: the `neutral` token refuses a player allied by `ALLIANCE_PASSIVE` alone, whom 1.29.2 takes.

## Authoritative Fields

WorldEdit `AbilityMetaData` labels (`WESTRING_AEVAL_DDA*` / `SDS*`):

| Field | Meta | Stock Asdg | Stock Asd2 | Stock Asd3 | Stock Asds (TFT) |
| --- | --- | ---: | ---: | ---: | ---: |
| `DataA` | Full Damage Radius | 100 | 100 | 100 | 100 |
| `DataB` | Full Damage Amount | 30 | 60 | 80 | 250 |
| `DataC` | Partial Damage Radius | 250 | 250 | 250 | 250 |
| `DataD` | Partial Damage Amount | 12 | 22 | 30 | 100 |
| `DataE` | Building Damage Factor | 1 | 1 | 1 | 3 |
| `DataF` | Explodes on Death | 1 | 1 | 1 | 0 |
| `Area` | (unused; radii are DataA/C) | 0 | 0 | 0 | 0 |
| `Rng` | cast range (point) | 0 | 0 | 0 | 0 |
| `Dur` / `HeroDur` | cast window | 0.1 | 0.1 | 0.1 | 0.1 |
| `targs` | | ground,structure,debris,enemy,neutral | same | same | ground,structure,debris,tree,ward |

Ubertips reference `DataB` as the listed damage. Buildings multiply by `DataE`. Destructables matching the authored `targs` classes (such as `debris` and `tree`) also take the full/partial blast through the destructable damage lifecycle; a `debris` blast also hits `wall` destructables, matching stock Kaboom's OrcX01_02 support columns. The building factor does not apply to destructables.

## Data Flow

```text
UnitAbilities.abilList (Asdg / Asd2 / Asd3 / Asds)
  -> unit carries Self Destruct
Click / autocast (Asds / Asdg / Asd2 / Asd3):
  click Kaboom -> select entity or ground -> walk within S_SelfDestructReach
    -> point-target execute -> detonate at the Goblin's position
    -> CAbilitySelfDestruct(A_EXECUTE)
       self_destruct_explode(DataA–E)
       unit_die(caster)   /* DataF=0 => no second blast */
Death (DataF):
  unit_die / BTLF expiry -> ent->die
    -> S_UnitDeathAbilities(self)
       -> CAbilitySelfDestruct(A_DEATH)
          if DataF: full/partial AoE via DataA–E
```

## Diagnostic Workflow

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw Asds
build/bin/ability_audit -data 'data/Warcraft III' -raw Asdg
```

## Verification

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.self_destruct*'
make test-wc3-engine WC3_PATTERN='wc3_spell.pocket_factory*'
```

Register `Asds`/`Asdg`/`Asd2`/`Asd3` on `CAbilitySelfDestruct` with
`AB_SPELL | AB_AUTOCAST` and `SPELL_TARGET_POINT`. Do not register abstract
`AAat`.

Command-card regression tests advance `globals.RunFrame` through a moving
target, target death, slot reuse, Stop, and save/load during the approach. The
ability's `A_VALIDATE` owns both unit and destructable eligibility while the
shared approach owns identity, Move cancellation, and point execution. See
[save/load](save-load.md) for the versioned pending-cast contract.
