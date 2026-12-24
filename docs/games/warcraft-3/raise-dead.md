# Raise Dead's corpse search

How far Raise Dead (`Arai`, its creep alias `ACrd` and the item `AIrd`) looks for its corpse, as measured in 1.29.2.
Which corpse it picks among those in reach, the summons and the limit check are in
[Corpse mechanics](corpse-mechanics.md#raise-dead-arai-acrd-aird).

## The rule

A corpse is in reach when the gap between the caster's edge and the corpse's edge is at most the caster type's
`UnitWeapons.slk` `acquire`:

```text
distance(caster, corpse) - caster collision - corpse collision <= caster's acquire
```

The command-card cast and autocast search alike. The row's `Area1` (900 in the stock row), its cast range (`Rng1`,
600) and a script's `SetUnitAcquireRange` do not move the edge. A unit the ability is given searches by its own
type's `acquire`. The cast range still decides how far the caster walks before it casts: a Meat Wagon (acquire 1150)
walked from a corpse at 1200 to about 675 before casting.

## Measured in 1.29.2

Probe maps with custom Raise Deads (`maptool -objects`, zero cost for units without mana), Footman, Tauren and
Peasant corpses (collision 31, 48 and 16) killed by `KillUnit`, autocast switched on by `raisedeadon`, and the
command-card cast pressed with `ForceUIKey("R")` on a selected Necromancer. Raised means a `SPELL_EFFECT` naming
the corpse.

| Caster (acquire, collision) | Corpse at | Raised |
|---|---|---|
| Necromancer (600, 16) | Footman 550, 650 | 550 yes, 650 no |
| Necromancer | Tauren 655, 675 | 655 yes, 675 no |
| Necromancer | Peasant 625, 640 | 625 yes, 640 no |
| Necromancer, Area 300 | Footman 450 | yes |
| Necromancer, Area 1500 | Footman 1200 | no |
| Necromancer, cast range 1000 | Footman 750 | no, by autocast or the command card |
| Necromancer, cast range 300 | Footman 450 | yes |
| Necromancer, `SetUnitAcquireRange` 300 | Footman 450 | yes |
| Necromancer, `SetUnitAcquireRange` 1000 | Footman 750 | no |
| Necromancer, command card | Footman 300, 550, 650 | 300 and 550 yes, 650 no |
| Ghoul (500, 31) | Footman 550, 575 | 550 yes, 575 no |
| Ghoul | Tauren 570, Peasant 555 | Tauren yes, Peasant no |
| Crypt Fiend (700, 32) | Footman 680, 760 | both |
| Meat Wagon (1150, 48) | Footman 1100, 1200 | both |

Not measured: a caster whose `acquire` is 0 (Shade, Wisp) and a corpse carried in a Meat Wagon.

## Script orders

