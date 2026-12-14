# Taunt

Mountain Giant `Atau` and creep `ANta` (`CAbilityTaunt`): a no-target cast that turns enemies onto the caster. Stock
data (`ability_audit -raw Atau`): `targs` `air,ground,enemy,vuln,invu`, Area 450, DataA 10, Cool 15, Cast 0; no BuffID.

## What it does

`AbilityTaunt` in `games/warcraft-3/game/skills/s_status_spells.c`:

- **The picks.** Enemies within Area of the caster's centre that pass `S_SpellAllowsAreaTarget` and can attack it
  (`S_AttackCanTarget`), closest first and at most ten, whatever DataA says (`TAUNT_MAX_TARGETS`). Spell immunity
  alone does not exclude a unit.
- **What they get.** Each gets a real Attack order on the caster (`unit_issuetargetorder`). It fires the issued
  target order event inside the cast, and a script then reads `GetUnitCurrentOrder` 851983, as in 1.29.2 (#1754).
  Before, Taunt only gave the caster to them as an acquired target: no order, no event, and a script read 0.
- **What it leaves alone.** A unit that is channelling or repairing keeps its work, because an Attack order would
  cancel it.
- **No lasting lock.** Any later order replaces the attack.

## Measured in 1.29.2

`tools/parity/probes/taunt-reach.j` puts five Giants on (4)LostTemple, each among eight idle enemies, has every Giant
taunt at 0.5 s, and logs the issued orders.

- Every taunted enemy fires `EVENT_UNIT_ISSUED_TARGET_ORDER` with 851983 and the Giant as target, during the
  Giant's `IssueImmediateOrder` (Cast 0).
- **Known gap (#2213):** retail's picks are not "within Area". Footmen at 485–519 were taunted, and some enemies inside
  450 were skipped (mostly ones player 0 could not see).
- **Not a Taunt question (#1740):** in the same scene, some Giants with acquisition range 0 walked toward the nearest
  enemy in the first half second.

Tests: `wc3_taunt_order.*` (through the order), `wc3_spell.mountain_giant_taunt_*` (direct cast, channel and repair).
