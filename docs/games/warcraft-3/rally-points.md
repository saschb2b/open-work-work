# Rally points

## Contract

Rally is producer-owned metadata. A unit whose `UnitProfile.trains` is non-empty or whose normalized `Revive` field is non-zero exposes `CmdRally`, and so does a unit that lists the Rally ability `ARal` (Pocket Factory). The producer stores one current target independently of its production queue; queue entries do not snapshot the rally destination.

1.29.2's own data shows that Rally comes from training and reviving, not from the ability list: `UnitAbilities.slk` gives the Barracks (`hbar`) and the Altar of Kings (`halt`) only `Abds`, no `ARal`, yet both have a rally point, while the Blacksmith (`hbla`, `Abds`, researches only) has none. Footmen Frenzy 9.0 AI relies on the revive half: its Barracks and their upgrades train nothing (`utra=''`, `uabi='Adts,ACnr,ACav'`) but are marked `urev=1`, and a right-click with one selected places the rally flag on retail. Before 2026-12-08 the game dropped that `urev` edit ([object data the game skips](custom-map-compatibility.md#object-data-the-game-skips)), so the Barracks had neither Revive Hero nor Rally.

Zero-initialized `edict.rally.type == RALLY_TARGET_SELF` is the default state. It means the producer itself is the rally widget for the marker and JASS getters, without allocating a separate target object during spawn. When a unit finishes training with this untouched default, retail leaves the new unit without an order; Open Work Work does not Smart-interact with the producer. This matters for Peasants: a damaged Town Hall must not trigger Repair when Auto Repair is off.

The runtime target forms are:

| State | Runtime payload | Meaning |
| --- | --- | --- |
| `RALLY_TARGET_SELF` | none | producer itself |
| `RALLY_TARGET_POINT` | `VECTOR2 point` | fixed world point |
| `RALLY_TARGET_ENTITY` | `LPEDICT entity` + `entity_spawn_time` | live widget target |

`entity_spawn_time` is part of the handle identity. A freed edict may later be reused, so a raw `LPEDICT` is not sufficient for persistent rally state.

## Orders and command UI

`CmdRally` is registered as an engine command ability in `skills/s_skills.c`. Activating it enters the normal server-owned point/entity target mode through `gameClient_t::menu`.
The command button uses the stock race-specific icon: Human/default `BTNRallyPoint`, Orc `BTNOrcRallyPoint`, Night Elf `BTNRallyPointNightElf`, and Undead `BTNRallyPointUndead`. Units with neutral/creep race data, including Pocket Factory, use their owning player's race.

Both explicit `setrally` and Smart/right-click are accepted by rally-capable producers:

```text
unit_issueorder(producer, "setrally", point)
unit_issueorder(producer, "smart", point)
unit_issuetargetorder(producer, "setrally", widget)
unit_issuetargetorder(producer, "smart", widget)
```

This handling occurs before immobile-unit and gold-mine-worker movement guards because setting Rally is metadata, not producer movement.

Right-click point handling preserves the existing formation-aware SmartPoint path for normal units. A selection containing only rally-capable production structures stores the clicked point instead of trying to move the structures.

