# Hippogryph Couple (Mount / Pick up Archer / Dismount)

## Contract

`Acoa`, `Acoh`, and `Adec` are one mount/dismount system. They are **not**
Defend (`Adef`), Raven Form, or cargo load. TFT class names:

| Rawcode | Archive | Class | Parent | Role |
| --- | --- | --- | --- | --- |
| `Acoa` | ROC+TFT | `CAbilityCoupleArcher` | `Acou` | Archer mounts a partner unit |
| `Acoh` | ROC+TFT | `CAbilityCoupleHippogryph` | `Acou` | Partner picks up an Archer |
| `Adec` | TFT only | `CAbilityDecouple` | `AAsm` | Rider splits back into two units |

`Acou` (`CAbilityCouple`) is an abstract parent with no AbilityData row. Do not
register it.

The trained `Acoh` command uses the authored 100-unit range to find the nearest
living, friendly `DataA` Archer and picks it up without opening unit-target
mode. The command remains unavailable until `Acoh` is present and research
allows its use. Retail ability data authors `Requires=Reht` for both `Acoa`
(Archer mounts) and `Acoh` (Hippogryph picks up Archer); the `Aco2`/`Aco3`
instant variants carry the same requirement. `Reht` is Hippogryph Taming.
Execution validates the research state as well as the command card, so direct
target casts cannot bypass it. Dismount sets both down at the rider's place with
its facing; where nobody can stand under the rider, the Archer takes the nearest
free place.

