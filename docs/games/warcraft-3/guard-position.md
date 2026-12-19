# Warcraft III guard position and Stop return

## Implemented contract

1.29.2 does more: every unit of a player goes back after a fight it took on itself, stopped before or not, and stands
48 short of its place (`teleport-guard.j`,
[#3014](https://github.com/saschb2b/open-work-work/issues/3014)). Ours remembers a place on Stop only:

Open Work Work distinguishes the player's Stop guard point from Hold Position.

- Stop captures the unit's current world position as its guard position.
- Ordinary idle acquisition after Stop is a temporary guard-combat detour. The unit may chase and fight normally.
- When that automatic combat ends, and no explicit Shift-queued order is waiting, the unit returns to the remembered guard position through the ordinary point-Move path.
- Arrival uses the existing Move completion/tolerance rules; guard return does not introduce another pathfinder or magic arrival radius.
- After the return Move completes, the unit resumes ordinary stopped/idle behavior and can acquire again.
- A newer explicit behavior order clears the old player Stop guard point, including Move, Attack, Smart, and Harvest. It therefore cannot reassert after the newer order later completes.
- A queued player order outranks guard return. Combat completion advances the FIFO instead of starting the internal return.
- A second Stop captures the unit's then-current position as the new guard point.
- `SetUnitPosition` and `SetUnitPositionLoc` stop the unit too, and its guard point is the place it was set to
  ([pathfinding](pathfinding.md)).
- Hold Position is separate: it suppresses automatic translation and does not use a return-to-anchor journey.

Guard return is internal default AI behavior rather than a player FIFO entry. This keeps the priority order:

```text
current explicit order
    > queued explicit orders
    > automatic combat detour
    > Stop guard return
    > ordinary idle acquisition
```

## State ownership

The authoritative state lives on the unit movement state:

```text
guard_position
guard_position
guard_state: NONE, IDLE, COMBAT, or RETURNING
```

`guard_state` is `NONE` without an anchor, `IDLE` while a stopped unit may acquire normally, `COMBAT` during an automatic combat detour, and `RETURNING` while the internal return Move is active. Explicit Attack and persistent parent behaviors such as Patrol, Attack-Move, and Follow keep their existing completion/resume rules and do not use Stop guard return.

The Move path changes `RETURNING` back to `IDLE` on arrival or its normal near-goal settle edge, then installs the ordinary stand state. While that Move is active, normal idle acquisition is not running.

## Explicit-order replacement

The player Stop guard point is deliberately conservative: an explicit point/target replacement clears it instead of assuming every Move destination automatically becomes a new retail guard point. Pressing Stop at the desired location establishes a new point.

This prevents an old Stop location from unexpectedly taking control after a later explicit Move or Attack completes.

## Call for help between a player's units

`Units\MiscGame.txt` has two call-for-help radii, both 600 in 1.29.2 (same value in the Reign of Chaos and Frozen
Throne copies), which `UI\WorldEditStrings.txt` labels:

| Key | Label | Read by |
|---|---|---|
| `CallForHelp` | Combat - Call For Help Range | `G_UnitCallForHelp` (`g_ai.c`) |
| `CreepCallForHelp` | Combat - Call For Help Range, Creeps | `G_CreepGuardCallForHelp` ([below](#neutral-hostile-camp-assistance-stage-b)) |

Both run from the damage path (`T_DamageInternal` in `skills/s_attack.c`), once per accepted positive hit, before
the death check, so a killing blow calls too. Both read the live `[Misc]` table, so a map's `war3mapMisc.txt`
changes the radius and 0 turns the call off.

`G_UnitCallForHelp(victim, attacker)`: when a unit of a non-neutral player (human or computer) is hit by an enemy,
every idle unit within `CallForHelp` of the victim that belongs to **the same player, or to an ally that answers its
help requests** (`call_for_help_answers`: `ALLIANCE_HELP_REQUEST` from the victim's owner to the ally and
`ALLIANCE_HELP_RESPONSE` from the ally to the victim's owner, which `SetPlayerAllianceStateBJ`'s allied states and
the melee alliances set) gets the attack its own idle scan (`ai_stand`) would give it: `A_AUTO_COMBAT_START`, then
`order_attack`. A unit that stands under a Stop guard point
therefore fights as a guard detour and walks back afterwards, exactly as after an ordinary acquisition; a unit
without a Stop point stays where the fight ends, also as after an ordinary acquisition.

Who answers:

- **Idle only**: the unit's current move thinks with `ai_stand`. Hold Position (its own stand move), a running or
  Shift-queued order, a unit already attacking, a Stop guard return in progress and a worker that is gathering,
  returning resources or building all have another move and are never overridden.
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

The call is one fan-out per hit and never recursive: a helper is not a victim, so the radius is measured from the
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
leash remains independent of the player Stop anchor.

## Neutral Hostile camp assistance (Stage B)

After a surviving Neutral Hostile takes positive attack damage, the game broadcasts
a **single, non-recursive** help event to idle, eligible, attack-capable Neutral
Hostile neighbors. The radius is read from `[Misc] CreepCallForHelp` (600
world units fallback). To avoid pulling neighboring camps through moving units,
responders must be within radius both by their fixed Stage A guard anchors and
by current world position. Responders validate hostility and legal attack targets,
respect queued orders, and use the existing attack/order and Stage A leash paths.
Natural `ACsp` sleepers wake through `G_UnitWakeUp`; magical Sleep is not cleared.
A creep hit while walking home inside `MaxGuardDistance` turns on its attacker and calls its camp like an idle one
([When a returning creep is hit](neutral-creep-guard.md#when-a-returning-creep-is-hit)).

**Compatibility limits:** This bounded proximity policy is not proof of retail
camp identity: the true `CreepCampPathingCellDistance` connectivity, map-authored
groups, multiple indirect alert triggers, attacking a sleeping creep without
positive damage, and nighttime re-sleep scheduling remain future verification
work. The guard natives are implemented in the separate Neutral Hostile
subsystem, with documented retail-compatibility limits. No per-tick
world scan is added: only a confirmed surviving positive-damage event broadcasts.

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
