# Devour (`Adev`, `ACdv`)

## Contract and data

`Adev` (Kodo Beast) and `ACdv` (creep Devour, including Dragon Turtle) resolve
through the same `CAbilityDevour` in `skills/s_devour.c`. They must **not**
share Cannibalize (`Acan`); Cannibalize searches for corpses and heals the
caster, whereas Devour swallows a living unit and continues hurting it while
the caster can move and attack.

The requested alias is retained in the normal unit-target spell pipeline:

| Field | Meaning |
|---|---|
| `DataA` (`Dev1`) | Maximum level of a unit that may be swallowed, whoever owns it, unless its race is human, orc, undead or nightelf: a level 6 Mountain Giant is taken, level 6 creeps, naga and demons are not (`devour-levels.j`, #3065) |
| Caster's `Advc` `DataB` (`Dev2`) | HP per second drained from the swallowed victim (stock 5); see below |
| `Rng` | Cast range, [from edge to edge](spell-cast-phases.md#how-far-a-spell-reaches) as every unit spell's: a Kodo swallows a Footman whose centre is 74 past the 100 (#3176) |
| `Cost`, `Cool` | Shared mana/cooldown handling |
| `targs` | Target-mask handling, combined with Devour-specific ground/non-Hero/organic/enemy checks |

**The drain is not Devour's own data.** `Adev` and `ACdv` author only `Dev1`
(the metadata lists `Dev2` for `Advc` alone). 1.29.2 digests by the `DataB`
of the caster's Devour Cargo, `Advc` or any alias whose `code` is `Advc`,
which every stock devourer carries (`okod`, `nckb`, `nadr`, `nahy`, `nbwm`,
`nbzd`, `ngrd`, `nhyc`, `nrwm`, `nsll`, `nstw`, `ntrd`). Measured with
`tools/parity/probes/devour-digest.j` (#1753): a stock Kodo takes a Ghoul
340, 330, 320 (5/s); `Adev` `Dev1` set to 2 refuses a level-3 Ogre but still
drains 5/s; `Advc` `Dev2` set to 2 drains 2/s. `devour_drain` reads it once
at the swallow into the thinker's `wait`. A caster without `Advc` is refused
(`spell-order-targets.j`, #3065), and so is one that also has a transport's or a
burrow's hold (`S_CargoHoldAlias`, #3181). Before the fix the drain
was read from `Adev`'s absent `DataB`, so a stock Kodo never hurt its meal.

Unlike a normal magic spell, Devour is physical and does not trigger Spell
Shield or rely on spell-immunity rejection. A second Devour is not allowed
while the caster already contains a living victim. Units that themselves have
`Adev` or `ACdv` are not eligible.

## Lifetime and ownership

1. Cast validation uses the normal ability `A_VALIDATE` and `A_EXECUTE` path.
   The caster/victim and requested ability alias are captured in a dedicated
   `S_SpellIdentityThinker` (`devour_think`), including both edict generations.
2. The victim retains its entity identity, player, life and mana, but is
   paused, hidden, nonselectable and removed from world interaction. Attacks
   and ordinary spell damage cannot hit it; movement, status update and other
   simulation on it are suspended during digestion. Life regeneration is not:
   `G_RunEntity` still runs `G_RunHealthRegen` on it, so a 1.29.2 Footman
   (uhpr 0.25) nets 4.75/s against the drain of 5 and a Ghoul (Blight regen
   only) exactly 5 (#1753).
3. The thinker ticks at the swallow and then at **1-second** intervals (1.29.2:
   a Ghoul is at 330 two seconds after the order) and deducts `Advc`'s `Dev2` directly
   from life, without physical attack armor or retaliation. Each second raises the
   victim's `EVENT_UNIT_DAMAGED` with the amount and the devourer as its source, after the
   0 of the swallow (`buff-splash.j`, #3181); a trigger may heal, remove or free the victim there.
   Caster movement, combat, and ordinary orders do not cancel an ongoing digestion.
4. On lethal digestion, normal unit death processing attributes the kill to
   the caster. The swallowed model stays hidden and has no raisable corpse.
5. On caster death (`unit_die`) or direct removal (`G_FreeEdict`), the still-
   living victim is released near the caster using the shared unstuck search,
   made visible/selectable, and unpaused at its **remaining** life.
6. Victim death/removal through another path retires the thinker without
   ejecting a living copy. Every cleanup is incarnation-checked, so an entity
   slot reused after a save or removal cannot become a new target.

The owner flag `AI_DEVOURING` and target flag `AI_DEVOURED` live in the
persisted `aiflags` word. The thinker stores damage rate in `wait`, next tick
in `freetime`, and its owner/target identity in the `channel_t` component.
`g_save.c` save version **123** rosters `devour_think` in the F_CFUNCTION
table, so the thinker is restorable in a mid-digestion save. No singleton or
external pointer map is used.

The existing **Cargo Hold** system is intentionally independent: Dragon
Turtle Devour is not an allied Load order or Meat Wagon corpse cargo.
`Advc` (Devour Cargo) supplies only the digestion rate here; its own
capacity/eligibility behavior is not covered by this implementation.

## Regression checks

Automated `wc3_devour.*` fixtures exercise the real ability dispatch and
scheduler entry point, ordinary unit-target casting, a mid-digestion save/load
round-trip, different `Dev1` values, the drain from `Advc` and a custom
`Advc` alias, its damage events and the refused cargo hold (`wc3_devour_digest.*`), outside-damage blocking,
ejection after caster death/removal, final digestion, and forced victim
removal. To run them on a developer build:

```sh
make test-wc3-engine WC3_PATTERN='wc3_devour.*'
make test
```

Manual retail comparison should check Dragon Turtle animation/cast timing,
exact swallowed-unit location on release at obstacles or bridges, spell/buff
presentation (`Bdig`), simultaneous script damage, and Kodo/creep AI cast
frequency. Morphing the caster during digestion (which retail may treat as
instant consumption) and extended `Advc` behavior remain separate follow-ups.
