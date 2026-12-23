# Guard position: the way back after a fight

An idle unit that takes a fight on by itself goes back to where it stood once the fight is over. That holds for every
player's units in 1.29.2, a user's and a computer's, whether they were stopped, moved, attack-moved or set there
before ([#3014](https://github.com/saschb2b/open-work-work/issues/3014),
[#3013](https://github.com/saschb2b/open-work-work/issues/3013)). Ours did so only after a Stop, and to the exact spot.

## Measured in 1292

On (4)Lost Temple with paused enemies and a script that kills or removes them: `guard-place.j`, `guard-home.j`,
`guard-home-far.j`, `guard-next-target.j` and `teleport-guard.j` in `tools/parity/probes/`.

| Question | Footman (the Knight and the Abomination alike) |
|---|---|
| When | its target dies, is killed by it or is removed, on the way there or beside it; a swing's backswing ends first |
| Where to | where it stood when the fight began. A `stop` before that changes nothing |
| How far | it stands 48 short of that place (41 to 49 seen) |
| From how near | 80 away it stayed, 88 away it went |
| Order | none: no order event, `GetUnitCurrentOrder` reads 0 all the way |
| The next fight | begins at the new spot, so two fights take it 97 from the first place |
| An enemy in range on the way back | attacked; the first place stays, the unit ended 43 from it |
| Another enemy in range as the target dies | attacked at once, after the [reaction delay](attack-reaction-delay.md): six Footmen on the way set off again 0.15 to 0.25 s later, none took a step towards home. The first place stays for both |
| Moved by `SetUnitY` without a fight, up to 900 | stays there |

Not settled: in one run of `teleport-guard.j` a Footman displaced by 500 got a `move` (851986) home 4.7 s after its
fight. Displacements of 420 to 600 did not repeat it.

## In the engine

`skills/s_stop.c` owns the place in the unit's orders: `guard_position` and `guard_state`.

| `guard_state` | Meaning | Next |
|---|---|---|
| `GUARD_NONE` | no fight of its own | `A_AUTO_COMBAT_START` on a unit under `ai_stand` records where it stands |
| `GUARD_COMBAT` | fighting | `A_AUTO_COMBAT_END`: the unit stands, `G_UnitAcquire` looks for the next enemy, `G_GuardReturn` starts the way back when there is none |
| `GUARD_RETURNING` | walking back by an ordinary `order_move` without an order | a new fight goes back to `GUARD_COMBAT` with the same place; arriving or settling before a blocked end clears it |

- The walk's goal is a waypoint 48 short of the place (`GUARD_STOP_SHORT`). A way of 81 or less is not walked
  (`GUARD_RETURN_RADIUS`, the limit a computer's unit has [after Sleep](player-ai-unit-homing.md#when-an-order-ends)).
- `ai_move_walk` lets a returning unit scan for enemies at its usual phase (`G_GuardReturnScan`), and it answers a hit
  like an idle one (`attack_at_job`). A Shift order starts at once, as the walk is no order (`G_UnitHasActiveOrder`).
- A fight that ends without `attack_finish_after_combat`, by an autocast for one, is noticed at the next idle scan.
  `BlzUnitInterruptAttack` leaves the unit standing until then, too.
- Every accepted order clears the place, Stop, Hold Position and the stop of `SetUnitPosition` included. So do loading
  into a transport and a teleport by a spell (`S_SpellCommitRelocation`). Nothing measured the last two: walking back
  over the map would undo them.
- A queued order, an attack-move, a patrol and a follow come before the way back.
- A target it [cannot walk to](attack-target-lost.md#a-target-nobody-can-walk-to) sends it to and fro: it starts home
  and takes the target up again at its next scan, as in 1.29.2.

Left out: a creep with its own [camp guard](neutral-creep-guard.md), units of the neutral players, a computer with a
running AI script, whose captains gather their units (not measured), and immobile units. A computer's unit without a
script [goes back from an ordered attack](attack-target-lost.md) with orders.

Saves hold both fields since version 59. 1 was `GUARD_IDLE`, the place of a Stop; a save that still has it loads as a
unit without a place.

Tests: `t_idle_return.c`, `t_order_lifecycle.c`, `t_player_call_for_help.c`, `t_teleport_orders.c`, and the save round
trips in `t_game.c`.

## Call for help between a player's units

`Units\MiscGame.txt` has two call-for-help radii, both 600 in 1.29.2 (same value in the Reign of Chaos and Frozen
Throne copies), which `UI\WorldEditStrings.txt` labels:

| Key | Label | Read by |
|---|---|---|
| `CallForHelp` | Combat - Call For Help Range | `G_UnitCallForHelp` (`g_ai.c`) |
| `CreepCallForHelp` | Combat - Call For Help Range, Creeps | `G_CreepGuardCallForHelp` ([below](#neutral-hostile-camp-assistance-stage-b)) |

Both run from the damage path (`attack_hit_reacts` in `skills/s_attack.c`), and a killing blow calls too. Both read
the live `[Misc]` table, so a map's `war3mapMisc.txt` changes the radius and 0 turns the call off.

The creeps are called at every hit. A player's unit calls once in 3 s however often it is hit, and one of a computer
whose script runs once in 0.5 s (`G_UnitCallsForHelp`, 0x67e330 in 1.29.2's `Warcraft III.exe`). A Farm that was hit once
a second called at 3.5 s and again at 6.9 s (`ally-defend.j`). The same call reaches the
[captains of a computer](player-ai-home-army.md#the-towns-attacker), whose town or ally it is.

`G_UnitCallForHelp(victim, attacker)`: when a unit of a non-neutral player (human or computer) calls,
every idle unit within `CallForHelp` of it that belongs to **the same player, or to an ally that answers its
help requests** (`G_PlayerAnswersCall`: `ALLIANCE_HELP_REQUEST` from the victim's owner to the ally and
`ALLIANCE_HELP_RESPONSE` from the ally to the victim's owner, which `SetPlayerAllianceStateBJ`'s allied states and
the melee alliances set) gets the attack its own idle scan (`ai_stand`) would give it: `A_AUTO_COMBAT_START`, then
`order_attack`. It walks back afterwards like after a fight it found itself.

Who answers:

- **Idle only**: the unit's current move thinks with `ai_stand`. Hold Position (its own stand move), a running or
  Shift-queued order, a unit already attacking, one on its way back and a worker that is gathering,
  returning resources or building all have another move and are never overridden.
- **Not a computer's attack group for one of its own**: its captain decides
  ([its orders](player-ai-captain-fight.md#its-orders)).
- **Able to attack by itself**: an enabled weapon (`unit_has_attack`, so the `renw` weapon mask and transports
  count), not `AI_IMMOBILE` (a tower acquires what is in its range by itself), not a worker (classified
  `UNIT_TYPE_PEON`, the Peasant's UnitBalance `type`, or given it by `UnitAddType`), and no ability vetoing with
  `A_NO_ACQUIRE`, `A_NO_RETALIATE` or `A_NO_SELF_ACQUIRE` (Shadowmeld, Wander, Wind Walk). A wind-walking
  Blademaster left two Footmen of his own fighting a creep 250 from him alone for 8 s in 1.29.2
  (`build/retail/windwalk3.j`, issue #1378); the engine used to send him in. The helper's acquisition range does not limit it: a
  range of 0 keeps a unit from acquiring by itself, not from answering. (A script cannot set one: 1.29.2 refuses a
  `SetUnitAcquireRange` of 50 or less, see [neutral creep guard](neutral-creep-guard.md), so the measured row below
  is a Footman that kept its 500.)
- **The attacker is a target its idle scan would take**: `filter_sight`, the same filter `G_FindNearestEnemy` uses:
  an enemy of the unit's player, visible to it, not invulnerable, and legal for its weapons
  (`S_AttackCanAutoAcquire`: target flags, the Magic-attack and spell-immunity rule of
  [attack damage](attack-damage.md)).
- **Its player sees the attacker**: he does not stand in the fog (`G_FowPlayerCanHoverEntity`, 0x67fb80 in 1.29.2). Three
  Footmen let one strike the hall beside them out of the fog four times, and went for him when others had come in sight of
  him (`ai-home-army.j`, scene 17). The engine sent them at the first hit. A shot shows its shooter before it lands
  (`S_RevealShot`), so units answer it.

The call is one fan-out and never recursive: a helper is not a victim, so the radius is measured from the
unit that was hit only. The scan is one pass over the edicts whose first tests are the owner and the idle move, so
a hit on a unit in the middle of a battle (everyone already fighting) costs two comparisons per edict.

**Measured in 1.29.2** (2026-12-13), with the method of [pathing footprint](pathing-footprint.md#measured-in-1292):
a scripted flat map (five players: the user, a computer player and three empty slots) had a Rifleman of player 2,
ordered onto a held Footman of player 0 from 480 south, shoot it while each candidate stood idle 400 and 700 from
the victim on the far side, 800 to 1200 from the Rifleman and beyond its acquisition range; `GetUnitCurrentOrder`,
position and facing were logged every 0.1 s. Every unit that answered started towards the Rifleman within 0.1 s of
the first hit; no unit at 700 moved.

| Candidate at 400 | Answered |
|---|---|
| Footman of player 0 | yes |
| Footman of player 0 with `SetUnitAcquireRange(u, 0)` | yes |
| Idle Peasant of player 0 | no |
| Peasant of player 0 gathering gold | no, kept `harvest`/`resumeharvesting` |
| Footman of the computer ally, `bj_ALLIANCE_ALLIED_VISION` both ways (help request and response set) | yes |
| The same with `bj_ALLIANCE_ALLIED_ADVUNITS` (shared control) from the ally | yes |
| The same ally set to `bj_ALLIANCE_NEUTRAL_VISION` (passive and vision, no help flags) | no; it set off once the allied state came back while the Rifleman still fired |
| Footman of an empty-slot ally, `bj_ALLIANCE_ALLIED_VISION` | yes |

The measurement set both help flags or neither; that one without the other calls no ally is the reading of their
names (`common.j`: the victim's owner requests, the ally responds), not measured. That a worker is a unit
classified `UNIT_TYPE_PEON`, rather than one with Harvest, is the classification `UnitAddType(u, UNIT_TYPE_PEON)`
maps use to keep a unit from attacking by itself. Regression coverage:
`games/warcraft-3/game/tests/t_player_call_for_help.c` and `t_ally_call_for_help.c`.

## Retail guard-system follow-up

Warcraft also exposes a broader AI/creep guard-position system and neutral-creep
leash constants. The integrated implementation is described in
[neutral-creep-guard.md](neutral-creep-guard.md). `SetUnitCreepGuard`,
`RemoveGuardPosition`, and `RecycleGuardPosition` are implemented, but the
computer-AI guard-post natives currently support the existing bot roster rather
than full retail preplaced-guard replacement semantics. The Neutral Hostile
leash remains independent of a player unit's place.

## Neutral Hostile camp assistance (Stage B)

A hit on a Neutral Hostile calls its whole camp and the creeps beside it, and so does an enemy one of them takes on
by itself. Which creeps make a camp and who answers is in
[Camp assistance](neutral-creep-guard.md#camp-assistance-and-target-eligibility). Responders validate hostility and
legal attack targets, respect queued orders, and use the existing attack/order and Stage A leash paths.
Natural `ACsp` sleepers wake through `G_UnitWakeUp`; magical Sleep is not cleared.
A creep hit while walking home inside `MaxGuardDistance` turns on its attacker and calls its camp like an idle one
([When a returning creep is hit](neutral-creep-guard.md#when-a-returning-creep-is-hit)).

**Compatibility limits:** attacking a sleeping creep without positive damage and nighttime re-sleep scheduling
remain future verification work. The guard natives are implemented in the separate Neutral Hostile subsystem, with
documented retail-compatibility limits. No per-tick world scan is added: only a sighting or a hit calls.

### Stage C: retail creep acquisition special cases (2026-10-10)

- Autonomous Neutral Hostile guard scans omit airborne flyovers and finished buildings; explicit attacks, retaliation and provoked construction attacks still use the normal legal-target checks. A ground-bound flyer is not filtered by the flyover exception.
- Level 7+ guard scans rank wounded Heroes first, then wounded units or Heroes, then other eligible targets, using distance as a tie-breaker. This is a documented approximation of retail preference, **not** a verified exact retail scoring algorithm.
- Real building construction start invokes a one-shot guard-anchor-bounded notification using the map-overridable `BuildingPlacementNotifyRadius` Misc key (600 fallback). The notification does not occur for previews, progress ticks or pre-existing buildings.
- A completed sale at a neutral building notifies the guards within that kind of sale's `[Misc]` range of the shop (`UnitSaleAggroRange` 600, `ItemSaleAggroRange` 0, `AbilSaleAggroRange` 0 in 1.29.2), and they attack the buyer: hiring a unit provokes a camp, buying an item does not. `NeutralUseNotifyRadius` (900) stays unread, since nothing in the data says what uses it. See [Neutral building sales](neutral-creep-guard.md#neutral-building-sales). Do not convert proximity or purchase UI clicks into blanket creep aggression.
- Test manually with flying scout, Ensnare/Web grounded flyer, nearby completed building versus newly started construction, low-level and level-7 mixed targets, and campaign script-ordered creeps. No automatic compilation or runtime validation has been performed.

### Guard lifecycle audit corrections (Stage E follow-up)

- A positive post-mitigation hit, including a killing blow, sends one camp assistance notification before death teardown. The victim still receives damage/retaliation callbacks only when surviving.
- A return Move that terminates away from its anchor remains in return policy. After a one-second simulation-time backoff the creep retries, at most three times; exhaustion ends the attempt without teleporting. Scripted orders clear recovery state. Immobilization does not cause a busy retry loop.
- `creep_guard_return_retries` and `creep_guard_retry_at_ms` persist through save/load. The integrated lifecycle phase uses save format version 88, rejecting earlier layouts according to repository policy.
- Non-finite, negative or float-overflowing Misc values use the documented defaults; the hard leash is never shorter than the soft leash.
- The integrated subsystem includes a real return-Move save round-trip and scheduler regression; pathfinder callback and retail parity checks remain follow-up work. See [neutral-creep-guard.md](neutral-creep-guard.md).
