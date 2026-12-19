# Warcraft III Trigger Event Dispatch And Response Context

Open Work Work routes Warcraft III gameplay events through `GAMEEVENT` in
`games/warcraft-3/game/script/g_events.c`. Map JASS registers `LPEVENT` handlers;
authoritative gameplay publishes an event only when the corresponding state
transition actually happens. Tutorial/campaign behavior must use this generic
bridge rather than map-specific checks.

## Player save/load game events

`TriggerRegisterGameEvent` registers `EVENT_GAME_SAVE` (`259`) and
`EVENT_GAME_LOADED` (`256`) using the normal bounded event registry. Other game
IDs remain unsupported and return null event handles. The global registrations
have no unit/player subject, respect disabled triggers, and survive a game
snapshot alongside the other registered events.

Normal ESC-menu Save Game / Quick Save and the server's `save` command issue
`EVENT_GAME_SAVE` **before** writing the full snapshot, allowing map handlers
such as the Rexxar zone-backup scripts to copy their existing zone files.
The session loader issues `EVENT_GAME_LOADED` **after** a successful named
full-game restore; this lets campaign scripts restore a saved slot's zone
backups. A scripted zone restore also dispatches this event after applying its
snapshot, with `MAP_RELOADED` temporarily set so campaign return handlers run
without the named-save directory-copy handler. These callbacks run event
conditions and queued actions through the existing JASS scheduler while the
save-name context is valid. The event is not issued after a failed restore.
The save is aborted if pre-save event execution reports a JASS runtime error or
the event queue cannot accept the event.

`GetSaveBasicFilename` returns the logical save basename (stripping a `.sav`
or `.w3z` suffix) during these callbacks, not an OS path. Outside the callback
it is empty. Actions that yield and run later do not retain this transient
filename; asynchronous save-handler completion is **not** supported yet.
JASS-initiated scripted zone saves and loads use deferred VM-safe/session
operations. The internal source save does not synthesize `EVENT_GAME_SAVE`;
the successful scripted restore dispatches `EVENT_GAME_LOADED` with
`MAP_RELOADED` as described above. See
[save/load](save-load.md).

## Event response payload

`GAMEEVENT` carries the response state that must survive until the JASS action
coroutine runs:

| Field | Meaning |
| --- | --- |
| `edict` | primary/triggering unit or widget |
| `source` | secondary unit/widget: attacker, order target, manipulated item, etc. |
| `value` | event-specific scalar such as an order ID or spell/research rawcode |
| `point` / `has_point` | accepted order or spell point when the event carries one |
| `responseTo` | exact targeted registration for region/range/game-state events |

`jass_calltriggerevent()` copies those fields into `JASSCONTEXT`; sleeping JASS
coroutines retain the same response context. The save/JASS snapshot serializers
persist the queue/context fields introduced by the event bridge.

## Retail event IDs

The retail `common.j` used by current campaign data assigns player sell events
to 272/273/274 and unit sell events to 289/290/291 (`SELL`, `CHANGE_OWNER`,
`SELL_ITEM`). The corresponding spell lifecycle events follow those values
through 279 and 296. Keep the `EVENTTYPE` values and the declarations in
`game/common.txt` aligned with those IDs: `ConvertPlayerUnitEvent` and
`ConvertUnitEvent` preserve the numeric value, so a stale producer enum can
silently publish an event that no retail JASS registration matches. The
OrcX01 armory regression in `t_items.c` exercises the player sell-item value.

