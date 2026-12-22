# Two Abilities On One Order

A unit can have two spells that answer the same order: a script gave it a second one, or a custom map lists two. No
stock unit does. Measured in 1.29.2 with `tools/parity/probes/shared-orders.j` and `shared-orders-list.j`
([#3128](https://github.com/saschb2b/open-work-work/issues/3128)).

## A target or a point

The order goes to the spell the unit got last. When that one refuses, the next older one gets it, and so on. The order
is refused when none takes it.

| From first to last asked | |
| --- | --- |
| added by `UnitAddAbility` | the last one added first |
| learned by a Hero | the last one learned first (`AHtb`, `ANsb`: both sequences), behind one a script added afterwards |
| the unit type's own list | from its end: `ACsw,Aslo` casts `Aslo` |

Each of these passes the order on: a cooldown, too little mana, a target outside the spell's list, a missing research
and `SetPlayerAbilityAvailable(p, id, false)`.

| Unit, order | 1.29.2 casts |
| --- | --- |
| Banshee (`Aam2`, friends only) with `Aams`, `antimagicshell` at an enemy | `Aams` |
| `ACbn` (50 mana) and `AHbn` (75) with 60 mana, either order of adding | `ACbn` |
| Priest without the research for `Ainf`, with `ACif` | `ACif` |
| `Aslo`, then `ACsw`, `slow` twice within 3 s | `ACsw`, then `Aslo` |
| `ACbz`, then `AHbz`, `blizzard` at a point twice | `AHbz`, then `ACbz` |

## No target

Every spell that can be cast is cast, the oldest first. The order is issued once. Each cast has its own events, cast
point, mana and cooldown. Two War Stomps, `Awrs` added before `Awrg` (H channel, C cast, E effect, F finish, N
endcast, the last letter of the ability, seconds from the order):

| Case | Events |
| --- | --- |
| both ready, 200 mana | `order Hs Cs Hg Cg`, 0.5 `Es Eg`, 1.17 `Fs Ns Fg Ng`; 180 mana spent |
| mana for one | `order Hs Cs Hg Cg`, 0.5 `Es Fg Ng`, 1.17 `Fs Ns` |
| `Awrs` on cooldown | `order Hs Fs Ns Hg Cg`, 0.5 `Eg`, 1.17 `Fg Ng` |
| both on cooldown | refused, no event |

**A spell that is over within its own order is cast alone, the newest first.** The caster is idle again before the next
one is asked. So one order casts the last added of two Wind Walks (`AOwk`, `ANwk`), Divine Shields (`AHds`, `ACds`) or
Immolations, and the next order the one before it. A spell on cooldown fires no event there. Avatar (`AHav`, `ANav`), which
also needs no cast point, casts both, oldest first, as the spells with a cast point do (`same-order-pairs.j`,
`own-buff-recast.j`, [#3344](https://github.com/saschb2b/open-work-work/issues/3344)). `spell_ends_in_order`
(`skills/s_spell.c`) names the classes.

## Every ability has its own cooldown

`Aslo` was cast 2.5 s after `ACsw`, whose cooldown is 8 s, though both are made from `Aslo`. Open Work Work kept
cooldowns by the base ability, so two spells a map made from one, such as two Channels, shut each other off. A
cooldown now belongs to the ability's own code. [Engineering Upgrade](goblin-tinker.md)'s replacements still
keep the cooldown of the ability they replace, and items share by their `cooldownID`. An item does not share with a
Hero's own spell of that code: a Potion of Divinity (`AHds`) leaves the Paladin's Divine Shield ready, and the other way
round (`own-buff-recast.j`, [#3345](https://github.com/saschb2b/open-work-work/issues/3345)). `G_ItemCooldownCode`
(`units/g_items.c`) sets the top bit of an item group's code to keep the two apart.

When a script ends a cooldown (`cooldown-moment.j`, [#3346](https://github.com/saschb2b/open-work-work/issues/3346)):

| Call | An order in the same call or from a 0 s timer | 0.01 s later |
| --- | --- | --- |
| `UnitResetCooldown` | refused, though `BlzGetUnitAbilityCooldownRemaining` reads 0 | cast |
| `BlzEndUnitAbilityCooldown` | cast | cast |
| `UnitRemoveAbility`, then `UnitAddAbility` | cast | cast |

## In the code

`skills/s_order_spells.c` lists a unit's spells on an order (`S_UnitSpellsForOrder`) and offers a target or point
order to one after the other (`S_IssueOrderSpells`). `S_CastOrderSpells` (`skills/s_spell.c`) casts an order without a
target: each further spell gets a cast thinker of its own (`spell_cast_join`), and the caster leaves its cast pose
when the last one ends. `S_SpellCooldownCode` is the key of a cooldown.

```sh
python3 tools/oww.py test wc3-engine 'wc3_shared_orders.*'
python3 tools/oww.py test wc3-engine 'wc3_cooldown_groups.*'
python3 tools/oww.py parity shared-orders
```

`shared-orders-list.j` needs the two unit types its head describes. All 34 scenes of the two probes replay alike but
one: a Blood Mage that got `ACbn` from a script cannot learn `AHbn` in 1.29.2 (its level stays 0), so only `ACbn` is
cast. Ours learns it and casts both.

Two Starfalls channel side by side in 1.29.2 (`same-order-pairs.j`). Here a channel or a morph beside another spell casts
only the older one.

Not measured: the button of the older of two spells (here it casts the spell clicked), a morph beside another spell, and
a skill learned after a script's addition (here it stays behind).