For a right-click or Rally-button (`CmdRally` / `ARal`) click on a plain neutral Gold Mine or an enemy unit, a producer
publishes the issued target-order event (`smart` 851971 or `setrally` 851980) with that widget and stores a fixed point
rally at the widget's origin (`GetUnitRallyUnit` reads null). In the Lost Temple replay and the `#2875` 1.29.2 probe,
Barracks and Town Hall both reported a null rally unit on the ordinary mine and enemy unit, and the trained unit walked
to the point without gathering. Explicit script `setrally` can still store the mine widget in-engine so existing
scripted-mining tests continue to start a miner on production (1.29.2 itself stores a point for scripted `setrally` on a
plain mine or enemy unit too). [#1975](https://github.com/saschb2b/open-work-work/issues/1975)

Rally is a control operation, not a consequence of selection. `SmartPoint` and the Rally point/entity target callbacks iterate `FOR_CONTROLLABLE_SELECTED_UNITS`, and `rally_command` validates the focused producer with `G_UnitCanControl`. Selecting an enemy or neutral producer for inspection must therefore never change its Rally target. See [selection-and-control.md](selection-and-control.md).

Both the untouched default and an explicit rally onto the producer itself (right-click, Rally button, or scripted `setrally`/`smart`) use `RALLY_TARGET_SELF`: `GetUnitRallyPoint` returns null, `GetUnitRallyUnit` returns the producer, the issued target-order event fires for explicit orders, and newly trained units stand idle without an order.

## Measured in 1.29.2

Measured on Warcraft III 1.29.2 (TFT) on 2026-12-18 using two flat `maptool -newmap` probes (`rally-script-probe.w3x` for scripted orders and upgrade/construction completion; `rally-click-probe.w3x` at `800x600 --fullscreen` with XTest right-click and `Y` + left-click, plus command-card screenshots) across stock Barracks (`hbar`), custom Footmen Frenzy Barracks (`urev=1, utra=""`, `uabi="Adts,ACnr,ACav"`, upgrading to a custom tier-2 Barracks), upgrading Town Hall (`htow` -> `hkee`), constructing Barracks (`hbar`), and Blacksmith (`hbla`, negative control):

- **Idle, upgrading, and constructing structures behave identically:** all three states expose `CmdRally` at `(3,1)` (above `CmdCancelBuild` at `(3,2)` while upgrading or constructing) and accept right-clicks, minimap clicks, Rally-button clicks, and scripted `setrally` / `smart` orders. Non-rally structures (`hbla`) show only `CmdCancelBuild` while upgrading/constructing and reject all rally orders with zero events.
- **Exact issued order events:**
  - Right-click on bare ground or minimap fires `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` with `smart` (`851971`).
  - Rally button (`Y` / `CmdRally`) + left-click on bare ground or minimap fires `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` with `setrally` (`851980`). `UI_UpdateCursorPresentation` sets `CURSOR_INPUT_MINIMAP_POINT` while Rally target mode is active so minimap left-clicks issue `point` -> `setrally`.
  - Right-click or Rally button on an ally unit, enemy unit, self, plain neutral Gold Mine (`ngol`), or tree (`LTlt`), as well as scripted `IssueTargetOrder("setrally" / "smart", widget)`, fires `EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER` (`851971` for `smart`, `851980` for `setrally`) with that widget as target.
- **Stored target and JASS readback:**
  - Ally unit: `GetUnitRallyUnit == ally`, `GetUnitRallyPoint == ally position`, `GetUnitRallyDestructable == null`.
  - Tree: `GetUnitRallyDestructable == tree`, `GetUnitRallyPoint == tree position`, `GetUnitRallyUnit == null`.
  - Self: restores default `RALLY_TARGET_SELF` (`GetUnitRallyPoint == null`, `GetUnitRallyUnit == self`, no order issued to trained units).
  - Enemy unit and plain neutral Gold Mine: `GetUnitRallyUnit == null`, `GetUnitRallyDestructable == null`, `GetUnitRallyPoint` stores a fixed world point (widget origin for right-click/script; clicked ground point under cursor for `Y` + left-click).
  - `GetUnitCurrentOrder(producer)` reads the issued order (`851971` or `851980`) inside the order trigger and `0` immediately afterwards for all point and target rally orders (`setrally` and `smart`), without disturbing active training or upgrades.
- **Persistence:** both point and entity rally targets set before or during a building upgrade (`htow -> hkee`, custom `h000 -> h001`) or during construction (`hbar`) persist unchanged after upgrade or construction completion. ([#2875](https://github.com/saschb2b/open-work-work/issues/2875))

## Production handoff

`G_ApplyRallyOrder(producer, produced)` resolves the producer's current rally at completion. Training handles a point
in `train_rally` so train-finish callbacks can subscribe to the new unit's first order before it is published.

```text
self target   -> issue no order; return false (untouched default only)
point target  -> Smart movement, issued as 851970 for trained units
widget target -> unit_issuetargetorder(produced, "smart", widget)
```

The untouched self target remains visible as the default rally state but is not an instruction to Smart-click the producer. This matches the observed retail behavior at training completion and avoids accidental interactions such as a fresh Peasant repairing a damaged Town Hall while Auto Repair is off. Explicit point and widget targets, including a player-selected producer target, use Smart semantics. Normal training calls the helper only after `SP_FindUnitExitPosition` has found a legal location, the queued unit has been revealed, and the existing train-finish event has been published. Hero revival calls the same helper after `G_ReviveHero` and the Hero revive-finish events.

On Lost Temple in 1.29.2, set a Town Hall and a Barracks to bare ground with `setrally`, train a Peasant and
a Footman and register point and target listeners on `GetTrainedUnit()` inside train-finish. Both first issued
851970 in two runs, matching the Town Hall point over a neutral mine ([#2471](https://github.com/saschb2b/open-work-work/issues/2471)).
The Peasant later issued Move (851986) on bare ground. That separate event was absent in the mine control.
Only the first movement event and current order use 851970. An explicit Smart click still reports 851971.
Run `python3 tools/oww.py parity tools/parity/probes/trained-point-order.j --record` to compare the event sequence.

Changing Rally while a unit is queued therefore affects that unit if the change occurs before completion. The queue contains no rally copy.

Only training, Hero revival and the Pocket Factory's goblins (`s_pocket_factory.c`) call the handoff. A unit a script creates (`CreateUnit`, `unit_create`) gets no rally order, as on retail; maps that spawn their army from triggers read the rally themselves. Footmen Frenzy's "Units Move to Rally Point" is the common shape: on each unit entering the map it orders `attack` to `GetUnitRallyPoint` of its owner's town hall, once `GetUnitRallyUnit(hall) != hall` (see [Footmen Frenzy](custom-map-compatibility.md)).

## Target lifetime

`G_ResolveRallyTarget` validates stored widget identity before dereferencing it. A freed/reused edict resets to self. `G_FreeEdict` proactively invalidates matching rally references before clearing an entity.

Current Warsmash explicitly resets dead *unit* rally targets. Open Work Work mirrors that rule: a `SVF_MONSTER` target is invalid when either `SVF_DEADMONSTER` is set or its authoritative life is zero, resolves to `RALLY_TARGET_SELF`, and `unit_die` invalidates matching rally references immediately. Checking both representations is intentional because lifecycle code and focused tests may observe the death flag before or independently of a life-value transition.

Destroyed destructable and consumed/removed item semantics are intentionally not guessed beyond safe edict-lifetime validation. A destructable that remains an in-use dead object remains a stored widget until a later compatibility decision is backed by retail/Warsmash evidence.

## JASS

The following declared natives are registered and read the same producer state:

- `GetUnitRallyPoint` returns null for the untouched self-rally, an explicit rally onto the producer itself and a unit without a rally, as 1.29.2 does. `GetLocationX`/`Y` read 0 from it, and `IssuePointOrderLoc` with it returns false and orders nothing. Until 2026-12-18 ours made a location at (0, 0), which sent units to the map's centre. For an explicit ground or widget target it returns the resolved target's current X/Y, so widget rallies follow the widget.
- `GetUnitRallyUnit` returns the widget only when it is a unit. The default self-rally of a producer therefore returns the producer.
- `GetUnitRallyDestructable` returns the widget only when it is a destructable.

A rally order (`setrally` or `smart` on a rally-capable producer, point or target) updates the rally target while `GetUnitCurrentOrder` reads zero afterwards, as measured for the
Barracks in `tools/parity/probes/input-smart.j` stage 27 ([#1976](https://github.com/saschb2b/open-work-work/issues/1976)) and the `#2875` probes.
The engine uses the issued order record for its point/target-order events. The zero result applies to script current-order reads.

There is no JASS rally-item getter in `common.txt`, although the runtime rally state may store an item widget.

`IssuePointOrder`/`IssueTargetOrder` with `"setrally"` and their `...ById` forms with `OrderId("setrally")` (851980) set the rally point through the normal order functions; `setrally` is in the complete order table.

## Presentation

The persistent rally marker is derived presentation, not simulation state. `G_UpdateRallyIndicator` reads the focused selected producer's current rally target and updates one ordinary edict owned by that game client. The game resolves the active player's `RallyIndicatorDst` skin field server-side and marks the edict `SVF_OWNER_ONLY`, so other clients never receive it in their snapshots.

The marker is selection-scoped like Warsmash's single `rallyPointInstance`:

- a focused selected rally-capable producer shows its current marker;
- changing selection frees or updates that same client-owned edict;
- selecting the producer again reconstructs the marker from authoritative `edict.rally` state;
- setting or invalidating the rally target refreshes the selected marker without changing production/pathfinding state.

Point rallies are terrain-grounded. Widget rallies follow their target through `MOVETYPE_LINK`; items use their ground position, and destructables retain the current Warsmash `+192` vertical offset. The indicator uses the producer owner/team colour, rotates by `Misc.BuildingAngle`, ignores fog and selection picking, and starts in the model's `Stand` sequence while visible.

Successful explicit Rally and Smart/right-click Rally also play the authored `RallyPointPlace` UI sound. Point Rally displays the same transient green `UI\Feedback\Confirmation\Confirmation.mdx` feedback used by movement; this remains separate from the persistent rally marker.

Queued-order `WaypointIndicator` flags are still a presentation gap. Open Work Work does not yet expose a Warsmash-equivalent player order queue suitable for reconstructing those flags without broader order-queue work, so this change intentionally does not synthesize them from internal movement route waypoints.

## Verification

Focused in-engine tests live in `games/warcraft-3/game/tests/t_rally.c` and cover:

- train/revive capability vs research-only structures;
- `CmdRally` handler registration;
- default self-rally state and no-order production handoff;
- explicit entity-rally Smart handoff;
- point and widget storage through `setrally`/Smart;
- moving widget coordinates;
- self-rally resetting to default `RALLY_TARGET_SELF`;
- dead-unit and freed-edict invalidation;
- point Smart handoff;
- reading the latest Rally target at training completion.

`games/warcraft-3/game/tests/t_rally_orders.c` covers the `#2875` 1.29.2 contract across idle, upgrading, and constructing buildings: `CmdRally` + `CmdCancelBuild` command-card visibility, issued point/target order events for right-click (`851971`), Rally button (`851980`), and script, enemy/Gold Mine point conversion with target-order events, self-rally reset, minimap `CURSOR_INPUT_MINIMAP_POINT` targeting, and persistence across upgrade and construction completion.

`games/warcraft-3/game/tests/t_map_rally_building.c` drives Footmen Frenzy 9.0's and FFA v7.60's cases end to end: the map's
`war3map.w3u` edits of `hbar` (no Trains, no `ARal`, `urev=1`), right-clicks and scripted `851980` rally updates while idle, while upgrading, and after upgrade completion, the
flag, and the map's enter-region trigger sending spawned footmen to the flag; an untouched rally leaves them standing.

Manual presentation validation should additionally check:

- default self-rally marker appears when a rally-capable producer is selected;
- terrain Rally shows both the transient green click confirmation and persistent marker;
- a widget Rally follows a visible moving target and prefers `sprite rally` / `sprite` / `overhead ref` attachments;
- owner/team colour and race-skin `RallyIndicatorDst` are used;
- deselection clears the marker and reselection rebuilds it from stored Rally state;
- Rally target invalidation returns the marker to the producer;
- `RallyPointPlace` plays for explicit and Smart Rally without replacing the normal unit acknowledgement.

Run when validating locally:

```sh
make test-wc3-engine WC3_PATTERN='wc3_rally.*'
```

The implementation task that introduced this document intentionally did not compile or run tests; that was a caller constraint.

## See also

- [command-feedback.md](command-feedback.md) — transient point confirmations and persistent command-state marker boundaries.
- [economy-and-unit-presentation.md](economy-and-unit-presentation.md) — Smart worker/resource behavior reused by Rally.
- [hero-revival.md](hero-revival.md) — persistent Hero object and Altar production lifecycle.
- [building-construction.md](building-construction.md) — production queue and command-card ownership.
- [jass-native-coverage.md](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md) — native registration/conformance rules.