A script cannot order the spells that pick their own corpse. Measured in 1.29.2 with probe maps (`ims.j` to
`ims4.j` in the spells workers' notes, run as in [pathing footprint](pathing-footprint.md#measured-in-1292)), each
order given once at 1 s with a Footman corpse at 150 to 300 and the caster's mana full:

| Order | Native | Returned | What happened |
|---|---|---|---|
| `raisedead` (Necromancer) | `IssueImmediateOrder`, by name and by id 852197 | false | nothing |
| `raisedead`, autocast switched on first | `IssueImmediateOrder` | false | nothing |
| `raisedead` | `IssueTargetOrder` on the corpse, `IssuePointOrder` at it | false | nothing |
| `instant` (852200, Necromancer) | `IssueImmediateOrder` | true | cast on the nearest corpse ([below](#the-corpse-in-the-events)) |
| `carrionscarabs` (Crypt Lord) | `IssueImmediateOrder`, `IssueTargetOrder`, `IssuePointOrder` | false | nothing |
| `cannibalize` (a hurt Ghoul) | `IssueImmediateOrder` | false | nothing |
| Rod of Necromancy (`rnec`) | `UnitUseItem` | false | nothing |
| `raisedeadon` | `IssueImmediateOrder` | true | autocast on; the corpse is raised by it |
| `animatedead` (Death Knight) | `IssueImmediateOrder` | true | cast |
| `replenishlife`, `replenishmana` (Obsidian Statue) | `IssueImmediateOrder` | true | cast as a channel |
| `heal`, `innerfire`, `autodispel` | `IssueImmediateOrder` (no target) | false | nothing (see below) |
| `slow` | `IssueImmediateOrder` (no target) | true | nothing: no spell event, order stays 0 |
| `replenishlife` | `IssueTargetOrder` | false | nothing |

The command card's button (`ForceUIKey`) and autocast raise the same corpses.

**The engine.** The registry rows of Raise Dead (`Arai`, `ACrd`), Carrion Beetles (`AUcb`) and Cannibalize
(`Acan`, `ACcn`) carry `AB_NO_SCRIPT_ORDER`, as does Spirit of Vengeance (`Avng`), which 1.29.2 refuses in every form
(`tools/parity/probes/spell-order-targets.j`, #3065). The Acolyte refuses the `sacrifice` its profile names and takes
`requestsacrifice` ([Undead Sacrifice](sacrifice.md)). `unit_script_order_refused` (`m_unit.c`) refuses an order that
resolves to such a spell and is its cast order (`S_AbilityOrder`), so its autocast on and off orders stay other
orders. It runs in `G_IssueImmediateOrderById`, `G_IssueTargetOrderById` and `G_IssuePointOrderById`, which only
the order natives (and the group natives through them) call; the command card (`S_AbilityCommand`), autocast and the
SC2API agent (`unit_issueimmediateorder` directly) still cast. Before issue #656 a script cast all three as the
button does. Test: `games/warcraft-3/game/tests/t_raise_dead_order.c`.

The Rod of Necromancy's `AIrd` carries the flag too, and `G_OrderUseItem` (`g_item_order.c`), the path of
`UnitUseItem` and its point and target forms, refuses an item whose ability has it; the inventory click
(`G_UseItemSelected` from the `inventory` command) still raises. Before issue #710 a script used the rod as the click
does. Test: `games/warcraft-3/game/tests/t_rod_script_use.c`.

Their autocast on and off orders are not refused: `raisedeadon` from a script returned true in 1.29.2 and turned
the autocast on, and does so here ([script orders](autocast.md#script-orders)); it was refused before issue #709.

### The corpse in the events

Measured in 1.29.2 with `tools/parity/probes/corpse-targets.j` and `spell-target-self.j`, case 46
([#3292](https://github.com/saschb2b/open-work-work/issues/3292)). CHANNEL, CAST and EFFECT of Raise Dead and
Cannibalize name the corpse the spell picked, with the point (0, 0). FINISH and ENDCAST name nobody, a stopped
Cannibalize's ENDCAST included. Ours named the caster in all five. A unit beside its corpse begins to eat after its order,
not inside it. `spell_cast_event` (`skills/s_spell.c`) names the corpse, and the four orders of `Arai` are bound in
`units/g_orders.c`.

Not matched: Carrion Beetles' events carry the corpse's point here and (0, 0) in 1.29.2, and a first try at a corpse it
cannot raise ends there with FINISH and ENDCAST naming nobody, here with an ENDCAST naming it.

### A target spell ordered without a target

`slow` is not special. Probes `aq.j`, `ims5.j` and `ims6.j` (run through `tools/oww.py retail`) gave every
unit-target or point-target spell `IssueImmediateOrder` with no target:

| Case | Returned | Then |
|---|---|---|
| The spell can be cast now: `slow`, `polymorph`, `invisibility`, `heal`, `innerfire`, `dispel`, `curse`, `faeriefire`, `bloodlust`, `lightningshield`, `purge`, `cripple`, `unholyfrenzy` | true | nothing cast, no mana spent; the unit stops (a walking Sorceress stood, `GetUnitCurrentOrder` 0) |
| The unit already carries out that order (a Priest healing by autocast given `heal`) | true | its order goes on |
| Before the spell's research (`innerfire`, `polymorph`, `invisibility`, `bloodlust`, `lightningshield`, the Dryad's `autodispel`) | false | nothing |
| On cooldown (a Priest 0.4 s after her autocast Heal) | false | nothing |
| At 0 mana (`slow`) | false | nothing |

So the false of `heal`, `innerfire` and `autodispel` in the first probe came from Heal's cooldown after an autocast
and from research not done. The issued-order event fires before the unit stops (`spell-order-forms.j`, #3065).

`unit_issueimmediateorder` (`m_unit.c`) hands a spell whose target type is not `SPELL_TARGET_NONE` to
`G_TakeBareSpellOrder` (`units/bare_order.c`): `G_UnitAbilityResearchAvailable` and `S_SpellCanActivate` (alive, not stunned or
silenced, off cooldown, paid for) decide the answer. A taken order fires its event, clears the queue and stops the unit
as `stop` does, without the event of `stop`, unless the unit's current order is that one. The stopped unit then
attacks nobody by itself ([orders without a target](bare-orders.md)). Before issue #711 every such order returned
false. Test: `games/warcraft-3/game/tests/t_targetless_spell_order.c`.

## The engine

`raise_dead_search_range` (`s_undead_abilities.c`) returns `data.UnitWeapons->acquisitionRange`, and
`raise_dead_corpse` subtracts both collisions from the distance. The cast's validation, its execute and the
autocast scan share them. Before issue #600 the edge was `runtime.acquisition_range` (which
`SetUnitAcquireRange` writes) measured centre to centre. Tests: `games/warcraft-3/game/tests/t_raise_dead_search.c`.
