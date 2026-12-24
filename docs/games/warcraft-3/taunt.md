# Taunt

Mountain Giant `Atau` and creep `ANta` (`CAbilityTaunt`): a no-target cast that turns enemies onto the caster. Stock
data (`ability_audit -raw Atau`): `targs` `air,ground,enemy,vuln,invu`, Area 450, DataA 10, Cool 15, Cast 0; no BuffID.

## What it does

`AbilityTaunt` in `games/warcraft-3/game/skills/s_status_spells.c`:

- **The picks.** Enemies whose distance from the caster is at most Area plus the caster's and their own collision,
  that the caster's player sees (`S_SpellCasterSees`: not hidden, not in its fog; neutral casters see every unit),
  that pass `S_SpellAllowsAreaTarget` and can attack it (`S_AttackCanTarget`). Closest first, at most ten, whatever
  DataA says (`TAUNT_MAX_TARGETS`). Spell immunity alone does not exclude a unit.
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
- **Reach and sight (#2213).** `tools/parity/probes/taunt-reach-2.j` holds every unit on its exact spot (pathing
  off, `SetUnitX/Y`, `holdposition`; in `taunt-reach.j` units moved before the taunt). A Giant (collision 48, Area
  450) turned Footmen (31) at 520 but not 530, and Archers and Knights (32) at 530 but not 540: Area plus both
  collisions, not `S_SpellInArea`'s Area plus the target's. Footmen in player 0's fog at 0.5 s (490, 500, 520) and
  permanently invisible ones at 430 were left out; of twelve Footmen at 200–420 the closest ten were taunted. A
  Footman given `Atau` taunted no one, in either game.
- **Archers firing from fog (#2317).** The three Archers north of the scene-2 Giant at (1600,−2400)
  give away their positions when they shoot. At 3 s all eight Archers are visible in both games.
  The three at 480, 490 and 500 now receive the Giant's Attack order too. See
  [sight from a shot](fog-and-cinematics.md#sight-from-a-shot).
- A taunted unit waits a random part of 0.25 s before it walks, as after any Attack order. 0.1 s after the cast some are
  about 20 closer in 1.29.2, and a script reads all of them at their starting point here, where it sees a unit as the tick
  before left it ([reaction delay](attack-reaction-delay.md#taking-an-enemy-on), #2319).
- **Not a Taunt question (#1740):** in the same scene, some Giants with acquisition range 0 walked toward the nearest
  enemy in the first half second.

Tests: `wc3_taunt_order.*` (through the order), `wc3_taunt_reach.*` (both collisions, unseen enemies),
`wc3_spell.mountain_giant_taunt_*` (direct cast, channel and repair).
