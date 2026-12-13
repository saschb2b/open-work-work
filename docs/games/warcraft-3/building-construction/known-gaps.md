# Known gaps

Part of [Building construction](../building-construction.md).

Construction and Repair now share the behavior described in the other [building construction](../building-construction.md) pages. The following clean-room-spec items remain incomplete:

- `war3map.w3u` merges registered `UnitUI` and `UnitAbilities` fields (including custom models, ability lists, Hero skill lists, and default active ability), but other typed rows are not yet fully merged, so map-local edits to `Builds`/requirements may still resolve through the base unit row;
- `UpgradeData.slk` research has a shared queue, per-level costs/times,
  requirements, cancellation/refunds, and Blacksmith `ratd`/`rarm` effects;
  unit-type structure upgrading through `uupt` is a separate in-place lifecycle
  documented in [In-place structure upgrades](structure-upgrades.md). W3I upgrade-availability records are still parsed but are
  not yet applied to the player research state;
- `SetPlayerAbilityAvailable` stores per-player disabled rawcodes, hides disabled authored command-card abilities, rejects command/order/validation/execute/autocast activation, and blocks disabled Hero skills in Select Skill and `SelectHeroSkill`. It remains separate from unit/building technology availability. Ability-owned `A_DISABLE` cleanup is dispatched when an ability is removed, but the player-wide switch does not remove an ability from each owned unit; recurring passive effects must check availability in their update path, and toggled effects need an explicit ability-owned lifecycle rule;
- hero training applies the authored `Requirescount`/`Requires1`... tier selected by the owner's completed hero count; custom map unit-object overrides for those fields remain incomplete until all typed `war3map.w3u` rows merge into the normalized profile;
- training still uses the legacy `player_pay()` gold/lumber payment path, while food reservation is owned by the active queue edict; queued unit icons can now cancel/refund their exact hidden queue edict, and producer death/removal cancels/refunds all queued unit entries;
- the client does not yet draw a per-cell green/red pathing splat or mirror live-unit obstruction into that splat;
- placement supports the currently decoded walk/build/blight flags, not every Warcraft compound placement type; unsupported tokens are reported to `stderr` instead of being silently discarded;
- spawned construction cancellation records the base payment for each implemented race strategy and has the `ConstructionRefundRate` (75%) gold/lumber refund, worker release/consumption teardown, cancel/death events, command/UI wiring, and footprint teardown; retail damage-adjusted cancellation refund behavior (`ConstructionDamageRefundPenalty`) is not yet modeled because the data gives no formula and the exact damage/repair interaction still needs observation;
- Orc worker-inside, Night Elf worker/Ancient consumption, and Undead summon/release construction strategies are implemented; Haunted/Entangled Mine overlays, authoritative Blight placement, Blight presentation/client sync, Wisp direct lumber harvesting, and Moon Well automatic/night presentation behavior are implemented, while full Ancient Root/Uproot remains tracked in [Race Mechanics](../race-mechanics.md) and [Blight](../blight.md);
- `IssueBuildOrder` (by UnitUI name), `IssueBuildOrderById` and building rawcodes passed to the numeric point-order natives reuse `G_IssueBuildOrder()`; canonical movement/spell numeric IDs continue through the existing order table;
- Repair implements the stock high-confidence `structure` / `mechanical`, ground/air, Friend, Ancient/Non-Ancient subset, but complete generic target-mask semantics and destructible Repair remain; destructibles need their own repair-time/cost data path rather than being treated as `UnitBalance` targets;
- Auto Repair uses the same expanded validator and can choose allied completed structures or authored damaged mechanical units. Canonical numeric orders `repair=852024`, `repairon=852025`, and `repairoff=852026` are present in the order table for the `...OrderById` natives; broader generic autocast policies remain future work. The command-card transport uses the normalized multi-selection `autocast <rawcode>` command;
- the per-player technology table is intentionally bounded at `MAX_PLAYER_TECH_STATE`; exhaustion is reported as a warning and does not overwrite an existing entry;
- `GetPlayerTechResearched` / `GetPlayerTechCount` currently have exact-rawcode semantics for both `specificonly` values because technology-equivalence groups are not represented yet.
