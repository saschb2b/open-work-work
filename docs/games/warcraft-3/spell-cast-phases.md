# Spell cast phases

A spell cast in Warcraft III is not one moment. The caster turns to its target, waits out its cast point, the
spell takes effect, and the caster holds its backswing. This page holds what 1.29.2 does in each phase, as
measured, and how `skills/s_spell.c` reproduces it, with the [trigger events](#trigger-events) each phase fires.
Repairing, loading and unloading raise the same events ([work spell events](work-spell-events.md)).

## Measured in 1.29.2

The Tauren Chieftain's War Stomp ordered at 1.000 s fired EFFECT at 1.470 and FINISH and ENDCAST at
2.270 on 1.29.2 (#2316). A separate elapsed timer in `tools/parity/probes/instant-cast-order.j`'s scene
confirmed the authored 0.47 s cast point and 0.8 s backswing. The 0.1 s counter still reads 14 and 22.
For deadlines inside a simulation frame, `s_hit_clock.c` interleaves cast thinkers with map timers.
The backswing starts at the effect's deadline. A timer that interrupts or pauses the caster before that
deadline invalidates the pending step. Frame-boundary casts stay in the entity pass.

Measured with JASS probe maps in the retail 1.29.2 game. Each map logs every spell event, the caster's facing, mana
and current order every 0.02 s (`PreloadGenEnd`), the method of
[pathing footprints](pathing-footprint.md#measured-in-1292).

| Phase | What 1.29.2 does |
|---|---|
| Turn | A caster facing away from its target turns at its `turnRate`, which is radians per 0.03 s movement update. The cast starts on the update that brings its facing within **11.7 degrees** of the target: 11.6 degrees cast at once and 11.8 turned first. The tolerance was the same at turn rates 0.3, 0.5 and 0.6. It is not the attack's half angle. A caster already within it starts inside the order call. |
| Cast point | The effect comes the caster's `castpt` after the cast starts: Paladin 0.5 s, Archmage 0.3 s, Mountain King and Lich 0.4 s. A caster still outside the tolerance keeps turning meanwhile. Blink waits its own `Dur1` instead ([Blink](#blink)). |
| Effect | The `SPELL_EFFECT` triggers run, then the mana is spent and the cooldown starts and the effect lands, not at the order ([what an EFFECT trigger sees](#what-an-effect-trigger-sees-and-does)). |
| Backswing | The order stays the spell's for the caster's `castbsw` after the effect: Paladin 1.67 s, Mountain King 0.5 s, Lich 1.1 s. Then the caster stands and its order is 0. |
| A stop or a new order in the cast point | No effect, no mana spent. |
| A new order in the backswing | Cuts it: the unit moves at once. |
| A channel | No backswing after the channel. |
| A target out of range | The caster walks into [range](#how-far-a-spell-reaches), then turns, waits its cast point and holds its backswing. |

The timings are the unit's `UnitWeapons.slk` columns (`castpt`, `castbsw`) in The Frozen Throne and its
`UnitData.slk` columns in Reign of Chaos. Units without them in TFT's table (Sorceress, Dryad, Necromancer) fall
back to `UnitData.slk`.

`GetUnitFacing` does not show the facing the cast waits for: it reports an eased, visual facing that trails the
unit's own. A Priest's Heal fired `SPELL_CHANNEL` 0.15 s after the order while `GetUnitFacing` still read 46
degrees off; the 11.7 degree tolerance holds for the facing the unit turns, not the one it reports.

### How far a spell reaches

**A spell at a unit counts its range from edge to edge, a spell at a point from the caster's centre.**
`tools/parity/probes/spell-reach.j` ([#3176](https://github.com/saschb2b/open-work-work/issues/3176)) walked casters in and read
the distance between the centres as the cast began, here less the spell's range:

| At a unit | Past the range | At a point | Past the range |
|---|---|---|---|
| Holy Light at a Knight, Sleep, Slow at a Tauren | 57, 58, 57 | Blizzard | -2 |
| Storm Bolt at a Footman, at a Kodo Beast | 63, 80 | Flame Strike | -3 |
| Mana Burn, the Wand of Lightning Shield | 41, 59 | Silence | -2 |
| Devour, a Kodo Beast at a Footman | 74 | | |

The walk goes on until the step that brings the caster in, so each reads up to a step less than the two collision sizes.
`S_SpellTargetInRange` (`skills/s_spell.c`) adds both to the range; it used to take the centres for every spell but
those a computer player's caster aimed. A drain's leash still counts the centres. Test:
`games/warcraft-3/game/tests/t_spell_unit_reach.c`.

### Trigger events

Avatar and Mirror Image end at the effect with just `SPELL_ENDCAST`. In the 1.29.2
`hero-effects-human.j` and `hero-effects-orc.j` probes (#1709), mana was spent but
the cooldown still read zero there. For these two unit spells, `spell_commit`
leaves the timer to `spell_end_before_cooldown`, which runs the triggers before
starting it. Divine Shield keeps its usual FINISH and cooldown at ENDCAST.
Test both cast paths with `python3 tools/oww.py test wc3-engine 'wc3_spell_end_state.*'`.

Measured with Divine Shield (instant), Storm Bolt (cast point and backswing) and Blizzard (a channel), Blizzard once
run out and once stopped:

| When | Events | Target they name |
|---|---|---|
| The cast begins: the caster faces its target, its cast point starts | `SPELL_CHANNEL`, then `SPELL_CAST` | the unit or point |
| The cast point ends | `SPELL_EFFECT` | the unit or point |
| The backswing ends, or the channel runs out (Blizzard 6 s after its effect, no backswing) | `SPELL_FINISH`, then `SPELL_ENDCAST` | none: `GetSpellTargetUnit` is null, the point is (0, 0) |
| A stop, a new order or a stun after the cast began, in the cast point, the backswing or the channel | `SPELL_ENDCAST` alone, at once | still the unit or point |
| `RemoveUnit` on a channelling caster | `SPELL_ENDCAST` alone, inside the call | still the unit or point |
| An instant spell (Divine Shield) | all five inside its order, whose id `GetUnitCurrentOrder` still reads at the last | nobody |
| A spell with no target | all five on its phases, as above | its caster or nobody, by the spell, on every event, the end's too |

**A spell with no target names its caster or nobody**, by its ability class. `tools/parity/probes/spell-target-self.j`
([#3282](https://github.com/saschb2b/open-work-work/issues/3282)) recorded these on 1.29.2:

| Names | Spells |
|---|---|
| its caster | Thunder Clap, Slam, War Stomp, Resurrection, Animate Dead, Locust Swarm, Fan of Knives, Big Bad Voodoo, Storm Earth And Fire, Mana Shield, Mana Flare, Taunt, Battle Roar, Frenzy, Replenish, Essence of Blight, Spirit Touch, Dismount |
| nobody | the summons (Water Elemental, Watery Minion, Lava Spawn, Phoenix, Feral Spirit, Spirit Beast, Misha, Bear, Quilbeast, Hawk, Vengeance, Scout) and Mirror Image; Avatar, Divine Shield, Wind Walk, Bladestorm, Immolation, Berserk; the forms (Metamorphosis, Chemical Rage, Robo-Goblin, Bear, Storm Crow, Stone, the Crypt Fiend's Burrow); Roar, Howl of Terror, Starfall, Tranquility |

A no-target Channel (`ANcl`) names its caster (#1657). The Meat Wagon's Drop All Corpses
([its orders](exhume-corpses.md#the-wagons-orders)) and the Orc Burrow's Battle Stations and Stand Down name nobody.
`spell_names_nobody` (`s_spell.c`) lists the classes that name nobody; a spell not measured, such as Submerge, names its
caster. Berserk and Frenzy share a class here and differ there. Ours named the caster for nearly all of them, so a
trigger that acts on the spell's target hit him. Test: `games/warcraft-3/game/tests/t_spell_target_none.c`.

An instant spell's FINISH and ENDCAST read 0 as the current order here, because the caster stood before they were
raised. `spell_cast_now` now runs them first and stands the caster after, unless a trigger gave another order.

An item used without a target raises all five as well, under its slot's order, and names its user; Mechanical Critter
and Moonstone name nobody ([an item without a target](script-item-use.md#an-item-without-a-target)).

Still open from the same recording: Raise Dead and Cannibalize name another unit until their effect
([#3292](https://github.com/saschb2b/open-work-work/issues/3292)).

**Every event of such a cast reads the cast's order, the last one too.** `tools/parity/probes/spell-end-moments.j`
([#3293](https://github.com/saschb2b/open-work-work/issues/3293)) on 1.29.2, times after the order:

| Spell | End | `GetUnitCurrentOrder` |
|---|---|---|
| Bladestorm | `FINISH`, `ENDCAST` inside the call | `whirlwind`, then 0 |
| Avatar, the campaign's (`ANav`) too | `ENDCAST` alone inside the call | `avatar`, then 0 |
| Mirror Image | `ENDCAST` alone at the effect, 0.30 s | `mirrorimage`, then 0; `stop` in its own event as he lands |
| Storm Crow Form, Stone Form and Burrow, both ways | `FINISH`, `ENDCAST` at the [end of the form's time](#when-a-unit-morph-changes-type) | the form's order, then 0 |
| Mana Flare | `FINISH`, `ENDCAST` as its buff ends, 30 s after the effect | `manaflareon`, then 0 ([its stop and off order](mana-flare.md#its-order)) |
| Potion of Anti-magic (`AIxs`) | all five inside the call | [its slot's order](script-item-use.md#an-item-without-a-target) |

Ours ended the order before the last events in all of them, raised Mana Flare's `ENDCAST` 30 s early and gave the
potion's drink no events. Test: `games/warcraft-3/game/tests/t_spell_end_moments.c`.

Each event fires in its player form (`EVENT_PLAYER_UNIT_SPELL_*`) and then its unit form (`EVENT_UNIT_SPELL_*`),
whichever trigger was registered first. A cast cut before it began (while walking or turning) fires none.

**A unit target names a point too** (`tools/parity/probes/spell-target-xy.j`, issue #1485). `GetSpellTargetX/Y` and
`GetSpellTargetLoc` of a spell ordered at a unit read where that unit stood when the cast began, at CHANNEL. They
keep reading it through CAST, EFFECT and a cut ENDCAST. Storm Bolt at a Footman walking east read (0, -400) at
EFFECT while the Footman stood at (107, -397). The natural end's FINISH and ENDCAST read (0, 0).

How the engine keeps it:

- `spellTarget_t` carries `point` beside `entity`.
- `spell_cast_think` copies the goal unit's position into the cast thinker's origin as the cast begins.
- `spell_effect_due` hands that position to EFFECT, or the unit's current position for a cast that takes effect inside
  its order.
- `spell_begin_channel` keeps it in `channel_t.point`, with `has_point` still false.

Arrows (`s_arrow_cast.c`) name no point; retail's is not measured. A spell ordered at a tree names the tree's position
(`spell_cast_target`), inferred and not measured. Test: `wc3_spell_target_xy.*`.

### Summon events

`EVENT_PLAYER_UNIT_SUMMON` (`GetSummoningUnit` the caster, `GetSummonedUnit` the unit) is not fired by every spell
that makes a unit. `tools/parity/probes/summon-events.j` (#1379) cast each spell by script from idle:

| Spell | SUMMON |
|---|---|
| Resurrection over 3 corpses | 3, one per revived Footman, in the tick of EFFECT (0.50 s) |
| Phoenix | 1, in the tick of EFFECT |
| Animate Dead over 3 corpses | 3, one per raised Footman, in the tick of EFFECT (0.45 s) |
| Locust Swarm | none, for any Locust |
| Pocket Factory | none, for the factory or its Clockwerk Goblins over 15 s |

`S_SummonAt` and `S_SummonAbilityAt` publish SUMMON (`G_PublishSummonEvents`); `S_SummonQuietAt` and
`S_SummonAbilityQuietAt` make the same unit without it, for the Locusts and the factory. Resurrection, Animate Dead
(`s_requested_abilities.c`) and Phoenix (`s_phoenix.c`) publish it for each unit they bring. Test:
`games/warcraft-3/game/tests/t_summon_events.c`.

A spell that makes several units tells of each before it makes the next: a region's enter event, then SUMMON, then the
second unit's two (a figurine in `enter-ways.j`, Feral Spirit in `joins2.j`,
[#3078](https://github.com/saschb2b/open-work-work/issues/3078)). Ours made them all first, so the triggers of the first
found the others there. Each maker calls `G_RunEventsNow` after a unit (`s_summon.c`, `s_item.c`,
`raise_dead_spawn_group`). Test: `wc3_figurine_events.*`.

### Triggers in the frame they fire

The frame runs its event pass (`G_RunEvents`) before its entity pass (`G_RunEntities`, `g_main.c`). An event a cast
thinker publishes in the entity pass therefore reached its triggers on the next frame's pass, 0.1 s after 1.29.2
ran them (#1496). Storm Bolt's FINISH and ENDCAST read 1.00 s for retail's 0.90, and Resurrection's SUMMON 0.60 s
for 0.50. The fix uses `G_RunEventsNow`, as EFFECT already did:

| Where | What runs now |
|---|---|
| `spell_cast_end` | FINISH and ENDCAST at a backswing's end, under the cast's order. The caster stands only if a trigger left it that order, alive and not removed |
| `S_SpellEndChannel` | FINISH and ENDCAST of a channel that ran out, after its thinker is freed |
| `spell_cast_after` | whatever the effect published, SUMMON included, in the effect's frame |

Test: `wc3_finish_trigger_frame.*` (includes a FINISH trigger that orders the caster on and one that removes it).

### An order that cuts a cast

`tools/parity/probes/cut-cast-orders.j` (#3278) gave a Mountain King and an Archmage 16 second orders in the cast
point, the backswing and the channel of a spell. 1.29.2 treats the three phases alike:

- An order it takes raises `ENDCAST` first, still naming the cast's target and with the spell's order still current.
  Then comes the order's own event. This holds for stop, hold position, move, smart, attack, patrol, follow and another
  spell.
- An order it refuses, such as a spell the caster lacks, cuts nothing.
- `KillUnit` raises `ENDCAST` under the spell's order, then the death event under order 0. `RemoveUnit` raises it inside
  the call.

Ours left a cast in its cast point or backswing to its thinker, which raised `ENDCAST` on the next frame, after the new
order's event. `G_CutChannelForOrder` (`s_channel_end.c`) now ends it where an order is accepted, as it already did for
a channel. The item orders do the same, unmeasured.

`tools/parity/probes/recast-orders.j` gave the caster the order of the spell it was already at:

| When | The native answers | What happens |
|---|---|---|
| While it walks or turns | true | an order event, and the new target is taken |
| From `CHANNEL` to the end of the backswing | true, or false while the spell cools down | nothing: no event, and the first cast goes on at its first target |
| Thunder Clap in its cast point, Blizzard in its channel | false | nothing |

Ours began the cast anew, so a second click held the spell up. `S_SpellOrderedAgain` (`s_spell.c`) answers now, for
scripts and clicks. Drop All Corpses, Battle Stations and Stand Down answer true (`S_OrderCastGoesOn`).

```sh
python3 tools/oww.py test wc3-engine 'wc3_cut_cast_orders.*'
python3 tools/oww.py parity cut-cast-orders
python3 tools/oww.py parity recast-orders
```

### What an EFFECT trigger sees and does

The `SPELL_EFFECT` handlers run before anything of the effect happens, then the mana is spent. Measured with
`GetUnitState(UNIT_STATE_MANA)`, `BlzGetUnitAbilityCooldownRemaining`, the caster's `BHds` level and the target's
life read inside the handlers (probe maps `e643*.j`):

| Case | At `SPELL_EFFECT` | After the handlers |
|---|---|---|
| Divine Shield (instant) | 300 mana, cooldown 0, no `BHds` | 275 mana, 35 s cooldown, `BHds` |
| Holy Light (cast point) | 300 mana, cooldown 0, the target at 100 life | 235 mana, the target at 300 |
| Storm Bolt | 270 mana, cooldown 0 | 195 mana, 8.5 s cooldown |
| A handler sets the caster's mana to 10 | | 0 mana (not below, not refused); the effect and the cooldown happen |
| A handler kills the caster (Divine Shield, Holy Light) | | `ENDCAST` alone at once; the mana is spent; no effect, no cooldown; the order native still returned true |
| A handler stops a cast-point caster (Holy Light, Blizzard) | | `ENDCAST` alone inside the stop; the mana is spent; no effect, no cooldown |
| A handler stops an instant caster (Divine Shield) | | `ENDCAST` alone inside the stop; the mana is spent, the shield and the cooldown happen |
| A handler removes Storm Bolt's target | | the mana is spent and the cooldown starts |

The engine does the same ([#643](https://github.com/saschb2b/open-work-work/issues/643)): `spell_effect_due`
(`s_spell.c`) publishes `SPELL_EFFECT` and runs the queued triggers at once through `G_RunEventsNow` (`g_events.c`),
which dispatches the queue in order with each trigger's actions run inside the dispatch
(`jass_calltriggerevent_now`), so earlier queued events, an instant spell's `CHANNEL` and `CAST`, still come first.
It works from inside another trigger's action too (a spell cast by a trigger) and stops nesting at 16 casts deep.
Then `spell_pay` spends the cost down to 0, and the cast goes on to its cooldown (`spell_commit`) and its effect
unless the caster died or was removed, or, for a cast-point cast (`spell_effect_cast`, the resolving thinker), the
caster left its cast pose or goal; such a cast ends with `ENDCAST` alone and the order stays taken (`SPELL_CUT`). A
unit target a handler removed, or killed when the spell does not take the dead, gets no `A_EXECUTE`; the cooldown
still starts (the killed target is not measured).

### Instant spells

Some spells take effect inside the order call, with no turn and no cast point, whatever the caster's `castpt`:

| Spell | Cast point | Backswing |
|---|---|---|
| Divine Shield, Wind Walk, Berserk, Avatar, Bladestorm | none | none |
| Fan of Knives | none | the Warden's `castbsw`, 0.83 s |
| Every item use (potions, scrolls, wands, targeted or not); one at a point or a unit turns first ([item turn](#an-items-turn)) | none | none |
| Immolation, Mana Shield, Defend (toggles) | none | none |

Nothing in the data marks a spell instant: it belongs to the ability class. Of the instant spells, only Fan of
Knives names a cast animation in its profile (`Animnames=spell,slam`), and it is the one with a backswing; this
engine takes that as the rule for the backswing of an instant spell. Thunder Clap, War Stomp, Mirror Image, Feral
Spirit, Water Elemental, Blink, Impale, Breath of Fire, Roar, Silence, Sleep and Holy Light all had their cast point.
Taunt has one of 0 s from the Mountain Giant's `castpt` and a 3 s backswing. Mirror Image has no backswing: its
effect hides the Blademaster and ends his order, which cuts the cast, `ENDCAST` alone with no `FINISH`
([Mirror Image timing](illusions.md#mirror-image-timing)).

An instant spell still replaces the caster's order: a walking Paladin stopped when he cast Divine Shield, as did
every instant caster measured. Afterwards the caster acquires nothing until its next ordinary order
([the hold after an instant cast](instant-cast-acquire-hold.md)).

### An item's turn

An item's use at a point or a unit has no cast point, but its caster turns to the target first
(`tools/parity/probes/item-use-order.j`, issue #1563). A Paladin facing east, ordered by `UnitUseItemPoint` and
`UnitUseItemTarget`, fired its use's CAST, EFFECT and ENDCAST on one frame:

| Use | 1.29.2 | Engine |
|---|---|---|
| Flare Gun at a point 300 south (90 degrees off), slot 1 or 3 | 0.11 s | 0.10 s |
| Goblin Land Mines at a point 200 south, a walk into range | 0.41 s | 0.40 s |
| Same walk starting facing south | 0.38 s | 0.40 s |
| Wand of Illusion on a Footman ahead | 0.00 s | 0.00 s |
| Potion of Healing | 0.00 s | 0.00 s |

`python3 tools/oww.py parity tools/parity/probes/item-use-order.j --record` samples both walks every 10 ms.
At 1.00 s the Paladin's turn rate is 0.6 radians per update and PropWindow is 1.047 radians. Facing
south, the Paladin starts walking at 1.02 and covers 23.20 by 1.10. Facing east, the first update turns
the Paladin into the window. Walking starts at 1.05 and covers 13.91 south by 1.10. The drawn facing
lags the walk. The engine covers 23.20 and 14.50 in the first tick, down from 29 in the order frame.

`S_SpellIsItemApproach` identifies the point item's own approach thinker. Move uses the same turn timing
as [a transport approaching a passenger](transport-script-orders.md) and waits for the first movement
update even when already facing the point. Unit targets and ordinary casts keep their own approach rules.
The general first-step difference remains [#1491](https://github.com/saschb2b/open-work-work/issues/1491).
The exact cast tolerance for an item and a unit target behind the caster remain unmeasured.
Tests in `wc3_item_walk_turn.*` check first-step distance and the frame that spends a charge.

How the engine does it: `spell_cast_faces` (`s_spell.c`) no longer lets an item's cast face anything, so the cast
thinker turns the caster as it turns a spell's caster. A turn starts the frame after it begins: `spell_cast_start`
keeps the turn's first frame in `channel_t.phase_end`, and `spell_cast_think` turns only after it. A script's order
runs before `G_RunEntities`, so the thinker turned a whole frame in the order's frame, and a 90 degree turn cost
nothing. Test: `wc3_item_cast_turn.*`.

Lighting Immolation or Mana Shield is such a cast (issue #1381; `build/retail/heroprobe.py nightelf` round 7 and
`neutral` round 9). `immolation` and `manashieldon` fired CHANNEL, CAST, EFFECT, FINISH and ENDCAST inside the order
call. FINISH already read the cost spent and Mana Shield's 10 s cooldown running; Immolation has none. A walking
hero stopped, the order read nothing right after the call, and a hero still in another spell's cast point lost that
cast (its ENDCAST before the toggle's events). Before, the engine turned the toggle on with no cast: no event, no
cooldown, Mana Shield for free, and the order stayed current. Now both rows carry `AB_INSTANT`. Their on order, while
the toggle is off, goes to `unit_immediate_spell_order` (`unit_instant_toggle_on` in `m_unit.c`), and so does the
button's click (`spell_cmd`). Immolation's effect no longer pays its own cost. Off orders, an on order while the toggle
is on, and Defend's orders stay plain toggles (unmeasured). Test: `wc3_instant_toggle_events.*`. heroprobe's round 6
(`fire ok=0`) is Mana Burn's, whose order failed. Its mid-cast hero lit Immolation as its other spell, with the
same five events.

Its order is also over when the order call returns: `GetUnitCurrentOrder` read nothing right after
`IssueImmediateOrder` for Avatar, Wind Walk and Bladestorm, and nothing 3 s later, though Bladestorm spins on for 5 s
(hero probes, issue #1378). The engine publishes a targetless cast's order after the cast ran, so
`unit_immediate_spell_order` (`m_unit.c`) ends it at once unless the cast is still in its cast point, backswing or
channel. Test: `games/warcraft-3/game/tests/t_instant_order_ends.c`.

### Morphs

Metamorphosis, Robo-Goblin, Chemical Rage and Bear Form take effect at the order, the caster's `castpt` skipped, and
hold the order to the end of their row's `Dur`, the morph's time (issues #1382, #1383). Measured with
`build/retail/morph.j` (not committed): a Demon Hunter, a Tinker, an Alchemist and a Druid of the Claw, ordered by script
from standing, fired `CHANNEL`, `CAST` and `EFFECT` at the order, and `GetUnitCurrentOrder` read the spell's order
until the end:

| Morph | Ends after | End events |
|---|---|---|
| Metamorphosis (`AEme`, `Dur` 1.5) | 1.5 s | `FINISH`, `ENDCAST` |
| Robo-Goblin (`ANrg`, 1.5) | 1.5 s | `FINISH`, `ENDCAST` |
| Chemical Rage (`ANcr`, 0.35) | 0.35 s | `ENDCAST` alone |
| Bear Form (`Abrf`, 1.45) | 1.45 s | `FINISH`, `ENDCAST` |

Then the order was over. A `move` ordered 0.2 s in returned true but was issued only at the end, on the frame of
`ENDCAST`; the morph was not cut.

The engine: `S_SpellMorphMs` (`s_spell.c`) gives these classes (`CAbilityMetamorphosis`,
`CAbilityRoboGoblin`) no cast point and a hold of `Dur`. After the effect the cast thinker enters `CAST_HOLD`, which ends
on time whatever the caster does (its Morph move may run out first), fires the end events and ends the order;
`unit_stand` keeps a held caster's order (`S_SpellIsHeld`). A new cast during the hold cuts it with `ENDCAST` alone.
Test: `games/warcraft-3/game/tests/t_morph_cast_hold.c`.

#### Orders given during a morph

`tools/parity/probes/morph-order-wait.j` (#1474) gave four Demon Hunters on Metamorphosis and four Druids on Bear Form a
point order 400 south, 0.2 s into the morph. Retail 1.29.2:

| Order | `IssuePointOrder` | Issued | Moved |
|---|---|---|---|
| `move`, `attack` (attack-move), `patrol` | true | on the frame of the morph's `ENDCAST` (1.45 s, 1.50 s) | from then on |
| `smart` | false, as at any ground point (#1532) | the same | the same |

Until then `GetUnitCurrentOrder` read the morph's order, also in the `FINISH` and `ENDCAST` triggers. A `stop` waits
too: ordered 0.3 s into `ravenform` it returned true, and its event came behind `ENDCAST` at 0.60 s
(`spell-end-moments.j`, #3293; `S_StopWaits`). Not measured: `attackground`, target orders, a second spell (the engine
cuts the hold with it), and a player's click, which reaches the same `unit_issue_point_order`.

The engine: `unit_issue_point_order` (`m_unit.c`) queues one of those four orders while `S_SpellIsHeld`, unpublished,
and `G_UnitStartNextQueuedOrder` keeps a held unit's queue shut. `spell_hold_end` counts the queued orders before
the end, runs `FINISH` and `ENDCAST` under the morph's order, ends that order, then starts the queued one
(`G_UnitIssueHeldOrder`, unless the stand at the end already did), and starting it fires its issued-order event
([#1988](order-queue.md#queued-orders-fire-their-event-when-they-start)); its triggers run in that frame. A trigger at the end that gives its own order wins. Test: `games/warcraft-3/game/tests/t_morph_order_wait.c`.

#### The order back

1.29.2 took `unbearform` and `unstoneform` 14 s after `bearform` and `stoneform` (`IssueImmediateOrder` returned true)
and turned the Druid of the Claw and the Gargoyle back (#1671, the discovery sweep's `unit-morphs.j`). The engine
refused both. Bear Form's registry row (`s_skills.c`) named no orders, so `unbearform` found no spell; it names
`bearform` and `unbearform` now, and the cast turns the unit to whichever form it is not in. Stone Form's order back
failed on the 30 s cooldown its entry had started; see [Stone Form's cooldown](stone-form.md#cooldown). How long the
morph takes is below. Test: `games/warcraft-3/game/tests/t_morph_back.c`.

An order for the form the unit already has is refused and raises nothing: `unburrow` on a standing Fiend, `ravenform` on
a crow, `unstoneform`, `unbearform` (`spell-end-moments.j`, #3293). `spell_form_kept` asks for it. Ours turned the
unit to its other form, or took the order as done.

#### When a unit morph changes type

1.29.2 kept a morphing unit's old type until the morph's end (#1670; the discovery sweep's `unit-morphs.j`, run from
`build/tmp/` with `tools/oww.py parity ... --record`, `GetUnitTypeId` read every 0.1 s after `IssueImmediateOrder`).
The effect fired at the order both ways; none of these waited the unit's `castpt` (the Stone Form Gargoyle's is 0.5 s):

| Order | Rule | Time | Seen by the 0.1 s reads |
|---|---|---|---|
| `bearform`, `unbearform`, `burrow`, `unburrow` | `Dur` | 1.45 s | 1.5 s |
| `corporealform`, `uncorporealform` | `Dur` | 0.7 s | 0.8 s |
| `submerge`, `unsubmerge` (#3213, read every 0.05 s) | `Dur` | 0.6 to 0.7 s | 0.65 to 0.75 s |
| `stoneform` (a landing) | `DataD` + `Dur` | 1.0 s | 1.1 s |
| `unstoneform`, `ravenform` (takeoffs) | none; the order ends after `Dur`, 0.5 and 0.6 s | 0 | 0.1 s |
| `avengerform` (a takeoff, [Destroyer Form](obsidian-statue-destroyer.md#the-forms-order), #3323) | none; the order ends after `Dur`, 1.1 s | 0 | inside the order |
| `unravenform` (a landing) | `DataD` + `Dur` | 1.6 s | 1.7 s |

A landing is a flying form (`movetp` `fly`) turning into one that is not, a takeoff the reverse.
`S_SpellMorphMs` (`s_spell.c`) gives these forms that time and no cast point. A takeoff turns at once and keeps its
order for `Dur` (`spell_rise_ms`, phase `CAST_RISE`, #3293): `FINISH` and `ENDCAST` come then (`ENDCAST` alone for
Destroyer Form), and orders wait as in any morph. Either hold starts ahead of the effect (`spell_hold_start`), because
the new form's stand would end the order. The landings' `A_EXECUTE` plays the morph clip and keeps the type;
`spell_hold_end` sends `A_MORPH_END` and the ability turns the unit there (`bear_form_turn`, `crypt_fiend_burrow_turn`,
`submerge_turn`, `stone_form_execute`, `raven_form_turn`). A death during the hold leaves the old form; orders wait for the hold (above). A row with no `Dur` turns the unit at
`A_EXECUTE`. The Crypt Fiend's 1.0 s clips end before its type changes, so each direction's clip end stands it in the
form it is becoming. Every unit morph ends on the timer clock after
tied timers, before regeneration can round the [trained mana](research-and-upgrades.md) in the wrong form (#1890, and
#3293 for the rest: Burrow's 1.45 s ended with the frame at 1.5 s). Storm Crow
Form became a cast for this ([Raven Form orders](unit-animation-properties.md#raven-form-orders)). The computer's Druids of the Claw count a
mate on its `bearform` order as already turning (`ai_cast_bear`). Test: `games/warcraft-3/game/tests/t_morph_time.c`.

#### When a Hero morph changes type

The Hero morphs do the same (#1830). `tools/parity/probes/hero-morphs.j` records level 10 Heroes ordered at 1 s,
read every 0.1 s, with `--record`:

| Morph | Form, buff and bonuses | Way back |
|---|---|---|
| Metamorphosis (`AEme`) | `Dur` 1.5 s after the effect (t=26) | `HeroDur` 60 s after the form: `EFFECT` (t=625), buff gone; type back `Dur` later (t=641) |
| Chemical Rage (`ANcr`) | `Dur` 0.35 s (t=14) | `HeroDur` 15 s after the form: `EFFECT` (t=163), buff gone |
| Robo-Goblin (`ANrg`) | `Dur` 1.5 s (t=26) | by order (`unrobogoblin`, #2023) |

The way back's `EFFECT` is free: mana and cooldown are untouched, and no `CHANNEL`, `CAST`, `FINISH` or `ENDCAST`
comes with it. `spell_hero_morph` (`s_spell.c`) has `spell_hold_end` send these `A_MORPH_END` too.
- `metamorphosis_take` (`s_requested_abilities.c`) and `tinker_robo_toggle` (`s_tinker.c`) turn the Hero there.
- `morph_end` runs the way back in two steps. At `HeroDur` it publishes `S_SpellPublishEffect` and drops the buff.
  At `freetime` (`Dur` later) it turns the Hero back.
- Chemical Rage (#2193) uses the cast clock for both holds and the free return. `S_CastFrameDeadline`
  reads the initial hold's `phase_end`, then the return thinker's `spawn_time` and `freetime`. The timer pass
  runs fractional deadlines before later map timers. Frame boundaries keep their usual entity order.
  An order at 1.030 s ends at 1.380 s and returns at 16.380 s, with normal form due at 16.730 s.
  ENDCAST sees the alternate form and the original order before the buff appears. The free EFFECT sees
  the alternate form without the buff. See `wc3_rage_clock.*` and `tools/parity/probes/rage-clock.j`.
- Whether orders wait during the way back's `Dur` is not measured; they don't here.

What the Hero keeps across the morph (its own armor and life, plus the ability's bonus) and `Aatk` are the rest of
#1830. Test: `games/warcraft-3/game/tests/t_hero_morph_revert.c`.

### Hex and Polymorph

Hex (`CAbilityHex`: `AOhx`, `ANhx`, `AChx`) and Polymorph (`CAbilityPolymorph`: `Aply`, `ACpy`) have no cast point
but keep the caster's whole `castbsw`, unlike the instant spells above; neither profile names a cast animation
(issue #1377). Measured with `build/retail/hexpoly.j`: a level 10 Shadow Hunter (`castpt` 0.3, `castbsw` 1.07) and a
Sorceress (0.45, 1.08), ordered by script at paused Footmen 250 in front, fired `CHANNEL`, `CAST` and `EFFECT` at the
order and `FINISH` and `ENDCAST` 1.07 s and 1.09 s later. In the hero probe, a Shadow Hunter that first had to face
its target still turned (`EFFECT` 0.21 s after the order), so these are not instant spells. Serpent Ward from the same
hero waited the 0.3 s. The engine: `spell_cast_ms` returns no cast point for the two classes. Test:
`games/warcraft-3/game/tests/t_hex_cast_point.c`. Decouple (`couple-orders.j`) and the Replenish spells `Arpb`, `Arpl`
and `Arpm` (`spell-order-targets.j`, `heal-steps.j`, #3099) skip the cast point in the same way.

### Blink

Blink's cast point is the ability's `Dur1`, not its caster's `castpt`. Measured with Wardens (`castpt` 0.5,
`castbsw` 0.83) blinking 400 to the east or west (probe map `blink.j`):

| Case | `SPELL_CHANNEL` | `SPELL_EFFECT` and the move | `SPELL_FINISH` |
|---|---|---|---|
| Facing the point, stock `AEbl` (`Dur1` 0.33) | at the order | 0.336 s later | 0.828 s after the effect |
| Facing away | 0.25 s after the order, once turned | 0.336 s after `CHANNEL` | 0.828 s after the effect |
| A map's Blink with `Dur1` 0.8 | at the order | 0.805 s later | 0.828 s after the effect |

`HeroDur1` is 0 in the stock rows; Dur1 is 0.33 at every level of `AEbl`, the Beastmaster's bear's `ANbl` and the
item's `AIbk` (an item's use has no cast point, unmeasured for this one). The engine: `spell_cast_ms` (`s_spell.c`)
returns `Dur1` at the caster's level as the cast point of every `CAbilityBlink`; the backswing stays the caster's.
Test: `games/warcraft-3/game/tests/t_blink_delay.c`.

### Channel options

Channel (`ANcl`), the base custom maps build dummy and trigger spells on, has options that change its cast. Measured
with custom Channels (`maptool -objects`) on Paladins, a no-target Channel with a 3 s follow-through ordered by its
Base Order ID, and unit-target ones cast at a spell-immune Footman (`ACmi`) and a banished (ethereal) one:

| Option | 1.29.2 |
|---|---|
| Disable Other Abilities (DataE, `Ncl5`; 1 in the stock row, so every custom Channel has it unless the map clears it) | From the cast point to the channel's end the caster takes no order: Divine Shield, Holy Light, an item's use, move, attack, hold position, a right-click and a recast of the Channel were all refused (the order natives returned false). A stop returned true and the channel went on to its end. After it, Divine Shield cast again. |
| The same Channel with DataE 0 | Divine Shield and a move were taken and cut the channel (`SPELL_ENDCAST`). |
| Universal Spell (DataC bit 8) | Targets the spell-immune Footman, which a plain Channel and a Physical one could not. |
| Physical Spell (DataC bit 4) | Cannot target the banished Footman, which a plain Channel and a Universal one could. |

Unique Cast (bit 16) decides who casts from the command card. Measured with probe maps that select units with
`SelectUnit` and press the button's hotkey with `ForceUIKey`, a no-target Channel with a 1 s follow-through:

| Selected, button pressed | Who cast (`SPELL_CHANNEL`) |
|---|---|
| Three Footmen, Channel Visible (DataC 1) | all three, in the same frame |
| Three Footmen, Channel Visible and Unique Cast (DataC 17) | one, the first made (B0), whether selected first or last |
| B1 and B2 of them, Unique Cast | B1 |
| B0 made, then B1 on a removed Footman's handle (`GetHandleId` 1048689, B0 1048690), then B2; selected B2, B0, B1 | B1: the lowest handle, not the first made |
| The same three, selected by a box (a mouse drag) | B1 |
| The same box, B0 at 300 life, B1 at 200, B2 at 100 | B1; the portrait shows B1 (208/420); the panel lists B1, B2, B0 ([#806](https://github.com/saschb2b/open-work-work/issues/806)) |
| Three Paladins, Channel Visible | one: each hero is a subgroup of its own |
| Three Mountain Giants, stock Taunt | one |

Targeting Image (DataC bit 2) and Art Duration (DataD) were measured in 1.29.2 with
`tools/oww.py retail --fullscreen --size 800x600 --clicks park.txt --video channel.mkv --video-fps 15`.
Park the pointer on open ground with `CLICK 1 1 480 260`, select one Footman and press its custom Channel hotkey
with `ForceUIKey`. With Area 250, DataC 1 showed a crosshair and 3 showed the blue area circle. This held for
unit, point and unit-or-point alike. Clicking empty ground still required a unit for DataB 1. The command card
in `s_spell.c` sends the radius separately from the callbacks that accept the click.

Order three Footmen to channel together with 5 s follow-through and Thunder Clap's caster burst as CasterArt.
Each fired one SPELL_EFFECT at 12.300 after orders at 12.000. Relative to that effect, the bursts were:

| Art Duration (seconds) | Bursts (seconds) |
|---|---|
| 0 | 0 |
| 1 | 0, 1, 2, 3, 4, 5 |
| 2 | 0, 2, 4 |

At 2 s follow-through the last burst still played exactly at ENDCAST (EFFECT at 2.300, ENDCAST at 4.300).
Moving the same burst to TargetArt and targeting three Peasants reproduced the intervals on the Peasants.
For point casts only EffectArt appeared at the point when TargetArt, EffectArt and SpecialArt were tested
separately. A no-target cast with just TargetArt or EffectArt showed neither. `S_ChannelThink` in `s_channel.c`
uses the follow-through deadline to replay the art on the first tick across each interval, without repeating
the cast. Zero plays once. The caster's stored target generation guards against a reused unit slot.
Tests in `games/warcraft-3/game/tests/t_channel_art.c`.

The engine: `S_SpellOrdersLocked` (`s_spell.c`) holds while the caster's channel, or its cast in its cast point, is
a Channel with DataE set. The order entries of `m_unit.c` (`unit_issueimmediateorder`, which takes the stop and does
nothing, `G_IssueUnitTargetOrder`, `unit_issue_point_order`), the player's move (`move_collect_selected`) and every
new cast (`spell_cast_begin`, `spell_begin_target_approach`, which items, autocasts and computer casts go through)
refuse it. `S_SpellAllowsAreaTarget` reads the two target bits (`channelOption_t`, `s_skills.h`). The command card's
no-target cast (`spell_no_target_execute`) goes to the main selected unit, and for a Channel without Unique Cast to
every other controllable selected unit of its type that has it, never to another hero; it went to the main unit alone
before. The main unit is the focused subgroup's lowest handle, as in 1.29.2 (measured 2026-12-13 with the rows
above, [#743](https://github.com/saschb2b/open-work-work/issues/743)): our unit handles are edict numbers, so
`G_SelectEntity` (`g_commands.c`) moves the focus to a newly selected unit of the focused unit's type with a lower
number, and a box selection focuses the first unit of the multiselect order, whose ties are edict order. It took
the first selected before. A click on a unit in the multiselect panel still focuses that exact unit (Warsmash's
behaviour, not measured). The portrait shows the same unit, in 1.29.2 and here (`Get_Portrait_f` reads the main
unit). Tests:
`games/warcraft-3/game/tests/t_channel_options.c`, `games/warcraft-3/game/tests/t_channel_unique_cast.c`,
`games/warcraft-3/game/tests/t_main_unit_order.c`. The probes (`uc4.j`, `uc5.j`) use the Preload harness of
[measuring retail](../../retail-measurement.md#a-probe-map) with a custom Channel `A000` (Visible and Unique Cast).

### After the cast

When a cast's order ends, 1.29.2 runs the caster's acquisition 2 to 10 ms later, whether the cast was ordered,
autocast or a computer's or creep's own. It acquires an enemy within its reach, firing `EVENT_UNIT_ACQUIRED_TARGET`,
or stands when there is none. It does not take up an acquired attack its cast interrupted (issue #1247; probes
`recast.j`, `recast2.j`, `recast3.j`, with the current order sampled every 10 ms):

| Caster, cast | Order ends after the effect | Then |
| --- | --- | --- |
| Rock Golem, Hurl Boulder at a Peasant 550 or 600 away (camp alert) | +0.569 s (castbsw 0.56) | stands: no chase, no swing |
| Sorceress, ordered Slow, Footman 300 away | +1.088 s (castbsw 1.08) | acquires it 2 ms later |
| Priest, autocast Heal, Footman 500 or 550 away | +1.014 s | acquires it 6 ms later, next Heal 10 ms later |
| Priest, Footman 700 (outside 600) | +1.014 s | next Heal, no acquisition |
| Forest Troll Shadow Priest, creep Heal | +1.02 s | the same as the Priest |

Heal holds its order for its 1 s cooldown rather than its castbsw (0.67 and 0.5), so the Priest never swings between
heals ([Heal repeats](#heal-repeats)).

An attack the player or a script ordered, and an attack-move, were measured with `tools/parity/probes/cast-resume.j`
and `cast-resume-auto.j`. Both run with `tools/oww.py parity ... --record`, and the far Footman is out of reach after
the cast.

| Case | 1.29.2 | Engine |
| --- | --- | --- |
| Paladin with an ordered attack, or attack-moving, ordered to Holy Light an ally | the cast replaces the order; order 0 after the backswing, stands | the same |
| Priest with an ordered attack, autocast Heal on an ally beside its path | order `attack` again 1.0 s after the effect, walks on, acquires the far Footman in reach | the same (`S_SpellInterrupt`, `spell_cast_end`) |
| Priest attack-moving, the same autocast | the same: the attack-move goes on | the same; it stood before, as its goal, the attack-move's waypoint, has no life and read as a dead target |

The walking Priests autocast Heal 2.1 s after the ally was hurt and walked back about 300 to it.

### Heal repeats

`tools/parity/probes/heal-repeat.j` (10 ms samples) times each order against its effect:

| Caster | 1.29.2 |
| --- | --- |
| Priest ordered to Heal a Footman of 100/420 | holds `heal`, heals at 0.50, 2.01, 3.52, 5.03, 6.54 s: each cast starts as the 1 s cooldown is ready (cast point 0.5) |
| Priest ordered to Heal a Footman one heal fills, or that a script fills meanwhile | order 0 at effect + 1.02 s |
| Priest ordered to Inner Fire (cooldown 1 too) | order 0 at effect + 0.68 s: the backswing |
| Sorceress ordered to Slow; Druid of the Claw to Rejuvenate | order 0 at effect + 1.09 s and + 1.18 s |
| Priest on autocast, standing beside a wounded Footman | its first Heal 2.03 s after the wound; `heal` until effect + 1.02 s, order 0, the next autocast 20 ms later |
| Priest on autocast, attack-moving past it | its first Heal 0.02 s after the order; `heal` until effect + 1.02 s, `attack` again, the next autocast 20 ms later |

So Heal (`CAbilityHeal`: Ahea, Anhe) holds its backswing to its cooldown's end (`spell_cast_after`). There, a caster
still under Heal's own order heals the target again while it is short of life, and the order ends once it is full,
dead or gone (`spell_cast_end`). An autocast holds no Heal order in the engine, so its order ends there and the next
autocast picks again. Tests: `games/warcraft-3/game/tests/t_heal_order_repeats.c`.

When the walking Priest autocasts is still apart (#1247). Ordered as its ally was hurt, it healed 0.02 s later. Hurt
1 s into its walk (`cast-resume-auto.j`), it healed after 2.1 s. Standing, it healed after 2.03 s. The engine heals
within 0.6 to 0.9 s.

### A cast ordered out of an attack

`lava.j` (#1300; not committed, run with `tools/oww.py retail`) ordered eight Firelords, each attacking a Footman
with an ordered attack, to Summon Lava Spawn (`lavamonster`) 1.2 to 2.25 s into the attack, 0.15 s apart, so the
order fell on the swing, the backswing and the pause between swings:

| What | When |
|---|---|
| CHANNEL and CAST, current order `lavamonster` | the frame of the order, in every phase of the attack |
| EFFECT, the Lava Spawn | 0.67 s later (the Firelord's cast point) |
| the 32 s cooldown | from EFFECT (31.95 s left 0.05 s after it); the same order then returned false |
| FINISH and ENDCAST | 0.4 s after EFFECT (its backswing); then the attack went on |

The engine takes the order in every phase as well (`wc3_summon_from_attack.*`).

### A caster struck during its cast

A blow does not end a cast. The hero probe (`build/retail/heroprobe.py human`, issue #1335) had an enemy Footman
strike a Paladin all through Holy Light. The Paladin held its whole cast, EFFECT 0.59 s and ENDCAST 2.25 s after
the order (castpt 0.5, castbsw 1.67), whether it had stood, walked, attacked or cast before the order. The engine's
caster answered the first blow with its retaliation attack, which replaced `spell_cast_move`. A blow in the cast
point lost the cast (no effect, no mana, no cooldown), and a blow in the backswing ended it there (ENDCAST at
0.80 s). `order_attack_internal` now takes no automatic attack (retaliation, acquisition, a call for help) while
`S_SpellIsCasting` holds, from the turn to the end of the backswing, as it already took none during a channel. An
Attack the player or a script orders still cuts the cast. The caster answers the next blow once its cast is over.

### Interrupting an active channel

`python3 tools/oww.py parity tools/parity/probes/channel-end-order.j --record --timeout 65` compares
both ENDCAST listeners, order callbacks, deaths and the next timer poll (#1803). All 57 rows match.
The last three columns report current order, Death and Decay marker level, and whether life is above
the death threshold. Exact hit points vary with the cast's damage deadlines.

| What the script did | Player ENDCAST | Unit ENDCAST | Next event's order | After the call |
|---|---:|---:|---:|---:|
| Stop Death and Decay | 852221 | 852221 | 851972 | 0 |
| Kill the same caster | 852221 | 852221 | 0 | 0 |
| Stop Starfall | 852183 | 852183 | 851972 | 0 |
| Stop Blizzard | 852089 | 852089 | 851972 | 0 |
| Move during Death and Decay | 852221 | 852221 | 851986 | 851986 |

`S_TakeChannelEnd` detaches the active cast and removes its marker before either listener runs.
`S_RunChannelEnd` delivers each scope separately while the old order is still active. If the
player listener issues Move during Stop, its Move callback runs immediately, the unit listener
sees that Move, then the original Stop takes effect. On death, the caster has zero life and is
already marked dead before the first listener. A second KillUnit from the listener cannot repeat
the death. Retiring the order before the death notification preserves #1989.

The `wc3_channel_interrupt_order` regressions also cover a player listener that removes the caster.
In that extra control, 1.29.2 still ran the unit listener and a Stop callback before disposal.
Here, the pending removal ends the order and skips further spell and order callbacks. A death
already underway still delivers its death notification before disposal. No callback follows a
replacement in the same slot. This differs from removing the caster to interrupt it in the first place.

### A channelling caster removed

`RemoveUnit` cuts a channel inside the call (`tools/parity/probes/remove-channel-endcast.j`, issue #1388). The
probe removed an Archmage channelling Blizzard, a Dark Ranger channelling Life Drain and a Keeper channelling
Tranquility, each 2 s after its order. Each fired `SPELL_ENDCAST` alone between the probe's line before the call
and its line after it. The trigger still read the removed hero as `GetTriggerUnit`, the channel's order as its
current order and the channel's target (Blizzard's point, Life Drain's Footman). No `SPELL_FINISH` came.

The engine freed the channel with the unit and fired nothing. Now the `RemoveUnit` native (`api/api_unit.h`) calls
`S_SpellCancelChannel` and `G_RunEventsNow` before `G_DeferFreeEdict`, because once the removal is queued
(`G_IsDeferredFree`) the unit's handle reads as null in JASS. Test: `wc3_remove_channel_endcast.*`.

### An arrow ordered at a unit

An arrow's target order (`flamingarrowstarg`, `blackarrow`, `coldarrowstarg`, `incineratearrow`) casts through the
attack that carries the arrow. `tools/parity/probes/arrow-spell-events.j` (#1380) orders each arrow at a Footman
250 away from an idle hero:

| What | When (Searing Arrows: Priestess of the Moon, dmgpt 0.3, cool 2.33, attack speed +38 %) |
|---|---|
| CHANNEL and CAST, target the Footman | the swing start: inside the order when idle, in range and facing (0.00 s); after the turn otherwise (Naga 0.06 s) |
| EFFECT, target the Footman | the swing's damage point as the arrow leaves (0.22 s); the mana is still unspent |
| FINISH and ENDCAST, target none | the swing's cooldown run out (1.69 s); the mana is spent by then |
| after | the order is done (0); the idle hero attacks on only through acquisition, with no events and no arrow |

Black, Cold and Incinerate also deal a 0-damage hit before the arrow's own.

An arrow ordered at a unit its player cannot see is refused (`IssueTargetOrder` false, the order kept), though a
plain Attack at the same unit is taken. `tools/parity/probes/arrow-out-of-range.j` (#1436) showed each Footman 1 s
before the order to a paused hero. Every arrow at an unseen Footman 650 to 948 away was refused, and the Attack at
900 was taken. Searing Arrows at level 2 (`Rng2` 700) at a seen Footman 715 away was cast from where the hero
stood (the engine walks into weapon range first, #1445). `S_AttackArmOneShot` refuses the order when
`S_UnitIsHiddenFromPlayer` or `!G_FowPlayerCanHoverEntity`, the test `IsUnitVisible` makes; test:
`games/warcraft-3/game/tests/t_arrow_fogged_target.c`.

Ordinary unit-target spells at a unit in fog are refused the same way (#1446).
`tools/parity/probes/spell-fogged-target.j` ran Storm Bolt, Holy Light (at a Ghoul) and Life Drain by script at a
unit 900 away with `IsUnitVisible` false: each `IssueTargetOrder` returned false, the order was kept and the hero
stayed where it stood. All three at a seen unit 156 to 187 away were cast, and an Attack at the unseen Footman was
taken. `S_IssueUnitTargetSpell`, the script's and the AI's order path, makes the arrows' test; a player's click
cannot reach a fogged unit. Test: `games/warcraft-3/game/tests/t_spell_fogged_target.c`.

The four neutral owners skip the fog part of that test (#1743): they have no fog grid (`G_FowTerrainViewers`), so
`G_FowPlayerCanHoverEntity` put every enemy in their fog and a Neutral Hostile creep refused every script cast at
one. `tools/parity/probes/neutral-fogged-target.j` had a Kobold Geomancer's Slow taken at noon at a Footman 200,
1457 and 2991 away, past any creep's sight, with `IsUnitVisible(footman, Neutral Hostile)` true at each distance.
At midnight their [natural sleep](creep-sleep.md#script-orders-while-asleep) prevented Slow (#2255). Hidden and
invisible targets are still refused. Test: `games/warcraft-3/game/tests/t_creep_target_orders.c`.

The engine (`skills/s_arrow_cast.c`) begins the cast in `attack_melee` and `attack_ranged` when the swing carries
an armed arrow (`S_AttackArmOneShot`'s one-shot status). It keeps the cast in `unitState_t.arrow_cast` (save 221).
EFFECT fires at the damage point in `damage_target` and `throw_missile`, with its triggers run at once through
`G_RunEventsNow`. Black Arrow pays right after that; Searing and Cold pay when the arrow hits. FINISH and ENDCAST
fire from `G_RunEntity` once `attack_cooldown_end_time` has passed. The swing of a ready unit in range and facing its
target starts in the order call ([swing rate](attack-swing-rate.md), #1437). A swing cut before its damage point ends with ENDCAST alone; retail's behaviour there is not measured.
Test: `games/warcraft-3/game/tests/t_arrow_spell_events.c`.

The arrow is shot from its ability's `Rng`, not the weapon's range. `tools/parity/probes/arrow-cast-range.j` (#1445)
ran with the fog off, center-to-center distances:

| Hero, arrow | Rng, weapon | Footman | Shot from |
|---|---|---|---|
| Priestess of the Moon, Searing level 2 | 700, 600 | 715 | 715, without a step (CHANNEL 0.01 s) |
| Priestess of the Moon, Searing level 1 | 600, 600 | 715 | 659 after walking (0.42 s) |
| Dark Ranger, Black Arrow level 2 | 700, 600 | 779 | 761 after walking (0.65 s) |

The hero stands where it shot from all through the cooldown. At FINISH the order is still the arrow's; 0.4 s later
it is 0 and the hero idles where it stood (#1457). One 250 away hit on, picked up again by acquisition inside its
650 acquisition range. While an arrow is armed, and after it left until its cast ends at FINISH,
`attack_target_out_of_range_for_mode` uses the larger of the weapon's range and `S_ArrowCastRange` (the arrow's
`Rng` at its rank), edge to edge like every attack range. At FINISH `S_ArrowCastFrame` ends the order the swing
was taken under (`unitState_t.arrow_order`, save 223) while the hero still holds it. Its FINISH and ENDCAST triggers
run first, through `G_RunEventsNow`, and still read the arrow's order, as retail's read 852173 there. Unless one of
them gave another order, the hero then stands and takes its acquisition turn at once, as a cast's end does
(`spell_cast_end`). Test:
`games/warcraft-3/game/tests/t_arrow_order_ends.c`. Every stock
arrow's `Rng` is at least its hero's weapon range (ANba and AHfa 600/700/700 against 600, ANfa 600 against 600, ANia
550 against 550), and 1.29.2 has no native that changes either. So whether a smaller `Rng` would shorten the
weapon's reach is untested; the larger-of rule is a guess there. Test: `games/warcraft-3/game/tests/t_arrow_cast_range.c`.

### Not yet modelled

- During the turn the caster plays its stand animation, and its cast pose is always `spell`, not the ability's
  `Animnames`.
- An instant spell whose `SPELL_EFFECT` handler stops its caster fires `FINISH` and `ENDCAST` after its effect;
  1.29.2 fires `ENDCAST` alone, inside the stop.
- An order that begins work or changes a form (harvest, repair, build, load, militia, burrow) ends a cast on paths of
  its own. Its `ENDCAST` may come a frame late or under the new order. Not measured either.

## How the engine casts

Every accepted cast goes through `spell_cast_begin`, or through `spell_begin_target_approach` when the target is
out of range. A cast with nothing to wait for (an instant spell, an item's use facing its target, or a caster facing
its target with no cast point and no backswing) takes effect at once in `spell_cast_now`. Any other cast gets a thinker,
`S_SpellTargetApproachThink`, whose `channel_t.phase` (`castPhase_t`) walks through the phases:

1. `CAST_APPROACH`: the Move order brings the caster into range.
2. `CAST_TURN`: the caster is in `spell_turn_move` and the thinker turns it one step a frame (`unit_facegoal`)
   until `spell_cast_faces` holds.
3. `CAST_POINT`: the caster is in `spell_cast_move` until `phase_end`. Then `spell_cast_resolve` validates the
   target, mana and cooldown again and runs the effect.
4. `CAST_BACKSWING`: the caster holds `spell_cast_move` until `phase_end`, then stands.
5. `CAST_HOLD`, a morph's instead of the backswing ([Morphs](#morphs)): the order is held until `phase_end`, whatever
   move the caster is in.

An order ends the cast [as it is accepted](#an-order-that-cuts-a-cast). Anything else that replaces the caster's move or
goal ends it at the next frame. Nothing is spent before the effect. An ability whose effect takes the caster over (a
channel, Devour's walk) owns it after the effect, and no backswing follows; a morph holds its order instead.

The events come from the same places: `spell_publish_begin` when `spell_cast_think` moves from `CAST_TURN` to
`CAST_POINT` (or in `spell_cast_now`), `spell_publish_effect` with the effect, and `spell_publish_end` in
`spell_cast_end` (run out) and `spell_cast_drop` (a thinker retired after its cast began). A channel's end comes
from `spell_channel_close`: `S_SpellEndChannel`, which the channel's ability calls when it runs its course (its
duration, or its target gone), fires `FINISH` and `ENDCAST`; `S_SpellCancelChannel`, which every order, a stun, a move
and a new cast call, fires `ENDCAST` alone with the target `spell_begin_channel` kept on the caster's `channel_t`
(`target`, `point`, `has_point`). Only the run-out Blizzard and the stopped one are measured; an ability that ends its
channel because its target died reports `FINISH` too. An effect that took the caster over (a caster killed by its
own spell) counts as run out, unmeasured.

A channelling caster's current order is its channel's to the end (issue #1361; the hero probe read
`GetUnitCurrentOrder` "blizzard" 3 s into the channel, the same for Earthquake, Voodoo and Death and Decay).
`spell_begin_channel` stands the caster through `unit_stand_channel`, which neither ends the order nor starts a queued
one, and does so before the channel is set, since leaving the cast move (`A_MOVE_LEAVE`) cuts a set channel. The
stand loop leaves a channelling unit's order alone (`unit_install_stand_move`), and a channel that runs out stands its
caster (`S_SpellEndChannel`), which ends the order and starts the next queued one. Before this, the stand at the
channel's start ended the order, and scripts read 0. A removed channelling unit fires `ENDCAST`
([A channelling caster removed](#a-channelling-caster-removed)).

The stand loop also keeps a channelling caster's stand move: `stand` stays `stand` when combat starts, and `stand
ready` stays when it ends (issue #1486). Any move change sends `A_MOVE_LEAVE`, and `CAbilitySimpleSpell` cuts the
channel on it. Life Drain's first pulse calls `unit_entercombat` on its caster, so at the next loop of its Stand
clip the caster swapped to `stand ready`. That cut the drain 1.3 s after EFFECT, 0.2 s after the pulse
(`remove-channel-endcast.j`, round 2), while 1.29.2's Dark Ranger kept draining. A unit that channels nothing still
takes `stand ready` in combat. Test: `wc3_channel_combat_stand.*`. A test unit needs a model with a Stand clip
(`TestUI\Models\anim_pulse.mdx`) and `monster_think` for its stand to loop at all. Without one, `M_MoveFrame` never
reaches the move's end and this path never runs.

A computer's cast or an autocast in the middle of an attack interrupts it: `S_TryUnitAICast` and
`G_TryUnitCombatAutocast` wrap the cast in `S_SpellInterrupt`, and the thinker keeps the caster's move and goal in
`channel_t.resume` when the attack was an issued order (`G_GetCurrentOrderId`, read in `S_SpellInterrupt`). After
the backswing the caster takes up that order again, while its target lives (unmeasured). Any other caster stands at
the end of its backswing and takes its acquisition turn at once (`G_UnitAcquire`, the part of `ai_stand` after its
500 ms gate at the unit's own phase), as [after the cast](#after-the-cast) measured. Test:
`games/warcraft-3/game/tests/t_post_cast_acquire.c`.

All of it is in the save: the thinker, the caster's cast move and the phase fields (save version 188), and a
channeling caster's target (version 190).

Tests: `games/warcraft-3/game/tests/t_spell_cast_point.c`, `games/warcraft-3/game/tests/t_spell_lifecycle_events.c`,
`games/warcraft-3/game/tests/t_spell_effect_mana.c` (what an EFFECT trigger sees and does).
