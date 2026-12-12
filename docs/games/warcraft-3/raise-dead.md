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
`IssueImmediateOrder(u, "raisedead")` returned false in every probe, even with a corpse at 300, so a trigger
cannot cast it by hand; Open Work Work does not model that refusal
([#656](https://github.com/saschb2b/open-work-work/issues/656)).

## The engine

`raise_dead_search_range` (`s_undead_abilities.c`) returns `data.UnitWeapons->acquisitionRange`, and
`raise_dead_corpse` subtracts both collisions from the distance. The cast's validation, its execute and the
autocast scan share them. Before issue #600 the edge was `runtime.acquisition_range` (which
`SetUnitAcquireRange` writes) measured centre to centre. Tests: `games/warcraft-3/game/tests/t_raise_dead_search.c`.
