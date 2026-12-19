# Mass Teleport cancellation and recast cleanup

Mass Teleport uses a target-channel thinker, holding a snapshot of the caster
and destination incarnations plus the cast serial. Cancelling the channel
cleans up owned area effects and releases destination pause, but the retired
thinker may receive one more scheduled tick before `S_SpellEndChannel` frees it.

The cleanup path must not clear `UNIT_FLAG_PAUSED` on the target when a different live Mass
Teleport thinker already owns the same destination. This includes a recast on
the same building, and a reused caster with a different serial. Previous
pre-existing pause is preserved through the thinker's `wait` snapshot.

Regression coverage is in `mass_teleport_old_thinker_preserves_recast_destination_pause`
and `games/warcraft-3/game/tests/t_teleport_targeting.c`.
The test deliberately simulates a second channel identity after cancellation
so cooldown policy does not obscure stale-cleanup behavior.

## Teleport targeting and items measured in 1.29.2

Measured in retail Warcraft III 1.29.2 (issue #2779) using custom-object probe maps
packed with `maptool -newmap`, `-objects`, and `-script` plus an interactive `--clicks`
1024x768 fullscreen probe under `tools/oww.py retail`:

- **Scroll of Town Portal (`stwp` / `AItp`)**:
  - Accepts both direct unit targets and ground or minimap clicks (`SPELL_TARGET_UNIT_OR_POINT`),
    with no cursor AoE targeting circle (`Area1=1100` is the caster departure pickup radius).
  - Ground and minimap clicks snap to the nearest valid destination within **1000.0 world units**
    (center-to-point distance) of the clicked point, not the caster. Clicks farther than 1000 units
    from every valid Town Hall fail. Double-clicking the inventory slot does not self-cast.
  - Direct clicks on an invalid unit (non-TownHall structure, or a Town Hall stripped by
    `UnitRemoveType(..., UNIT_TYPE_TOWNHALL)`) are rejected without snapping.
  - Destination validity requires BOTH `UNIT_TYPE_TOWNHALL` (`UnitBalance.type` / ROC
    `UnitData.type`, including custom `w3u` `utyp=townhall` such as Footman Frenzy's Barracks,
    plus `UnitAddType` / `UnitRemoveType`) AND authored `targs` (so a custom `w3a` `AItp` with
    `targs=ground,vuln,invu,player` accepts a ground unit only when it also has `UNIT_TYPE_TOWNHALL`).
  - Under-construction Town Halls are rejected. Completed allied Town Halls are accepted.
  - The caster is invulnerable for `Cast1` (5s) and cannot interrupt the channel with `stop` or
    `move`; nearby payload units are not invulnerable; the destination Town Hall is not paused.
  - Item charges are consumed on teleport completion, not channel start: if the destination Town
    Hall is destroyed mid-channel, the channel aborts without spending the charge.
- **Mass Teleport (`AHmt`) and Staff of Teleportation (`stel` / `AImt`)**:
  - Accept both unit targets and ground or minimap clicks (`SPELL_TARGET_UNIT_OR_POINT`),
    snapping points within **1000.0 world units** to the nearest visible valid non-self target.
  - Self-targeting `AHmt` skips the caster and snaps to the nearest other valid unit within 1000
    units. Direct clicks on enemy or flying units are rejected; flying (`TARG_AIR`) destinations
    are rejected even when a custom `w3a` alias sets `targs=air,vuln,invu,player`.
  - A creep or another neutral unit is no destination although `targs` names `neutral`: with no own
    unit near, 1.29.2 refuses a neutral Footman by order and at a point (`mass-teleport-aims.j`, #3065).
    #1710 had read the opposite from `hero-effects-human.j`, where an own unit stood near the creep.
  - Perishable `AImt` items also consume their charge only on completion (cancelled channels keep
    the charge).
- **Staff of Preservation (`spre` / `ANpr`) and Staff of Sanctuary (`ssan` / `ANsa`)**:
  - Unit-targeted only; reject self-targeting (`target == caster`), allied players' units under
    stock `targs1 = ground,air,vuln,invu,player,neutral`, and structures.
  - Select the owner's highest-tier completed `UNIT_TYPE_TOWNHALL` (including custom `utyp=townhall`
    buildings), breaking equal-tier ties by nearest distance to the target unit.
- **Dark Summoning (`dsum` / `AUds`)**:
  - Point-targeted (including minimap left-clicks via `CURSOR_INPUT_MINIMAP_POINT`).
  - Rejects empty areas with no eligible owned living units without starting cooldown.

## Siphon Mana and Life Drain channel pulses

The shared drain thinker resolves caster and target incarnations and checks the
channel serial before each scheduled pulse. Life Drain must revalidate the
channel and living target after applying its health-damage component: the damage
can kill the target or invoke cancellation through gameplay events. A cancelled
or fatal health pulse must not proceed to its mana-transfer component. The
regression tests cover pre-pulse stun and lethal Life Drain.

See [Siphon Mana and Life Drain channel pulses](drain-channel-pulses.md) for
excess-mana transfer, decay, and HUD serialization rules.