`SetUnitOwner` dispatches the queued ownership change after applying the color choice and before the native
returns. The callback sees the new owner and reads the old one through `GetChangingUnitPrevOwner`. Assigning
the current owner queues no transfer. In the [#2020](https://github.com/saschb2b/open-work-work/issues/2020)
control, a direct transfer fired once. On Lost Temple, `SetPlayerUnitsOwner(Player(PLAYER_NEUTRAL_PASSIVE), 0)`
left both a preplaced unit and a newly created Footman with player 27 immediately and 0.5 seconds later.
Neither entered player 0's group or fired a change event.

`tools/parity/probes/owner-control.j` repeats the call on player 1's Footman and Barracks before and
after defeat and on a preplaced neutral unit. In two 1.29.2 runs the owners stayed 1, 1 and 27 through
the next half second. A direct transfer then put only the Footman in player 0's group and fired one
change event. The bulk native accepts its arguments and returns without changing ownership. No context
that produces a bulk transfer has been demonstrated.

## Explicit trigger execution

Event dispatch, on the frame's pass as from `G_RunEventsNow`, evaluates one
trigger's conditions and then starts its actions before the next trigger's turn
(see [The event pass](#the-event-pass)). A direct `TriggerExecute()` call also
starts each action and runs it immediately until it finishes or reaches its
first wait. A waiting action remains scheduled to resume after the caller
continues.
`ConditionalTriggerExecute()` therefore exposes action writes before the
action's first wait to its caller; if the action has no wait, all of its writes
are visible when the native returns.

Enabled state only gates registered events. `TriggerEvaluate()` evaluates the
trigger's conditions regardless of whether `DisableTrigger()` was called, and
`TriggerExecute()` runs its actions explicitly. The event/timer bridge checks
`trigger->disabled` before evaluating a registered callback. This matches
Blizzard.j's `QueuedTriggerAddBJ`: its `TriggerExecuteBJ` helper evaluates the
conditions and then explicitly executes the action, so maps can queue a trigger
that they created disabled. `ConditionalTriggerExecute()` also uses explicit
evaluation; a condition that needs to reject a disabled trigger can query
`IsTriggerEnabled()` itself.

UndeadX04 relies on this contract for the opening Base quest: the map disables
`Dragonhawks Die Q` during initialization, then queues it after gameplay starts.
Its dialogue action discovers the Base quest. Rejecting disabled triggers in
`TriggerEvaluate()` caused the Blizzard.j queue helper to discard that entry.
The regression `wc3_jass.disabled_triggers_allow_explicit_execution_but_ignore_events`
checks that explicit disabled-trigger execution succeeds while disabled timer
events remain suppressed and enabled timer events still fire.

Nested immediate actions must preserve the active parent coroutine. In
particular, if the parent calls `TriggerSleepAction()` after a nested
`TriggerExecute()`, it must still yield and resume at that point. `jass_resume()`
restores the enclosing coroutine, player/unit response context, and loop index
when the nested action returns.

This distinction fixed Orc03's zeppelin victory gate. Its `ForGroup` callback
executes a counter trigger for each zeppelin, then immediately checks the
counter. Queuing those `TriggerExecute()` actions made the check run too early,
so the victory trigger was skipped even when both zeppelins were home. The
regression is covered by
`wc3_jass_map.orc03_home_counter_actions_complete_before_victory_gate_check` and
`wc3_jass_map.nested_trigger_execute_preserves_parent_coroutine`.

## Selection

Interactive selection uses `G_SelectEntity()` / `G_DeselectEntity()` and emits
`EVENT_PLAYER_UNIT_SELECTED` / `DESELECTED` plus the unit-specific equivalent
on a membership transition, and `SELECTED` again for a clicked unit that was
already selected. The player-unit event carries the selecting player in
`gameEvent_t.player`: it fires a trigger registered for that player, whoever owns
the unit, and `GetTriggerPlayer()` returns that player (hero-pick maps select
heroes a neutral slot owns). See
[selection events](selection-and-control.md#jass-selection-events).

`SelectUnit` / `ClearSelection` are local-presentation natives. A synchronized
call applies to every **connected local client view**, not to unused map-player
slots. When JASS is executing under a local-player context, only that connected
client view is changed. Disconnected placeholder clients must never acquire
selection bits or generate selection events.

## Attacked events

An attack event is emitted when an actual unit attack swing starts, not when an
attack order is merely accepted:

```text
attacker begins melee/ranged swing
    -> EVENT_PLAYER_UNIT_ATTACKED
    -> EVENT_UNIT_ATTACKED
```

Response context is:

```text
GetTriggerUnit() = attacked unit
GetAttacker()    = attacker
```

The attacked unit is `GAMEEVENT.edict`; the attacker is `GAMEEVENT.source`.
Destructable attacks do not synthesize unit-attacked events.

## Changing a pending damage event

On Lost Temple, `Probe_E5` in `tools/parity/probes/jass-events.j` sends 100 universal damage to a
420-life Footman. The target's `EVENT_UNIT_DAMAGED` action reads 100 damage and 420 life, writes 7 with
`BlzSetEventDamage`, and immediately reads 7. The caller sees 413 life after the native returns.

`G_DispatchDamageEvent` gives the target's subscriptions the pending hit after the existing player-unit phase.
Each action can read or change the same amount before the health write. A nested hit has its own damage context
and restores the outer context afterward. On the retail follow-up probe a nested 20-point hit became 3 while
the outer hit remained 7, and the next subscription saw 7. The same change kept a 1000-point hit from killing
the target.

Defend's deflection still publishes its queued zero-damage notification. The event queue and the JASS context
each retain fractional damage through save and load. Tests `wc3_jass_target_damage_event.*`,
`wc3_blz_damage_event.*` and `wc3_damage_fraction.*` cover these paths.

## Death events from a script kill

`KillUnit` and a lethal `UnitDamageTarget` run the unit's death triggers (`EVENT_UNIT_DEATH`,
`EVENT_PLAYER_UNIT_DEATH`) before the native returns, through `G_RunEventsNow` (`api_unit.h`). A trigger disabled
around the call never runs, and one enabled only for the call does. A 1.29.2 probe map, with four kills and a log
line after each:

```text
1.29.2:            1 2 3 | B 4 | C 5 | E 6
ours, before:      1 2 3 | 4 | 5 | 6 A B E    (A was disabled during its kill; C was enabled only for its kill)
```

Battleships Crossfire depends on this. When nobody plays the Goblins, it kills their castle with its victory trigger
disabled. Ours queued the death for the frame's pass, after the trigger was enabled again, so the South Alliance won
at the start. A death in the simulation (combat, spells) queues and reaches its triggers at the end of its frame
([Events from the entity pass](#events-from-the-entity-pass)). Test: `wc3_kill_unit_events_now.*`.

On Lost Temple, `KillUnit`, a zero `SetWidgetLife` on a live unit, a lethal `SetUnitState` life write and
a nonpositive `BlzSetUnitMaxHP` all ran player-unit death first and unit death second before returning. Both
callbacks saw zero life and a dead unit. The Blz setter had already installed its new maximum. Each native uses
its regular death callback, then `G_RunJassUnitDeathEventsNow` delivers that unit's pair in the measured order.
Repeated writes to the corpse produce no repeat death. Tests `wc3_jass_script_death_order.*` and
`wc3_jass_unit_state_limits.*` check the order, unit cleanup, and the life boundary.

`CreateUnit`, `CreateUnitAtLoc`, `CreateUnitByName`, `CreateUnitAtLocByName` and `BlzCreateUnitWithSkin` run the new
unit's order triggers the same way (`api_create_unit` in `api_unit.h`). In 1.29.2 a computer's new unit logged `stop`
and 851974, a Priest `healon`, before the script's next line (#1256). The global the script assigns the result to is
still null while those triggers run, as in retail. Its region-enter triggers wait for the frame's pass
([Region enter from CreateUnit](#region-enter-from-createunit)). Test: `wc3_create_unit_orders_now.*`.

## Order events from a script order

The script order natives run their `ISSUED_ORDER`, `ISSUED_POINT_ORDER` and `ISSUED_TARGET_ORDER` triggers before
they return (`api_order_result` in `api_unit.h`, which `api_group.h` shares). That covers `IssueImmediateOrder(ById)`,
`IssuePointOrder(ById)(Loc)`, `IssueTargetOrder(ById)`, `IssueBuildOrder(ById)` and the `Group*Order` natives.
`tools/parity/probes/issue-order-events.j` (Lost Temple, `tools/oww.py parity ... --record`) logged each trigger
between the script's line before the call and its line after, for every form the unit accepted. Its build order was
refused, with no trigger, in both.

```text
1.29.2 and ours:  call point / trig footman 851986 / back point 1
ours, before:     call point / back point 1 / ... / trig footman 851986   (on the frame's pass)
```

The neutral (`IssueNeutral*`), queued (`BlzQueue*`) and instant natives are not measured and still queue. Test:
`wc3_issue_order_events_now.*`.

A repeated order fires its trigger again, except a second attack on the unit the unit already attacks: 1.29.2
returns true and fires nothing, by `"attack"`, by 851983 or by `"smart"` on a hostile unit (#1302). Probe
`tools/parity/probes/repeat-order-events.j` (Lost Temple) gave each order twice after a fresh move:

| Repeated | 1.29.2 |
|---|---|
| stop, holdposition, move or attack-move to the same point, patrol | fires again |
| smart on a friendly unit (follow), move on a unit | fires again |
| attack on the same unit (string or id), smart on the same hostile unit | no trigger, returns true |

`G_IssueUnitTargetOrder` (`m_unit.c`) returns true without reissuing when the unit's current order attacks the same
target (`unit_attack_order`). An attack the unit acquired by itself, with no current order, is not measured. Test:
`wc3_repeat_attack_order.*`.

### What the order natives return

`tools/parity/probes/order-returns.j` (Lost Temple) gave one Paladin each order. `IssuePointOrder(ById)(Loc)` with
`smart` at a ground point returns false in 1.29.2, yet the unit takes it: `ISSUED_POINT_ORDER` fires, its current
order is `smart` and it walks there (#1532). Every other form it was given returns true. `api_point_order_result`
(`api_unit.h`) answers so.

| Order | 1.29.2 returns |
|---|---|
| smart at a ground point | false, taken |
| smart at an enemy, an ally or an item; move, attack or patrol at a point | true |

The group point orders (`GroupPointOrder` with `smart`) and smart at a point with a building on it are not measured
and still answer whether the order was taken. Test: `wc3_smart_point_order_result.*`.

## Simultaneous region crossings

Run `python3 tools/oww.py parity tools/parity/probes/region-walk-order.j --record --timeout 45`.
Two parallel Footmen enter one region with registrations A and B. Lowercase letters mark filters and
uppercase letters mark actions. Two 1.29.2 runs gave `a2b2a1b1 A2A1B2B1`. Each registration handled
both walkers in filter visit order before the next registration ran. The engine changed from
`a1b1a2b2 A1B1A2B2` to `a1b1a2b2 A1A2B1B2`.

`G_RunEntities` keeps filters synchronous and groups consecutive enter responses for the same region by
registration before dispatch. A different region or an intervening event ends the run. The queue stays
live so a filter retiring a registration can still clear its responses. Explicit position changes and
`CreateUnit` take their own paths. Test `wc3_region_walk.simultaneous_enter_actions` also separates the
walkers by five frames to check that actions do not wait for another crossing.

For [#2015](https://github.com/saschb2b/open-work-work/issues/2015), Move and the walking part of Attack Move check the accepted segment
at 30 ms intervals on the same leg phase as point arrival. At a subscribed crossing it links the walker
there before any filter runs. After the ordinary event pass, only the same live walker with the same
goal incarnation, position and a valid remaining path can finish the step. The remainder lives only
inside the frame. A callback can stop, redirect or teleport the walker without a later position restore.
The order in which the walkers themselves visit the filters is unchanged.

On Lost Temple, `jass-regions.j` group 1 gave these positions. The two walkers detour around other
units before leaving, so the exact exit coordinates also depend on steering.

| Crossing | Before | After | 1.29.2 |
| --- | ---: | ---: | ---: |
| West entry X | 1016.0 | 994.4 | 994.4 |
| North entry Y | -2997.0 | -2983.5 | -2983.0 |
| East exit X | 1323.0 | 1317.7 | 1313.9 |
| South exit Y | -3328.7 | -3333.0 | -3330.1 |

`wc3_region_walk.crossing_position` shifts the west lane by 768 units and checks the filter and action
at X 226.4, the uninterrupted walker at X 248 by frame end, and the callback orders independently.
Both point orders use the same test. Checking only Move on resumption stranded an unchanged attack
move at the crossing for the rest of the frame. A replacement Move still takes over there.

## Region enter from CreateUnit

A unit made by `CreateUnit` enters the regions it appears in. 1.29.2 evaluates each `TriggerRegisterEnterRegion`
filter inside `CreateUnit`, so a UnitIndexer's filter has set `GetUnitUserData` by the script's next line. The
trigger's condition and actions run on the event pass after the script. Probe `tools/parity/probes/create-unit-enter.j`
(Lost Temple): one trigger with a passing filter, a condition and an action, and a second trigger whose filter refuses:

```text
1.29.2:  make footman, filter footman, refuse footman, made footman, make peasant, filter peasant, refuse peasant,
         made peasant, cond footman, act footman, cond peasant, act peasant
```

`G_UnitEnteredWorldNow` (`region_arrival.c`) runs the filters and queues an `EVENT_GAME_ENTER_REGION` for each that
passes. The `G_RunEventsNow` in `api_create_unit` runs the new unit's order triggers, but it holds region-enter
events back and queues them again when it ends (`events_hold`). Ours ran condition and actions inside `CreateUnit`
until #1275. Whether a
computer unit's order triggers run before or after its enter filters is not measured. Tests:
`wc3_create_unit_enter_deferred.*`, `wc3_sync_enter_region.*`.

## Region enter of a new unit

Every newly made unit raises the enter event in 1.29.2, not only `CreateUnit`'s
([#3045](https://github.com/saschb2b/open-work-work/issues/3045)). Probes on Lost Temple, two runs each:

| Probe in `tools/parity/probes/` | Shows |
| --- | --- |
| `enter-ways.j` | each way into play, with a map-wide region and one without the map centre |
| `enter-while-away.j` | a unit that left play on one side of a region's edge and comes back on the other |
| `enter-in-range.j` | the same arrivals beside a unit with `TriggerRegisterUnitInRange` |
| `enter-region-order.j` | several regions and several units at once |

```text
1.29.2, Water Elemental:  f map, f spot, summon, enter map, enter spot
ours, before:             summon, f spot, enter spot
```

- The filters (`f`) run when the unit is made, before the event that tells of it: summon, train finish, construction
  start, or the return of `CreateUnit`, `RestoreUnit` and `CreateBlightedGoldmine`. `IsUnitIllusion` is already true.
- The actions run after the other triggers of the moment, one registration after the other: eight skeletons of one
  figurine run one region's action eight times, then the next region's.
- A Graveyard's corpse, a Meat Wagon's and `CreateCorpse`'s are alive in the filter and dead in the action.
- A dismounted Archer comes before its Hippogryph. A Rune of Rebirth's monster raises the summon event too.
- A unit that only comes back raises nothing where it left: Animate Dead, Resurrection, Reincarnation, an Altar or
  `ReviveHero`, unloading, `ShowUnit`, a worker out of a mine. On the other side of an edge it enters or leaves.
- A Phoenix's egg raises nothing either: the Phoenix itself turns into it, with no death event.
- Mirror Image makes one hidden illusion more than it shows, and that one enters too. Ours makes only the shown ones
  ([#3080](https://github.com/saschb2b/open-work-work/issues/3080)).
- Not measured: a hired unit (the probe's order was refused) and Pair Up (the two never met). Ours enter when made.

`SP_SpawnAtLocation` marks a new unit with `edict_t.arrival`. Whoever tells of it calls `G_UnitEnteredWorld` first
(`G_PublishSummonEvents`, a quiet summon, a hire, a construction start). `G_RunEntities` does it for any other new unit
in the frame it was made. A trainee is made when it is queued here and waits for `ShowTrainedUnit`. `G_ArrivalsLast`
moves new units' enter events behind the events already queued and leaves their slots inert, because an event at a lower
ordinal would reach triggers registered after it.

The old code took a summon's way from the map centre (`old_origin` 0, 0) as its step, so a region that held the centre
never saw one. Trained and hired units entered one frame late.

1.29.2 also looks at intervals for units that came within a watched unit's range and takes a new one into account
whatever made it. Here each new unit is checked once, on the entity pass after it entered (`G_InRangeEntered`). A
summon used to count by its way from the map centre and `CreateUnit`'s never did. Units shown there, or standing there
before the registration, count in 1.29.2 and not here yet ([#3072](https://github.com/saschb2b/open-work-work/issues/3072)).

Tests: `wc3_enter_region_ways.*`.

## The event pass

1.29.2 runs one trigger's condition and then its actions before the next trigger's condition. Probe
`tools/parity/probes/event-pass-order.j` (Lost Temple): units made by `CreateUnit` enter a region with triggers A
and B registered in that order. A's first action disables B and registers C on the same region:

```text
1.29.2 and ours:  a-cond foot, a-act foot, a-cond pea, a-act pea, ..., a-cond kni, a-act kni, c-cond kni, c-act kni
ours, before:     a-cond foot, b-cond foot, a-cond pea, b-cond pea, a-act foot, b-act foot, a-act pea, b-act pea, ...
```

B's condition never ran once A had disabled it. C, registered during the first dispatch, heard only the later
Knight ([A trigger registered late](#a-trigger-registered-late)). `event_call` (`g_events.c`) dispatches through
`jass_calltriggerevent_now` on the frame's pass too. The pass used to evaluate every condition, queue the actions
and run them from the frame's `jass_runevents`.

An action that waits keeps its old timing: `jass_sleep` sets `wake_run`, so even `TriggerSleepAction(0)` resumes
at the next `jass_runevents` call at the earliest, not the one right after the pass that started it. A coroutine
that `jass_callbyname(..., true)` queued before an event still runs at the next `jass_runevents`, after the event's
actions; tests that need it first run `jass_runevents` in between. Where a wait of 0 wakes in 1.29.2 is not settled:
two retail runs of the probe with such a trigger logged its wake at different points. Test:
`wc3_event_pass_cond_act.*`.

### Events from the entity pass

`G_RunFrame` drains the queue twice: after the timers, and again right after `G_RunEntities` (then
`jass_runevents` and `G_DrainPausedResultEvents`, as after the first). A swing, damage, death or spell the
simulation raises reaches its triggers in the frame it happens, as in 1.29.2, which runs a trigger at its event
(#1848). With one drain only, every such event waited for the next frame's start: a swing on the 2.2 s tick fired
`EVENT_PLAYER_UNIT_ATTACKED` at 2.3 s, and every native timestamp in a probe log sat 0.1 s behind retail (#1732,
`tools/parity/probes/attack-first-swing.j`: new units swung 0.2 to 0.4 s after the order, 0.04 to 0.25 s in
retail; 0.1 to 0.3 s with the second drain, the rest being the 0.1 s tick). Both drains read the one FIFO queue,
so the order within a frame is the order the events were raised: attacked, damaged, death. Tests:
`wc3_event_same_frame.*`, `wc3_attack_new_unit_swing.*`.

## Player-state and variable limits

`SetPlayerState` runs each qualifying subscription before returning when the effective value changes. On Lost
Temple a gold limit of at least 500 fired for 500, 600 and 700 in the sequence 450, 500, 600, 600, 100, 700. The
second 600 produced no event. A scripted food change can fire the upkeep tax subscription during the same call.
The frame pass still detects engine-originated changes as crossings. Both paths keep the saved baseline in storage
units, including the income percentage for upkeep. Callbacks compare and read the script-facing tax percentage.

Real global writes also run qualifying variable limit callbacks during assignment. The Lost Temple control tested
plain and `udg_` names for both real and integer globals. Only the reals fired, including a changed value that
still met the limit. Repeating the same real value produced no event.

Immediate limit callbacks run newest registration first, including after a registration reuses a retired slot.
Each write captures the matching registrations before callbacks begin. A nested write dispatches its own matches
immediately, and a retired registration cannot dispatch through a replacement. The save records registration
order separately from the queued-event ordinal. See [save/load](save-load.md).

## Spell events

The five spell events fire on the [cast phases](spell-cast-phases.md#trigger-events), each in its player form and
then its unit form: `SPELL_CHANNEL` and `SPELL_CAST` when the cast begins, `SPELL_EFFECT` at the cast point,
`SPELL_FINISH` and `SPELL_ENDCAST` when the backswing or the channel ends, `SPELL_ENDCAST` alone when the cast is cut
after it began. At the effect:

```text
validation succeeds
    -> mana/cooldown commit where applicable
    -> EVENT_PLAYER_UNIT_SPELL_EFFECT
    -> EVENT_UNIT_SPELL_EFFECT
    -> spell gameplay callback
```

Response context is (`FINISH` and `ENDCAST` at a cast's natural end name no target, as 1.29.2's do):

```text
GetSpellAbilityUnit() = caster
GetSpellAbilityId()   = ability rawcode
GetSpellTargetUnit()  = entity target when the current spell target is a unit
GetSpellTargetX/Y()   = point target coordinates when the current target is a point
GetSpellTargetLoc()   = location for a point target
```

`GetSpellTargetItem()` / `GetSpellTargetDestructable()` safely classify the
secondary target handle if future spell target modes carry those widget types.
Open Work Work does not yet expose a confident ability-instance handle for
`GetSpellAbility()`.


## Orders, items, Hero skills, regions and range

The bridge also provides:

- accepted immediate, point, and target order events with `GetIssuedOrderId()`,
  point and target response natives;
- successful item pickup/use context via `GetManipulatingUnit()` and
  `GetManipulatedItem()`; final-charge perishable uses retain the consumed item
  handle through queued event dispatch and sleeping trigger-action context so
  the response remains valid while JASS is handling that use. For charged
  power-ups consumed on pickup, see the lifetime rule below;
- successful Hero skill learning via `GetLearningUnit()`, `GetLearnedSkill()`
  and `GetLearnedSkillLevel()`;
- region enter/leave with `GetTriggeringRegion()` and entering/leaving unit;
- `TriggerRegisterUnitInRange` with the watched unit as trigger unit and the
  entering/other unit as filter source.

**Tomes after pickup (#1759).** The nine tome and manual cases in
`tools/parity/probes/item-effects.j` read one charge, no ownership and zero
occupied slots in 1.29.2 at 1.5, 2.4, 2.9, 6, 12 and 30 seconds. To repeat the
comparison, keep just the nine `Probe_Case` calls from `tstr` through `tgxp`
in a copy at `build/tomes.j` and run `python3 tools/oww.py parity build/tomes.j --record`.

`G_RunConsumedItemFrees` used to release the item after callback dispatch even
when the script kept it in an array. A charged pending item stays unlinked and
outside inventory until both event protections and the last VM value release it.
`jitem.c` indexes independent light handles by lifetime serial on the VM root.
Copies share the handle's reference count. Cleanup checks both slot and serial,
so a stale alias after explicit removal cannot retain the next occupant.
Loading the existing host handles rebuilds the index. The item, charges and
pending cleanup flag already travel in the game save. Zero-charge uses keep
their original callback lifetime. Test with `python3 tools/oww.py test wc3-engine 'wc3_tome_charges.*'`.

Authored boolexpr filters run with the event-specific filter unit before trigger
conditions/actions are scheduled.

## Registration indexes and retirement during dispatch

The authoritative registry remains `level.events.handlers[MAX_EVENTS]`.
`G_MakeEvent` and `G_RetireEvent` maintain derived acceleration fields in
`level.events`: `registry_high_water`, `touch_trigger_mask` (region enter/leave
and unit-in-range), and `game_state_event_mask` (game-state-limit handlers).
Normal event dispatch iterates live registrations in slot order. The touch pass
(`G_TouchTriggers`) scans its mask in ascending slot order, preserving filter
and event ordering without checking every unused slot on unit movement.

An authored JASS region filter can call `DestroyTrigger` and retire a later
registration while the touch pass is executing. Because the pass has already
copied the current 64-bit word, clearing the registry's mask is not enough:
dispatch must also recheck `event->inuse` for each selected bit. Otherwise a
destroyed registration can run a stale filter. Tests
`wc3_api.region_filter_retirement_skips_later_snapshot_bit` and
`wc3_api.event_registry_indexes_reuse_slots_and_rebuild_from_live_handlers`
cover that ordering and same-slot reuse.

The masks and high-water value are derived state, not an additional persistent
authority. `ReadGame` invokes `G_RebuildEventRegistryCache` after restoring the
serialized handlers. The
`wc3_save.queued_event_reference_round_trips_after_region_slot_retirement`
test checks reconstruction alongside a queued registration reference. When
changing handler creation, retirement, or restoration, update these indexes as
one lifecycle and preserve registration-slot dispatch order.

## The event queue grows

Retail runs a trigger inside the call that caused its event. Here
`G_PublishEventWithValue` appends the event to `level.events.queue`, a ring
drained by `G_RunEvents` in the same server frame, so a burst waits in the
ring. Custom maps make bursts of thousands: Dark Deeds creates about 4400
units in its first frame, JDay stacks circles of power so unit-in-range pairs
multiply, and Legend of the Dragon raises Heroes to level 2900 at init (two
Hero-level events per level). A fixed 4096-entry ring dropped the rest.

The ring now lives on the heap: `G_ReserveEventQueue` starts it at
`EVENT_QUEUE_MIN` (4096) and doubles it when a publish would overflow, copying
pending events to their slots under the new mask. Always reach a slot through
`G_QueuedEvent(ordinal)`: growth moves slots, so `G_RunEvents` executes a copy
and writes it back. A publish fails, with a `WC3 event queue: out of memory`
line, only when the allocation fails or the ring would pass
`EVENT_QUEUE_LOAD_MAX`. The save stores the pending count and entries (the
layout is unchanged); `ReadGame` reserves the ring before reading them. Map
replacement and shutdown free it (`G_FreeEventQueue`). Tests:
`wc3_game.event_queue_grows_without_overwriting_pending_events`,
`wc3_combat.publish_event_full_queue_grows_for_new_event`,
`wc3_custom_maps.event_burst_past_the_queue_size_reaches_every_trigger`.

Queued dispatch still differs from retail in order: a trigger that reads state
changed later in the same call (for example a unit's level after
`SetHeroLevel` returns) sees the final state, not the state at its event.

Order responses belong to the event (#981). Both event families published by
`G_PublishIssued*Order` carry the ID in `value`, the target in `source` or the
accepted point in `point`. Read these from the JASS context. Reading the unit's
last order made a Stop followed by Hold Position report Hold Position twice.
`wc3_event_issued_order.*` checks the responses before and after a save.

## A trigger registered late

A trigger registered after an event was queued never runs for it (#937). Each
registration (`G_MakeEvent`) keeps `event_t.since`, the queue's `write` ordinal
when it was made, and `G_ExecuteEvent` passes over a registration whose `since`
is after the event's ordinal. Measured in 1.29.2 on Lost Temple
(`ai-heal-beat.j`, in the AI workers' notes): in `main`, Footman F was ordered
`stop`, a Priest was made (its `healon`), then T1 was registered on player 0's
`EVENT_PLAYER_UNIT_ISSUED_ORDER`, then F was ordered `holdposition`, and T1 ran
for `holdposition` only; in a timer, F was ordered `stop` and T2 registered
right after, and only T1 ran for it. The engine ran T1 three times and T2 for
the `stop`: every trigger registered before the frame's pass heard every event
queued in it, so issued-order triggers registered in a map's `main` heard the
orders its preplaced units were given there. The ordinal is saved with the
registration (save version 204). Test: `t_event_registered_late.c`.

## Diagnostics

`wc3_event_debug` is opt-in and must not affect gameplay:

```text
wc3_event_debug 1   registrations, known gaps, per-map summary
wc3_event_debug 2   plus event queue, filter rejection and dispatch detail
```

Summary counters have distinct meanings:

- `registered`: map registrations of that event type;
- `queued`: `GAMEEVENT`s published by gameplay;
- `matched`: a registration was reached and its event filter passed;
- `dispatched`: `jass_calltriggerevent` / direct timer trigger queued work after
  trigger conditions;
- `filtered`: authored registration filter rejected the event.

`EVENT_GAME_TIMER_EXPIRED` is special: `G_RunTimers()` invokes its registrations
directly instead of creating a `GAMEEVENT`, so `queued` can remain zero while
`matched`/`dispatched` increase. This is working behavior, not a missing timer
producer.

A summary reports `REGISTERED_NEVER_OBSERVED` only when an event was registered
but neither a queued gameplay event nor a direct matched registration was seen.
That status is evidence to investigate, not proof of a bug: the player may
simply not have performed the relevant action.

## Human01 diagnostic findings (2026-09-04)

A `wc3_event_debug 2` Human01 run established these reusable facts:

- region enter, unit-in-range, game-state, death, accepted order, Hero-skill and
  selection producers were active;
- script-driven selection incorrectly generated transitions for disconnected
  players; fixed by limiting local selection presentation to connected views;
- Human01 registers both player-unit and unit-specific attacked events while no
  attacked producer existed; fixed at attack-swing start;
- Human01 registers `EVENT_PLAYER_UNIT_SPELL_EFFECT`; the unified spell pipeline
  had no lifecycle producer, so `SPELL_EFFECT` is now emitted immediately before
  the gameplay effect callback;
- zero observed pickup/Hero-level/leave-region events in that run were **not**
  treated as implementation failures because those actions were not proven to
  have occurred;
- timer summaries were previously false positives because direct timer trigger
  execution bypassed the queued-event counter; `matched` now records them.

## Verification

Focused coverage lives in:

- `games/warcraft-3/game/tests/t_jass_map.c` — Orc03's synchronous `ForGroup` /
  `ConditionalTriggerExecute` counter gate, direct trigger waits, and nested
  parent-coroutine restoration;
- `games/warcraft-3/game/tests/t_api.c` — selection locality, attacked response,
  order/item/Hero/region/range response context, spell response context;
- `games/warcraft-3/game/tests/t_avatar.c` — a runtime-added spell can cast through
  its stock order and publishes the two spell-effect event families;
- `games/warcraft-3/game/tests/t_game.c` — direct timer expiry is counted as
  matched/dispatched diagnostics and save/load timer behavior remains intact.

After building, useful targeted runs are:

```bash
make test-wc3-engine WC3_PATTERN=wc3_jass_map.orc03_home_counter_actions_complete_before_victory_gate_check
make test-wc3-engine WC3_PATTERN='wc3_api.*'
make test-wc3-engine WC3_PATTERN='wc3_spell.*'
make test-wc3-engine WC3_PATTERN='wc3_save.round_trip_jass_timers'
```

## JASS interactive dialog choices

`DialogDisplay` creates a player-scoped modal `svc_window` without pausing the
simulation. A validated click publishes events targeted at the registered
dialog and button, with the authoritative player ID and one-based clicked
handle IDs. This response context is copied to a coroutine, so
`GetClickedButton` / `GetClickedDialog` continue to work after a trigger wait.
See [JASS choice dialogs](jass-dialogs.md) for lifecycle and limitations.

## Trigger destruction

`DestroyTrigger` retires every live `event_t` registration owned by the trigger
and clears queued `responseTo` references before those event slots can be reused.
It disables the map-lifetime trigger object instead of freeing it, so an action
can destroy its own trigger safely. `DisableTrigger` leaves registrations intact
so `EnableTrigger` can resume them.

### Scripted zone save lifecycle

The JASS `SaveGame` native used by zone-transition wrappers is a deferred
internal save, not a player-selected named game save. It does not synthesize
`EVENT_GAME_SAVE` or `GetSaveBasicFilename` context. Normal player save
entry points continue dispatching `EVENT_GAME_SAVE` before their own snapshot.
A following `ChangeLevel` is queued only when that deferred internal save
succeeds at the end-of-frame VM-safe boundary. The cross-map `LoadGame` uses
the session loader and dispatches `EVENT_GAME_LOADED` after restoring the
destination snapshot, with `MAP_RELOADED` temporarily set.
