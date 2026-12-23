# Ability Message Procedures

Status: implemented, 2026-09-12. All active WC3 abilities use one procedure per behavior. The old callback-table
representation and migration bridge are gone.

The design follows the Win32 window-procedure model: a concrete `CAbility*` procedure handles messages in a
switch and explicitly calls a shared procedure for messages supplied by its TFT parent behavior. The TFT class
registry is an offline guide to those relationships; there is no runtime parent pointer or inherited object.

## Registry and call contract

The static registry contains the actual ability ID and all static dispatch metadata:

```c
typedef struct ability_s ability_t;
typedef struct ability_call_s abilityCall_t;
typedef intptr_t (*abilityProc_t)(LPEDICT ent, abilityMsg_t msg, abilityCall_t const *call);

struct ability_s {
    LPCSTR classname;
    abilityProc_t proc;
    DWORD flags;
    spellTargetType_t target_type;
    LPCSTR const *orders;
};
```

A row is therefore self-contained:

```c
static ability_t abilitylist[] = {
    { "AHhb", CAbilityHolyBolt, AB_SPELL, SPELL_TARGET_UNIT },
    { "Arav", CAbilityRavenForm, AB_COMMAND | AB_UPDATE, SPELL_TARGET_NONE, raven_orders },
};
```

`ability_t` is registry data, not behavior storage. `CAbilityHolyBolt` and `CAbilityRavenForm` are functions.
Aliases may share a procedure but retain separate rows so authored rawcode identity is never lost.

`abilityitem_t` resolves a registry row together with the actual rawcode used by the unit or item. This matters
for map-defined aliases: behavior can be shared while AbilityData, rank, costs, effects and presentation remain
attached to the authored rawcode.

The procedure signature uses `abilityCall_t` instead of literal `WPARAM` and `LPARAM`. Its message-selected
union preserves pointer width and gives callers named, typed fields:

```c
struct ability_call_s {
    abilityitem_t const *item;
    union {
        spellTarget_t const *target;
        LPEDICT client;
        LPCSTR order;
        LPCSTR classname;
        DWORD level;
        BOOL enabled;
    };
};
```

Calls are synchronous. Payload pointers are borrowed for the duration of the call and must not be retained.
Delayed work stores the rawcode and entity state, then resolves the current registry row when it runs.

## Messages

| Message | Input/result contract |
|---|---|
| `A_INIT` | `classname`; initialize behavior-owned shared constants |
| `A_COMMAND` | command-source client; nonzero when handled |
| `A_TOGGLE_ON` | owning unit; nonzero when its alternate command is active |
| `A_VALIDATE` | `item` and `target`; nonzero when the target is valid |
| `A_EXECUTE` | `item` and `target`; nonzero when the effect executes |
| `A_ITEM_USE` | item/client entity; nonzero only when the effect applies |
| `A_AUTOCAST_ON` | owning unit; nonzero when autocast is enabled |
| `A_AUTOCAST_SET` | `enabled`; set autocast state |
| `A_AUTOCAST_ACQUIRE` | owning unit; nonzero when acquisition issues an action |
| `A_ENABLE`, `A_DISABLE` | ability membership notifications |
| `A_LEVEL` | owning unit; current behavior-specific level |
| `A_LEVEL_CHANGED` | `level`; rank-change notification |
| `A_ORDER` | `order`; nonzero when accepted |
| `A_BASE_ORDER` | `order`; the item's rawcode when its authored data names that order (Channel's Base Order ID), else 0 |
| `A_UPDATE` | persistent per-unit behavior tick |

Flags, target shape and supported order names are read directly from `ability_t`; there are no query messages
for registry metadata. `AB_SPELL`, `AB_COMMAND`, `AB_ITEM`, `AB_UPDATE`, `AB_CHANNEL`, `AB_TOGGLE` and
`AB_AUTOCAST` declare the paths that may send the corresponding messages.

### Orders an ability authors