Orders (Hive / `OrderIds`): `mounthippogryph` (`Acoa`), `loadarcher` (`Acoh`),
`decouple` (`Adec`). Those of Couple Instant are [below](#couple-instant-orders).

The units an ability uses up die (`G_SpendUnit`, `units/spent_unit.c`): a death
event without a killer, hidden at once, not raisable, and their handles read a
dead unit until their types' `death` time (3 s) is over. Before #3079 they were
freed without an event, so a map that counts its Archers by their deaths kept
counting the ones that had mounted.

### Authored fields (TFT)

| Rawcode | DataA | DataB | UnitID | Rng | Cool | Cost |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| `Acoa` | `ehip` (partner type) | — | `ehpr` (rider) | 100 | 0 | 0 |
| `Acoh` | `earc` (partner type) | — | `ehpr` (rider) | 100 | 0 | 0 |
| `Adec` | `earc` (companion 1) | `ehip` (companion 2) | — | 0 | 30 | 0 |

ROC `AbilityData` keeps `Acoa`/`Acoh` string rows but leaves `DataA`/`UnitID`
empty; `Adec` is absent. Empty UnitID must fail the mount (do not invent
`ehpr`). Stock ubertips still say “cannot dismount”; that text predates TFT
`Adec` on the rider.

`targs` is empty (`_`). Companion gating is ability-owned: same-owner living
unit whose `class_id` equals authored `DataA` (via `S_SpellDataId`).

### Couple Instant

`Aco2`/`Aco3` share `code=Acoi` (`CAbilityCoupleInstant`, parent `AAcs`,
`skills/s_couple_instant.c`): area auto-find, `DataB` move-to-partner flag, and
large area. Their command buttons select the nearest valid partner within
authored `Area` without opening target mode. One of the two walks to the other
and the rider is made where they meet. `Aco2` is the Archer button and searches
for `DataA=ehip`; `Aco3` is the Hippogryph button and searches for `DataA=earc`.
Both create the authored `UnitID=ehpr` rider. Keep them distinct from the
targeted `Acoa`/`Acoh` abilities: the instant rows use `code=Acoi` and retain
their own `DataA`.

1.29.2 `AbilityData` (both archives), with the `AbilityMetaData` field names
read through `UI\WorldEditStrings.txt`:

| Rawcode | code | DataA "Partner Unit Type" (`coa1`) | DataB "Move To Partner" (`coa2`, bool) | UnitID "Resulting Unit Type" (`coau`) | Area | Rng | Cool | targs |
| --- | --- | --- | ---: | --- | ---: | ---: | ---: | --- |
| `Aco2` | `Acoi` | `ehip` | 0 | `ehpr` | 900 | 99999 | 30 | `vuln,invu` |
| `Aco3` | `Acoi` | `earc` | 1 | `ehpr` | 900 | — | 30 | `vuln,invu` |

**Who walks** is the `DataB` of the ordered unit's row: set, it walks to its
partner; clear, it waits and tells the partner to come. With the stock rows the
Hippogryph goes whichever of the pair is ordered: the Archer's `Aco2` sends its
Hippogryph to it, the Hippogryph's `Aco3` sends the Hippogryph itself.

#### Couple Instant orders

What 1.29.2 does with the stock pair, measured with
`tools/parity/probes/couple-orders.j` and `couple-breaks.j`
([#3079](https://github.com/saschb2b/open-work-work/issues/3079)):

| Order | 1.29.2 |
| --- | --- |
| The Archer's `coupleinstant` (its button) or `smart` at the Hippogryph | The Hippogryph is told `coupletarget` at the Archer. The Archer turns to it, raises CHANNEL, CAST and EFFECT that name it, and waits. |
| The Archer's `coupletarget` at the Hippogryph | The same events, but nobody tells the Hippogryph: the Archer waits until it gets another order, also when the Hippogryph has died. |
| The Hippogryph's `coupletarget`, `smart` or `coupleinstant` | It flies to the Archer, which is not told. |
| The two meet, 64 to 88 apart | The Hippogryph raises CHANNEL, CAST and EFFECT that name the Archer. The Rider enters its regions, at the Hippogryph's place and with its facing. A waiting Archer raises ENDCAST and a `stop`, the Hippogryph ENDCAST, then both die. |
| Any order to one of a called pair, or the Hippogryph's death | ends it for both: ENDCAST and `stop` of the Archer, `stop` of the Hippogryph, and then the new order's event. |
| A second Archer's `smart` at a Hippogryph on its way | a follow, as is `smart` without Hippogryph Taming |
| `decouple` | Inside the order: CHANNEL, CAST, EFFECT, the Archer enters, then the Hippogryph, ENDCAST, the Rider's death. |

`coupleinstant` looks for the nearest partner in `Area`; the two target orders
know no distance. `coupleinstant` is refused to a unit that is in a pair, and
all three without the research.

Both units are under an order: `couple_move_walk` and `couple_move_wait`. Each
keeps its part in a pooled [`couple_t`](pooled-entity-state.md) (the partner and
whether it was called), which is freed as it leaves that order. The spell events
are those of a [work that lasts](work-spell-events.md) (`S_WorkCastBegin`). Before,
the partner was sent off with a plain move, a thinker waited for the two to touch,
and scripts heard of nothing.

Ours stops a Hippogryph whose Archer dies on the way. 1.29.2's issued itself a
`smart` at the dead Archer, flew on to its place and stopped there.

**Base class, not rawcode.** Every couple procedure is reached by AbilityData
`code`, so a map's own copy (any alias with `code=Acoi`, `Acoa`, `Acoh` or
`Adec`) is cast from the command card with the unit types its own row names.
The `Acoi` registry row must be `AB_SPELL, SPELL_TARGET_NONE`: an alias resolves
to the row of its `code` (`FindAbilityForCommand`), and `S_SpellAbilityForCode`,
which the command card's `spell_cmd` uses, refuses a row without `AB_SPELL`.
`S_CastNearestCouplePartner` used to accept only `Acoa`/`Acoh`; it now tests the
procedure. `Adec` had no such restriction.

`S_CastCoupleWith(caster, code, partner)` is `smart` at a partner the caller names
instead of the nearest one. The AI's `MergeUnits` uses it to form distinct pairs
([Unit Merging](player-ai.md#unit-merging)); research, ability availability,
cooldown, cost and `Area` are checked as for the button, and for `Acoa`/`Acoh` it
is the ordinary targeted cast. `S_CoupleResult(unit)` names the type that the pair
a unit is in will become, whichever of the two it is. `MergeUnits` lets the unit
whose row authors `DataB` cast when both carry a couple ability; who walks then
follows that row as for a player.

## Data Flow

```text
Acoa/Acoh AbilityData
  -> DataA partner fourcc, UnitID rider fourcc, Rng
CAbilityCoupleArcher / CAbilityCoupleHippogryph
  -> A_VALIDATE: friend + alive + class_id == DataA + UnitID present
  -> Acoh command: nearest valid Archer within authored Rng, then normal cast
  -> A_EXECUTE: SP_SpawnAtLocationNoBirth(UnitID), G_SpendUnit both inputs
Adec AbilityData
  -> DataA/DataB companion fourccs
CAbilityDecouple
  -> A_EXECUTE: spawn DataB and DataA at rider origin, G_SpendUnit rider
Aco2/Aco3 or any alias with code=Acoi
  -> button or coupleinstant (S_CoupleCast): nearest valid DataA partner within authored Area
  -> coupletarget or smart (couple_target_order): the unit the order names
  -> DataB set: it walks; clear: it waits and calls its partner (S_CoupleStartNow)
  -> couple_merge where they meet: spawn authored UnitID rider at the walker, G_SpendUnit both
```

Merge consumes **two edicts** and creates a **third** (Warsmash CoupleInstant /
retail UnitID). Dismount is the inverse. Facing copies from the caster/rider.
HP blending and selection-replacement polish are not required for the first
contract.

## Registry rows

```c
{ "Acoa", CAbilityCoupleArcher, AB_SPELL, SPELL_TARGET_UNIT },
{ "Acoh", CAbilityCoupleHippogryph, AB_SPELL, SPELL_TARGET_UNIT },
{ "Adec", CAbilityDecouple, AB_SPELL, SPELL_TARGET_NONE },
{ "Acoi", CAbilityCoupleInstant, AB_SPELL, SPELL_TARGET_NONE },  /* base class of custom copies */
{ "Aco2", CAbilityCoupleInstant, AB_SPELL, SPELL_TARGET_NONE },
{ "Aco3", CAbilityCoupleInstant, AB_SPELL, SPELL_TARGET_NONE },
```

## Diagnostic Workflow

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw Acoa
build/bin/ability_audit -data 'data/Warcraft III' -raw Acoh
build/bin/ability_audit -data 'data/Warcraft III' -raw Adec
```

## Verification

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.hippogryph_couple*'
tools/oww.py test wc3-engine 'wc3_couple*'
tools/oww.py parity couple-orders --stock MAP
```

`t_couple_orders.c` covers the orders and what scripts hear of them.
`t_couple_custom.c` covers custom copies of `Acoi`, `Acoa` and `Adec` cast from
the command card, who walks for `Aco2` and `Aco3`, and the AI's `MergeUnits`
with a custom copy.

Focused tests cover procedure registration, authored DataA/UnitID/DataB
mapping with non-stock fourccs, targeted mount, nearest-partner Acoa/Acoh and
Aco3 command behavior, training gates, dismount placement, and rejects for
enemy, dead, and wrong-type partners without mana spend.