An order string reaches a spell through `G_UnitSpellForOrder` (`m_unit.c`): first `ability_t.orders`, then the
order table's ability column (`g_orders.c`), both naming stock abilities only, and each answering only with an ability
the unit has. Last it asks `S_UnitAbilityForOrder` (`s_order_spells.c`), which walks the abilities a script added, the
unit's learned hero abilities and its list, and takes the first spell whose order, `S_AbilityOrder`, has the same id as
the one asked for. A unit with several such spells offers them the order one after the other
([two abilities on one order](shared-orders.md)). Toggles (`AB_TOGGLE`) are skipped there: a cast would flip a toggle that is
already on. They answer in a walk of their own ([Toggle orders](#toggle-orders)).

`S_AbilityOrder(unit, code)` is the one answer to "which order does this ability answer", in this order:

1. `A_BASE_ORDER`: the order name the ability's authored data gives it at the unit's level, or 0. AbilityMetaData
   types three Data fields `orderString`: Channel's `Ncl6` (`DataF`), and `spb5` and `Ans5` (`DataE`). Only Channel
   (`ANcl`) answers so far, with its Base Order ID, `DataF` at the caster's level. `DataF` is kept as text through the
   `DataF` view of `abilityDataValue_t.text` (`ability_schema`, `g_metadata.c`; stock ANcl's is `channel`, levels 2
   to 4 `-`), and a map's `w3a` string Data field (`Ncl6`) lands in the same `text`.
2. The stock profile's `Order` of the ability's own id, then of its AbilityData `code` (a map's copy has no section of
   its own), read by `G_AbilityProfileText` from the profile files only. A map's edited `Order` text (`aord`) is
   skipped on purpose: in retail the order id belongs to the ability's class, and a map that wants a spell on another
   order bases it on Channel. Only two stock rows differ from their code's (`AIcm`, `Aspp`), so the own id comes first.
3. The order table's row whose ability column has the same code. It comes after the profile because Spirit of
   Vengeance (`AEsv`) has two rows.
4. The registry row's first `orders` name.

Before step 2 existed only the order table's ability column named stock orders, and the 1.29.2 profile files give
167 of the 360 registered spells an order it does not name (`berserk`, `slow`, `heal`, `innerfire`, `cloudoffog`,
...): those were refused by string and by id while their buttons cast them (issue #462). They resolve now, the 13
toggles among them through their on and off orders. Names compare by id, so a name outside the order table answers nothing. Because the stock answers
of `G_UnitSpellForOrder` come first, a stock ability the unit has keeps its order when a Channel shares it.

The command card casts by the button's rawcode, and once the click is valid and before the cast it issues
`S_AbilityOrder`'s order through the same publishers the order natives use (`spell_issue_order`, `s_spell.c`), so
`GetIssuedOrderId` and the issued-order events see it (issue #463). Tests: `wc3_spell.channel_base_order_*`
(`t_channel_base_order.c`), `wc3_spell.profile_order_*` and `wc3_spell.button_click_*` (`t_spell_orders.c`).

### Toggle orders

A toggle answers two orders, by string and by id. `S_ToggleOrder(code, on)` (`s_skills.c`) reads them from the stock
profile, own id first and then the AbilityData `code`, as `S_AbilityOrder` does: on is `Orderon`, else `Order`; off is
`Orderoff`, else `Unorder`. 1.29.2's profiles give the 13 toggles whose order table rows name no ability:

| Toggle | On | Off | On means |
|---|---|---|---|
| `Adef` Defend | `defend` | `undefend` | its status |
| `Amdf` Magic Defense | `magicdefense` | `magicundefense` | its status (`CAbilitySimpleSpell`'s `A_TOGGLE_ON`) |
| `AEim`, `ACim` Immolation | `immolation` | `unimmolation` | its status, with the [buff its row names](ability-and-item-effects.md#the-fires-of-immolation) |
| `AEpa` Poison Arrows | `poisonarrows` (`Orderon`) | `unpoisonarrows` | its autocast (Searing Arrows' procedure) |
| `AHfa`, `ACsa` Searing Arrows | `flamingarrows` | `unflamingarrows` | its autocast |
| `ANba`, `ACbk` Black Arrow | `blackarrowon` (`Orderon`) | `blackarrowoff` | its autocast |
| `ANia` Incinerate Arrow | `incineratearrowon` (`Orderon`) | `incineratearrowoff` (see below) | its autocast |
| `Afak` Orb of Annihilation, `ANak` Quill Spray | `flamingattack` (order table, #3323) | `unflamingattack` | its autocast |
| `Asb1`-`Asb3` Submerge | `submerge` | `unsubmerge` | submerged (its own `submerge_orders` `A_ORDER`) |

The arrows' `Order` (`blackarrow`, `poisonarrowstarg`, `incineratearrow`) is their one-shot attack at a target
([Arrow target orders](#arrow-target-orders)). 1.29.2's `ANia` gives `incineratearrowon` as its `Orderoff` too; retail numbers every pair's off
order one after its on (852177 `immolation`, 852178 `unimmolation`), so `S_ToggleOrder` takes the next id's,
`incineratearrowoff`, and logs it once (`HACK:`).

`unit_issueimmediateorder` (`m_unit.c`) asks `S_UnitAbilityForOrder(unit, order, true)` for a toggle the unit has
whose on or off order it is, after the spell walk, and sends that toggle `A_ORDER`. `CAbilitySimpleSpell` answers it
for every toggle procedure that delegates there, and the arrows' procedures answer it themselves; both call
`S_SpellToggleOrder` (`s_spell.c`): an order that finds the toggle that way already (`A_TOGGLE_ON`) is refused without
an event; otherwise it flips as the button does, by `A_EXECUTE` or, for the arrows, `G_SetUnitAutocast`, and is
accepted when the flip took (Immolation without its mana refuses). It replaces the unit's order and is over after its
own event ([the hold after an instant cast](instant-cast-acquire-hold.md)). Submerge keeps its own `A_ORDER` through
`submerge_orders` (`FindAbilityByOrder`), which refuses `submerge` while submerged.

`tools/parity/probes/toggle-orders-twice.j` (#3323) gave a Paladin each of 14 toggles and Heal in turn, with the orders
off, on, on, off, off. 1.29.2 answered false, true, false, true, false for all 15. `GetUnitCurrentOrder` read the order
inside its event and 0 after it. Ours took and issued the ones that change nothing, except Defend's `undefend`
([off orders as a unit goes](issued-target-order-events.md#off-orders-as-a-unit-goes), #3199).

The command card publishes the same orders: a toggle button's click (`spell_cmd`'s toggle branch) issues the on or off
order it carried out, after the flip, and a right-click on any autocast (`CMD_Autocast`, `g_commands.c`) issues its
on or off order (`healon`, `flamingarrows`). Tests: `wc3_spell.toggle_*` (`t_toggle_orders.c`). Before, all these
orders were refused and the clicks published nothing (issue #480).

### Arrow target orders

An arrow's button is a one-shot: the click opens target mode and the chosen unit takes one attack carrying the arrow,
whose mana is spent at the shot; the autocast stays as it was. Its order is the arrow's target order,
`S_ArrowTargetOrder(code)` (`s_skills.c`): the stock profile's `Order` when it is not the on order, else the order
table's row before the on order, as retail numbers each arrow's target, on and off orders in a row:

| Arrow | Target order | From |
|---|---|---|
| `ANba`, `ACbk` Black Arrow | `blackarrow` (852577) | `Order` |
| `ANia` Incinerate Arrow | `incineratearrow` (852670) | `Order` |
| `AEpa` Poison Arrows | `poisonarrowstarg` (852254) | `Order` |
| `AHfa`, `ACsa` Searing Arrows | `flamingarrowstarg` (852173) | the id before `Order`'s `flamingarrows` (`HACK:`, logged once) |
| `AHca`, `ACcw`, `ANfa` Cold Arrows | `coldarrowstarg` (852243) | the order table (see below) |
| `Afak` Orb of Annihilation, `ANak` Quill Spray | `flamingattacktarg` (852539) | the order table, as Cold Arrows (#3323) |

The arrow's procedure owns it. `S_UnitIssuedTargetOrder` sends the issuer's abilities `A_ISSUED_TARGET_ORDER` (after
the built-in target orders of `unit_issuetargetorder_now`, `m_unit.c`), and each arrow procedure answers it with
`S_SpellArrowOrder` (`s_spell.c`) and its one-shot (`S_BlackArrowIssueOrder`, `S_SearingArrowsIssueOrder`,
`S_ColdArrowsIssueOrder`, `S_IncinerateArrowIssueOrder`): its target order, compared by id, arms the shot through
`S_AttackArmOneShot` (`s_attack.c`: a `WC3_STATUS_BUFF_ONE_SHOT_ATTACK` status of the arrow's code that the launch or
the hit consumes) and orders the attack; another order is unhandled. `G_IssueUnitTargetOrder` then publishes the
issued-target-order events and keeps the arrow's order as the current one. The click (`spell_unit_target_selected`)
sends the same message with no order, so the button and the order share one path, and issues the target order once
accepted. Learned hero abilities get these messages since this fix: `unit_dispatch_authored_abilities` used to ask
`G_ActorHasSkill` for a learned rank too, which reads only the unit's list and script-added abilities.

Incinerate Arrow's click opens target mode like the other arrows (`ANia` has `SPELL_TARGET_UNIT` and is left out of
`spell_cmd`'s toggle branch); before, it flipped a toggle that has no cast and did nothing. `S_IncinerateOnHit`
consumes the armed shot whether it fires or not, as Black Arrow does. Poison Arrows (`AEpa`) runs on
`CAbilityFlamingArrows`: 1.29.2 gives it Searing Arrows' art and missile and autocast orders, while it was a status the
click toggled, firing without mana. Tests: `wc3_spell.arrow_*` (`t_arrow_target_orders.c`). Before, every target order
was refused and the clicks published nothing (issue #494).

A melee unit that a script gives an arrow takes its target order too (#3098, `tools/parity/probes/order-names.j`): one blow
carries the arrow, and the order is over with it. A Footman's 5 became 15 with Poison and Searing Arrows, at an enemy and
at a unit of one's own, and 10 with Cold Arrows. Ours refused the order without a missile. Still different: 1.29.2 takes
the order at the unit itself. Not measured: an arrow's autocast in melee.

#### Cold Arrows' class orders

1.29.2's Cold Arrows sections name no order, and retail binds 852243-852245 to the ability class, whose AbilityData
`code` is `AHca` for `AHca`, `ACcw` and `ANfa` (Frost Breath `Afrb` and Frost Attack `Afra` share the procedure but not
the code, and answer none). The order table (`g_orders.c`) is that binding: its `coldarrowstarg`, `coldarrows` and
`uncoldarrows` rows name `AHca` as their ability. `ability_class_orders` (`s_skills.c`) reads a code's rows in id order,
and where the profile names nothing they stand in for it, in retail's numbering: `S_ArrowTargetOrder` takes the first
of three, `S_ToggleOrder` the last two as on and off (Mana Flare's two rows give `manaflareon` and `manaflareoff` the
same way), and `S_AbilityOrder` the first, as before.

A table row with an ability is a spell order `G_UnitSpellForOrder` (`m_unit.c`) casts, which would flip Cold
Arrows whatever the order says. Its table walk skips a toggle whose registry row names no `orders`, so these orders
reach their owner: `unit_toggle_order` sends `A_ORDER`, which `CAbilityColdArrows` answers with
`S_SpellToggleOrder(..., true)` (the autocast, as the right-click), and the target order reaches
`A_ISSUED_TARGET_ORDER`. Mana Flare, the one other toggle the table names, keeps its registry `orders`. `AHca` and
`ACcw` take `SPELL_TARGET_UNIT` as `ANfa` does, so their click opens target mode; before, it did not.
Tests: `wc3_spell.cold_arrows_*` (`t_cold_arrow_orders.c`). Before, all three orders were refused (issue #510).

## Delegation

A concrete procedure handles only its own behavior and delegates unhandled messages to its shared parent:

Define it with `BZ_ABILITY_PROC(CAbilityHolyBolt)`, which supplies `ent`, `msg`, and `call`.
[Holy Light's implementation](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/game/skills/s_holylight.c) handles `A_VALIDATE` and
`A_EXECUTE`, reads `call->target` within those cases, and ends its switch with:

```c
default: return CAbilitySimpleSpell(ent, msg, call);
```

For simple execution, command, or item-use bodies, use the one-argument macros documented in
[Adding a New Ability](ability-implementation.md#adding-a-new-ability). They generate file-local helpers
and the public message procedure; no separate callback argument or manual function header is needed.

Delegation is based on the TFT inheritance reference. For example, `AHhb` maps to `CAbilityHolyBolt`, whose
retail parent is `CAbilitySimpleSpell`; the leaf therefore calls `CAbilitySimpleSpell` for unhandled messages.
Shared procedures are not playable registry entries and abstract retail IDs such as `AAsm` are never registered.

A handled false result is final. Dispatch must not infer “unhandled” from zero because zero is also a valid
validation rejection, inactive toggle, failed item use or level result. Only the `default` switch arm delegates.
The original `call->item` is passed through every delegation level so a shared procedure still sees the actual
rawcode and registry row.

## Shared mechanic families

Concrete ability procedures remain the owners of Warcraft-specific policy, but repeated mechanics belong in shared helpers when their contracts are identical. A family helper must take authored identity (`abilityitem_t.code` or an explicit rawcode) and policy parameters rather than infer behavior from a hard-coded ability name. Do not replace the flat procedure model with a generic runtime ability-object hierarchy.

The first shared acquisition family is `S_AutocastAcquireUnit()`. Ordinary unit-target autocast abilities supply whether they want friendly or enemy candidates, whether candidates must be wounded, and the fallback acquisition radius. The helper then performs the common live-unit scan, authored target-mask check, nearest-candidate selection, and calls `S_CastUnitTargetSpell()` so mana, cooldown, validation, spell events, and execution stay on the normal cast path. Human, Undead, and general melee spell procedures use this one implementation. Abilities with genuinely different acquisition contracts (for example Barkskin's existing-buff exclusion or Moon Well's Area/threshold rules) keep their specialized acquisition code.

The combat-aura cache in `s_hero_passives.c` is the shared resolver for authored
alias/rank, range, target masks and strongest non-stacking numeric contributions.
Endurance Aura now uses that same resolver for both movement and attack speed
instead of rescanning all entities independently in `s_move.c` and `s_attack.c`.
Its DataA/DataB real fields are already authored as fractional bonuses (for
example `0.10` for +10%), so the shared resolver returns them directly without
an additional percentage conversion. Consumers therefore receive the authored
fraction, matching the existing aura-family numeric contract. Slow Aura also uses the same cache:
cache keys declare whether a contribution comes from friendly or enemy sources,
so hostile movement/attack reductions no longer need their own entity scans. The
consumer keeps Slow Aura's 90% reduction clamp.

Corpse revival likewise has one death-state teardown primitive in `m_unit.c`.
`G_ReviveCorpse()` restores an ordinary permanent unit and reactivates food;
`G_ReviveCorpseAsSummon()` performs the same identity-preserving teardown for
temporary raised units while keeping them out of food accounting and marking the
consumed corpse unraisable/no-decay. Resurrection and Animate Dead therefore
differ in post-revival policy without duplicating decay/order cleanup.
`G_CorpseUnitLevel()` is the shared corpse-value accessor used by both the
high-level Resurrection/Animate Dead preference and Raise Dead's inverse
low-level preference; selection order remains ability-owned. Corpse-fed spells
that accept both world corpses and Meat Wagon storage use
`S_SpellCorpseTargetPosition()` for the shared storage-aware target-mask,
friendly-holder, and effective-position contract. Cannibalize also uses
`S_SpellReserveCorpse()` / `S_SpellReleaseCorpse()` for exclusive ownership of
its active corpse; nearest-vs-ranked selection and consumption policy stay in
the owning ability.

Use the same rule for future consolidation:

- unit-target projectile families share authored MissileArt, source/player/team presentation, source/target-incarnation tracking, homing movement, and projectile presentation through `S_SpawnUnitTargetSpellMissile()` plus `S_SpellProjectileOwner()` / `S_SpellProjectileTarget()`; Death Coil and Thunder/Fire Bolt keep their own impact validation and heal/damage/stun effects. The save/load suite round-trips a live shared-contract missile so owner/target generations, movement state, speed, and ability identity stay coupled;
- chain/bounce families share candidate eligibility and synchronous visited-array checks through
  `S_SpellBounceTargetAllowed()` and `S_SpellTargetVisited()`. Forked Lightning uses its caster-to-target cone
  and capped closest-target selection. Healing Wave keeps synchronous friendly healing and progression.
  In `skills/s_chain_lightning.c`, the first bolt launches at EFFECT. Until the first visit marker exists,
  the thinker strikes only the ordered unit with its captured spawn time. Later jumps search for the nearest
  unvisited target. The #1791 retail trace has EFFECT at 0.30 s and hits at 0.55, 0.80 and 1.05 s.
  Anchor the first deadline to `S_CastTime()` and advance each deadline by 250 ms. The skill hit clock
  dispatches the existing thinker between map callbacks. Waiting for the entity pass rounded the first and
  third damage events up by 50 ms. On Lost Temple, `chain-delay.j` orders the Far Seer at 0.10 s and
  reads EFFECT at 0.40 and damage at 0.65, 0.90 and 1.15 s on the Footman, Archmage and Gryphon Rider.
- relocation families share the authoritative already-resolved position commit through `S_SpellCommitRelocation()`: both `s.origin2` and `s.origin.x/y` are synchronized before FOW blocker dirtiness, relinking, and explicit position-change notification. `S_SpellRelocateUnit()` layers the standard source/destination `SpecialArt` presentation used by Mass Teleport and Way Gate; Blink reuses the commit primitive while retaining its distinct source `SpecialArt` and destination `AreaEffectArt`. Destination search/failure policy remains ability-owned. Persistent presentation whose lifetime is owned by another gameplay entity uses the symmetric `G_SpawnOwnedAbilityEffectAtPoint()` / `G_SpawnOwnedAbilityEffectTarget()` helpers plus `G_DestroyOwnedEffects()` instead of open-coding effect ownership; this includes point-space ownership such as Haunted Gold Mine ring effects as well as attached target effects. Ability-specific tags, offsets, and cleanup triggers remain local;
- channel families share channel ownership/interruption and thinker lifecycle but keep tick policy. `S_SpellChannelOwner()` resolves the captured caster incarnation for active/end/cleanup paths. Unit-target channels use `S_SpellChannelTargetThinker()` to bind `goalentity` and snapshot the target incarnation once, then `S_SpellChannelTarget()` to resolve that same incarnation during ticks/cleanup. Non-channel helpers may reuse either resolver only when they explicitly store the same save-safe token contract; spell approaches, Chain Lightning markers/thinkers, delayed Incinerate/death-AOE helpers, Land Mine, Reincarnation, Flare, timed Metamorphosis reversion, and Mass Teleport cancellation use the owner resolver, while spell approaches, Cannibalize/corpse-cargo approaches, Unsummon lookup, and Acid Bomb use the target resolver. Once a helper records `channel->owner_spawn_time` or `channel->target_spawn_time`, reads of that token should go through the resolver rather than open-code pointer/inuse/generation checks. Each ability still owns liveness, range, duration, tick, pause, damage/reveal/revival/transform, reservation, and cleanup policy;
- aura families share source/recipient reconciliation, including friendly-vs-hostile source relation, but keep the numeric modifier consumer and any final clamp;
- summon families share unit creation/timed-life ownership but keep recast, replacement and corpse policies; simple `UnitID` + DataA count + Dur summons use `S_SummonAbilityUnits()`, which records the concrete `summon_ability` on every result, while direct ability-created point summons use `S_SummonAbilityAt()` for the same identity contract. This includes wards, Inferno units, corpse-derived Carrion Beetles, Black Arrow death summons, Dark Conversion replacements, and the Pocket Factory itself. Secondary entities whose immediate gameplay owner is another summoned unit (for example Pocket Factory Clockwerks) remain on generic `S_SummonAt()`. The shared point-summon path preserves a requested location when it is clear, otherwise finds a legal point using pathing and live-unit collision; sequential summons therefore separate even when their authored origin is the same corpse or target. `S_SpellApplyTimedLife()` centralizes the non-dispellable `BTLF` lifecycle token without deciding whether a caller should create a zero-duration/permanent marker;
- corpse families share eligibility/reservation/revival primitives but keep ownership and post-revival policy. Save/load regression coverage keeps the reservation flag and owning status marker paired so a restored consuming ability cannot silently lose exclusive corpse ownership;
- reveal/vision abilities share the FOW writer but not necessarily the same lifecycle. Far Sight captures the viewing player on its independent thinker and continues until its authored duration even if the caster disappears; Flare retains the original caster incarnation and stops if that identity is no longer valid. Keep those ownership contracts separate rather than introducing a generic timed-reveal thinker; save/load coverage should preserve each contract explicitly;
- timed status families share lifecycle/presentation only when their duration and resistance semantics are identical. `S_SpellBuffId()` centralizes validation of an authored primary BuffID while each owner retains ROC/TFT fallback policy; `S_SpellHeroDuration()` and `S_SpellResistantDuration()` make the two existing duration-selection policies explicit without a mode flag. `S_SpellApplyTimedStatus()` is the presentation-neutral primitive: it applies/replaces a timed status and returns the authoritative slot so special families such as Disease Cloud, Ensnare/Web, Entangling Roots, Incinerate, Cyclone, item invisibility, Wind Walk, Militia expiry, and ability-owned timed toggles can reuse one status-write lifecycle while retaining their own payload/animation/transform policy. Skill procedures should not call `unit_addtimedstatus()` directly. Statuses that persist an applying entity use `source` plus `source_spawn_time`; later reads resolve that pair through `S_SpellStatusSource()` instead of open-coding pointer/inuse/generation checks. Disease Cloud, Entangling Roots, and Incinerate use that source-incarnation contract while retaining their own expiry and damage policy. `S_SpellApplyTimedTargetStatus()` layers standard authored TargetArt on that primitive for ordinary target buffs. `S_SpellBuffToken()` centralizes ordered comma-separated BuffID selection without deciding which token an ability wants. Simple persistent on/off statuses use `S_ToggleUnitAbilityStatus()`, while specialized toggles such as Defend retain their animation/expiry wrapper around the same status primitive.
- standard stun users share `S_SpellApplyStun()`, which owns only the retail `Bstu`/level-one status contract; each attack or spell still owns hit validation and the exact normal, Hero, or resistant duration it passes in.
- simple fixed-damage point/radius nukes may use `S_SpellDamageEnemiesInRadius()` when their existing contract is exactly “living enemy units within radius.” Ground-only, cone, authored-target-mask, capped-damage, status-bearing, and structure/destructable variants keep their own enumeration policy rather than growing flags on the helper.

Save-safe ability helper thinkers that use `channel->owner_spawn_time` only as an incarnation token also resolve that owner through `S_SpellChannelOwner()`. `S_SpellIdentityThinker()` is the non-channel constructor for that contract: it snapshots owner and optional target generations without creating gameplay-channel serial state. Pocket Factory, Graveyard/Exhume producers, Stasis Trap arming, Divine Shield expiry, and Lightning Shield use this path so an edict slot reused before a delayed tick cannot inherit the older effect. Deferred spell approaches, Chain Lightning bookkeeping, delayed Incinerate/death-AoE effects, ward arming, and channel cancellation scans use the same resolvers; identity storage does not imply channel gameplay semantics.

Prefer a small shared function with explicit parameters over a flag-heavy generic interpreter. If two abilities only look similar but differ in authored range source, target filtering, duration class, ownership, or cleanup, leave them separate until the common contract is demonstrated.

## Ownership and lifecycle

Procedures own their orders, validation, effects, state transitions, animation moves, timers, interruption,
inverse paths and cleanup. General unit and AI modules only resolve registry rows and send messages. Animation
think/end callbacks and save-registered thinker functions remain ordinary C callbacks where they represent
asynchronous lifecycle work rather than ability dispatch.

Runtime state stays on units and thinkers. Procedure identity must not be used as mutable state or as a cooldown
key: two rawcodes can intentionally share one procedure. `umove_t` stores an `abilityProc_t` only to identify the
behavior that owns a move.

`InitAbilities()` sends `A_INIT` once for each active registry row after AbilityData is loaded. The update roster
is built from `AB_UPDATE` rows and deduplicated by procedure, so shared behavior is called once per unit tick.
Registry indices are rebuilt from the registry; save/load persists IDs rather than pointers.

## Verification

Summon relocation must call `M_CheckGround()` after changing XY, before linking
and publishing summon events. Assigning terrain Z directly discards authored
flight height and bypasses water/bridge support and Swim-tag synchronization.
`wc3_spell.displaced_flying_summon_preserves_authored_altitude` creates two
flying summons at one point and checks separation and the second unit's
180-unit flight height before any scheduler tick can repair it.

At natural timed-life expiry, a stock Water Elemental loses its `BHwe` presentation buff in the death callback and
stays unhidden. Spirit Wolves and Mirror Images retain their visibility during the death callback, then disappear
before the next poll (#1792, 1.29.2 hero-effect probes). The explosion used to hide a wolf before the queued
events ran. `S_ExpireTimedLife` runs them with the original visibility and rechecks the handle before hiding it.
The wolf stays readable for about 1.8 s. `wc3_summon_expiry.*` and `wc3_summon_death_reads.*` cover natural expiry.
Scripted kills and explicit cancellation go through `KillUnit` separately.
In `python3 tools/oww.py parity tools/parity/probes/summon-controls.j --record`,
`KillUnit` runs three seconds after the orders. Both wolves and all three split spirits
were hidden with zero life in their death callbacks, on return and at the first 0.2 s poll.
The first invalid reads were poll 9 for wolves and 13 for spirits. `S_KeepSummonCorpse`
sets their removal timers. The split controller must leave those timers running
when the last spirit dies. Test with `wc3_script_summon_death.*`.

The procedure conversion is covered by game tests for direct registry metadata, shared-procedure aliases,
Holy Bolt validation/execution, command dispatch, item charge consumption, autocast state, ability membership
and levels, persistent updates, animation ownership and save-safe rawcode identity. Run:

```sh
make openwarcraft3-tests
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_spell.*'
python3 tools/wc3_ability_class_audit.py --format=coverage
python3 -m unittest tests/test_check_wc3_ability_registry.py
make test
```
