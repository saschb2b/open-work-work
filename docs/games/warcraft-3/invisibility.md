# Warcraft III invisibility mechanics

## Contract

Gameplay invisibility is player-relative. Ability code establishes the gameplay state; `S_UnitIsInvisibleToPlayer()` and the existing detector/shared-vision path decide whether a particular viewer can perceive the unit. Generic `RF_HIDDEN` uses such as cargo, mines, training, revival, or script-hidden units are not automatically detector-revealable.

The JASS visibility queries use that same authoritative path. `IsUnitDetected(unit, player)` delegates to `S_UnitIsDetectedByPlayer()` and reports player-local true-sight coverage without mutating the target. `IsUnitInvisible(unit, player)` delegates to `S_UnitIsInvisibleToPlayer()`, including owner/shared-vision access and detector reveals. Null unit/player handles return false. The natives intentionally do not infer invisibility from every generic `RF_HIDDEN` state.

## AI and JASS queries

The AI native `UnitInvis(unit)` asks whether the unit currently has an intrinsic active invisibility state. It uses `S_UnitHasInvisibilityState()` and does not take a player or fold in detection. This matches stock `common.ai`, which separately evaluates `UnitInvis(target)` and `IsUnitDetected(target, ai_player)` before deciding whether to keep tracking a target. The query returns false for invalid or dead units and for generic hidden state. Permanent Invisibility's reveal window and Shadow Meld activation timing come from their existing state predicates; merely owning an ability does not make the unit invisible.

Keep the JASS concepts distinct:

| Query | Meaning |
|---|---|
| `UnitInvis(unit)` | Intrinsic/current active invisibility, independent of viewer or detection |
| `IsUnitDetected(unit, player)` | Whether the specified player has detection for the unit |
| `IsUnitInvisible(unit, player)` | Effective viewer-relative invisibility after ownership/shared vision and detection |

The callbacks are implemented in `api_unit.h` by delegating to the existing player-relative helpers; this keeps their JASS contract aligned with gameplay visibility without introducing another detection path.

The recovered TFT class table in `games/warcraft-3/tft-ability-classes.txt` identifies the relevant stock classes: `AIvi -> CAbilityItemInvis`, `AOwk -> CAbilityWindWalk`, `Agho -> CAbilityGhost`, `Aeth -> CAbilityGhostVisible`, and `Abur -> CAbilityBurrow`. It also records `Agho` as deriving from `Apiv`; both use the shared active-invisibility state, while viewer-relative visibility and detection remain separate queries.

See [Shadow Meld](shadowmeld.md) for the separate `Ashm`/`Ahid` night/stationary lifecycle.

## Current ownership

- `Apiv` Permanent Invisibility owns its authored transition/reveal window and is consumed by the shared viewer-relative visibility query.
- `Aivs` temporary Invisibility and `AIvi` Item Temporary Invisibility apply the authored AbilityData `BuffID`; the status stores its applying ability rawcode so detection, break, expiry, and overlap cleanup recognize custom buff IDs. `RF_HIDDEN` remains its presentation state.
- `AOwk`/`ANwk` Wind Walk owns `BOwk`. `BOwk.data` stores the applying ability rawcode so aliases keep their own authored Data C/cooldown and survive save/load.
- `Agho` Ghost caches persistent invisibility in `unit->runtime.flags`; detector coverage reveals it per viewer without removing the Ghost state. Like the repository's other gameplay-invisible states, Ghost is excluded by the shared aura-active predicate.
- Human tower `Adts` detection uses its authored 900 range only for the tower owner after `Rhse` (Magic Sentry) is researched; tower rows contain `Adts` before the upgrade, but that ability is inactive until then.
- **A detector reaches its range plus the target's collision** (#1725). `S_UnitIsDetectedByPlayer` (`s_wards.c`)
  reveals a target when its distance to the detector is less than the detector's range (the `Rng` of `Atru`, `Agyv`,
  `Adts`, `Abdt`, `Adt1`, or a ward's or owl's `wait`) plus the target's `collision`; a target at exactly that
  distance stays hidden. 1.29.2's Shade (`Atru`, Rng 900) revealed invisible Shades (collision 16) at 905 and 912 but
  not 916 or 918, and Footmen with `Apiv` (collision 31) at 917, 920 and 926 but not 932, 936 or 945 (probe
  `tools/parity/probes/unit-detection-reach.j`). The engine had stopped at 900. Far Sight, Flare and Crystal Ball
  keep their plain radius (not measured). Test: `t_true_sight_reach.c`.
- **Shades, Magic Sentry and [Sentry Wards](sentry-ward.md) scan every 500 ms from birth** (#1725).
  `S_DetectorDeadline` schedules each scan on the frame clock alongside spell effects. A map timer
  tied with the scan still sees the previous contacts. The scan samples positions before the next
  movement step. Taking positions after that step revealed the approaching Shade a scan early.
  `S_DetectorContact` reads the saved contact bit and rejects newer occupants of the same slot.
  Research, detector survival, hostility and vision sharing are checked at query time.
  In `unit-detection-reach.j` both engines first reveal at 0.55 s, at 1.70 s for a Shade
  created at 1.15 s and at 4.55 s for the approaching Shade. Its distance at reveal still
  differs (723 here, 762 in retail). The earlier live range check revealed it at 4.05 s.
- `AIvi` Item Temporary Invisibility is an `AB_ITEM` ability that applies its authored status to the selected living carrier. Duration is read through `S_SpellDuration()`, including HeroDur for hero carriers.

Selected friendly units retain their selection focus and control while invisible. `G_IsEntitySelected()` applies the same viewer-aware invisibility rule as selection admission, so portrait, status, command, and order paths continue to resolve the selected unit. Owner and shared-vision snapshots also receive [half the authored vertex alpha](#how-translucent-the-owner-sees-it). Hostile visibility remains governed by fog and detection. Timed status expiry clears `RF_HIDDEN`, restoring ordinary presentation automatically.

### Why the detection rows cycle on Lost Temple

Run `python3 tools/oww.py parity tools/parity/probes/detection-refresh.j --record` for the
no-attack control. Each detector has a stationary Shade at 400 and a second Shade moved
between 600 and 1400 from its actual position. Two retail runs and the engine agree on all
30 observations. At 0.6 s all six appear. Moving out at 1.7 and 3.2 s hides only the moving
Shades at 2.1 and 3.6 s. Returning at 2.3 and 3.8 s reveals them at 2.6 and 4.1 s.

The distances in `unit-detection.j` are offsets from the requested position (#2014).
Log the Guard Tower's actual coordinates after creation and the target's position,
life and current order on each visibility change in `UI_Tick`. Two 1.29.2 runs agreed.
Both engines place the tower at (−3392, −512). The Shade labelled 700 starts at
(−2400, −300), over 1000 away. Its absence does not imply a shorter detection range.
Likewise shade-950 actually stands at (−2192, −1552), about 909 from (−3100, −1500).
Both engines reveal it at 0.6 s. A true distance of 950 would be outside.

The 400 Shade starts at (−2700, −300) with 125 life. At 2.1 s it has 105 life and
is moving away at (−2471, −226) under Move (851986). At 6.1 s it is back at
(−2690, −297) and visible. The 700 Shade beside the ward likewise leaves at 13.9 s
at (−1966, −2696) and reappears at 15.9 s at (−2095, −2699) under Attack (851983).
The ward still has 200 life at both readings. Log `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER`
and `EVENT_PLAYER_UNIT_ATTACKED` to separate the two attackers. The tower sends its target
to (−1935, −65), then the guard returns to (−2700, −300). The Witch Doctor hits the
ward's neighbour, which flees to (−1700, −2696) and returns to (−2400, −2700).
The old 300-unit Attack stranded the tower target at (−2427, −214) with 106 life.
With [guard flight](flee-when-hit.md) and periodic scans the first tower return matches at 6.1 s,
but the first departure is 2.6 s here and 2.1 s in retail. In the 30 s replay the tower target
returns four times here and five times in retail. The ward's 700 target now returns three times
in both games, at 11.4, 21.9 and 28.9 s here versus 15.9, 22.9 and 29.9 s in retail.
At the 2.0 s scan the tower target is at (−2599, −269) here and (−2504, −236) in retail,
inside and outside the 916 boundary respectively. Log the Witch Doctor's x alongside the
attacked events. Both engines begin a second shot at the fleeing 400 Shade around 3.2 s.
Cancelling that shot at base range sent the Doctor walking at 3.6 s. With the
[windup buffer](target-choice.md#checked-against-the-game) the Doctor stays at −3200 until
4.7 s here and 4.6 s in retail. The first switch to the 700 Shade is still early, at 5.7 s
versus 10.8 s. The later attacks now send it out of sight again without changing detection.
The native enter trigger misses the ward creation in this probe, so a null ward handle
in that callback trace cannot establish that the ward died.

### How translucent the owner sees it

`G_UnitTint` in `world/unit_tint.c` multiplies the authored alpha by 0.5 for every player who sees the unit: the
owner, allies sharing vision and an enemy who detects it. The alpha is 128 whatever a script set, and [the script's alpha ends there](unit-vertex-color.md#script-colours-and-states). A burrowed Crypt Fiend is drawn whole.
The portrait has the same tint, and Shadow Meld and Banish end at the same half
([measured](unit-vertex-color.md#faded-units-and-their-portraits), with how long each fade takes).
1.29.2 showed a Shade's player an enemy Footman with `Apiv` at half as well (`tint-order.j`, #2989); until #2990 a
hostile detector's player got the ordinary tint here.

The original estimate (#2216) sampled the body together with the dark ground shadow. The replay in #2335 used
`tools/parity/probes/invis-owner-alpha.j` with a fixed noon camera. Capture the bare ground, then freeze unit poses
and capture them at vertex alpha 255, 0, and 255 again before applying invisibility. An alpha of 0 leaves the shadow
visible. Use stable body pixels and separate samples with little or no shadow from those over the footprint. In
1.29.2, the Footman under either permanent ability measured 0.501 on the body alone, with 0.546 for `Apiv` and
0.566 for `Agho` over the shadow. The plain Footman stayed at 1.000.

At 1280×720, a second replay included explicit vertex alpha 128 before restoring 255 and applying the abilities.
Removing the measured shadow colour component gave these 1.29.2 body readings across two late frames.

| Body | Explicit alpha 128 | Invisible |
|---|---:|---:|
| Rifleman with Permanent Invisibility (`Apiv`) | 0.516 | 0.515 |
| Knight with Ghost (`Agho`) | 0.503 | 0.500 |
| Grunt with Ghost (`Agho`) | 0.501 | 0.500 |
| Blademaster with Wind Walk (`BOwk`) | 0.504 | 0.492 |
| Priest under Invisibility (`Binv`) | 0.513 | 0.513 |
| Plain Peasant | 0.525 | 1.000 |

The snapshot correction alone left a Rifleman and Priest at 0.590 and 0.620 even at scripted alpha 128.
The same model can contribute more than once to one pixel. `wc3_invisible_owner_alpha.*` tests the snapshot
value, while `tests/test_mdx_fade_depth.inc` covers the separate draw state.

The depth control uses a top-down camera, a flat map and a single unshaded model with overlapping white
quads at Z 100 and 50. Submit the front quad first, a lone front quad, then the rear quad first in three
separate columns. Capture vertex alpha 255, 128 and 0 and take the median (half − clear) / (whole − clear)
in each interior. The table shows the front-first column. The single panel reads about 0.50 and rear-first
about 0.75 throughout.

| Material | Before | After | 1.29.2 |
|---|---:|---:|---:|
| Opaque | .756 | .495 | .500 |
| Opaque with NoDepthSet | .757 | .757 | .751 |
| Alpha key | .756 | .495 | .500 |
| Blend | .756 | .756 | .751 |

`MDLX_ApplyLayerState` keeps depth writes on faded solids and cutouts in the colour pass. At vertex alpha
128, vary the front cutout texture's alpha through 0, 64, 128 and 255 over a white rear quad. The mean blue
values in 1.29.2 were 154, 78, 104 and 154. Only zero let the rear through. A zero alpha cutoff in
`sd_model` therefore discards holes and blends the other samples directly, without alpha-to-coverage.
This does not change ordinary cutouts at full vertex opacity. In that separate control a texture alpha of
128 showed the ground in retail and white in the native build.

On the 1024×768 flat map, freeze two Footmen, a Rifleman, a Priest and a control Footman at noon. Apply
`Apiv`, `Agho`, `Apiv`, `Agho` and no ability respectively. For each pixel use the channel with the
largest body contrast (at least 65 levels between whole and clear) and reject shadows that move that
channel by 12 or more from empty ground. Median apparent opacity after the fix was .500, .498, .539,
.507 and 1.000 against .500, .500, .520, .500 and 1.000 in retail. The Rifleman still differs slightly.

### The shadow fades with it

1.29.2 fades an invisible unit's ground shadow for its owner by the same alpha as the body. A
`SetUnitVertexColor` alpha (128 or 0) leaves the shadow whole, and a Banished unit keeps it. Measured with
`tools/parity/probes/shadow-fade.j` (#2278): a Gryphon Rider's shadow lies clear of its body, so its depth below
the ground compares cleanly, the sum over the shadow's pixels invisible against visible.

| Earlier Gryphon Rider probe with `Apiv` | Shadow depth | Body |
|---|---|---|
| 1.29.2 | 0.57 | 0.56-0.58 |
| Before | 1.00 | 0.56 |
| After | 0.59 | 0.56 |

In the #2335 replay, stable Footman footprint pixels clear of the body measured 0.495 in 1.29.2 for `Apiv`,
`Agho` and `Binv`. The native figures moved from 0.574, 0.576 and 0.579 to 0.499, 0.501 and 0.503. The plain
control stayed at 1.000. The separate shadow capture keeps the estimate clear of body opacity and cast effects.

`G_CustomizeGhostDraw` (`units/ghost_draw.c`) sets `EF_FADE_SHADOW` in the recipient's copy of the state when that
recipient sees the unit translucent (owner or shared vision, `S_UnitHasInvisibilityState`); the client copies it to
`renderEntity_t.fade_shadow`, and `R_ShadowColor` (`renderer/r_ents.c`) weighs the classic shadow's alpha (167) by
the tint's. The bit sits in the existing `flags` field; nothing else goes on the wire. The real-time shadow mode
(`r_unit_shadows 2`) casts from the model's opaque layers and does not fade. A melded unit's shadow fades to
half with it, which is not measured.
`MiscData.txt` has only `InvisSpeed` (the fade's speed), no alpha.

Gameplay-invisible friendly units continue to reveal fog for their owner and shared-vision viewers as they move. `RF_HIDDEN` suppresses fog sight only when the unit is hidden from its own owner, preserving the ordinary hidden-unit behavior for cargo, training, and script-hidden entities.

`SP_SpawnUnit()` initializes authored unit abilities through `S_UnitAbilityEvent(..., A_UNIT_INIT)`. That event must dispatch both innate hooks and the unit's authored `UnitAbilities.abilList`; otherwise passive traits such as a Shade's `Agho` never initialize and the unit remains visible. The regression `wc3_spell.authored_ghost_initializes_on_unit_spawn_event` exercises this event with `Agho` in the authored list.

## Wind Walk lifecycle

`CAbilityWindWalk` declares active-status event dispatch in its registry row. Its cooldown starts at the cast, as every spell's does (`spell_commit`), and the end of `BOwk` leaves it alone (issue #1378). Measured with `build/retail/windwalk.j`: level 10 Blademasters read 5.00 s of cooldown at the cast and 3.00 s 2 s later, the one whose attack broke its Wind Walk 1 s after the cast alike. The engine used to start the cooldown only when `BOwk` ended (regression `t_wind_walk_cooldown.c`). Generic status policy events are sent only to abilities that opt into them, and the Wind Walk procedure verifies that the event's status is `BOwk`. This matters because `heroabilitystatus_t.data` may instead hold an ability-specific numeric payload, such as Anti-Magic Shell absorption. The Wind Walk procedure owns movement collision policy, attack damage/break behavior, spell-commit breaks, and cleanup.

The cast ends the caster's attack, and while `BOwk` is active the caster acquires no enemy by itself
(`A_NO_SELF_ACQUIRE`, asked by `ai_stand` and a creep's `creep_guard_reacquire`; an enemy that sees him may still
acquire him, so not `A_NO_ACQUIRE`). Measured in 1.29.2 with `tools/parity/probes/wind-walk-acquire.j` and
`ai-cast-wind-walk-after.j` (#875): a player's Blademaster ordered to cast it in the middle of an attack had no order
afterwards and hit nothing for the 16 s left; one that cast it idle left a creep Footman that appeared 150 from him
alone for 18 s; a creep Blademaster that cast it mid-fight stood invisible for the 33 s left. The engine used to take
the attack up again (an AI cast resumes the order it interrupts) or acquire at once, and break the Wind Walk at the
first hit. Whether he hits back at an enemy that sees him is not measured. Test: `t_wind_walk_hold.c`.
Cast during an order (an attack, a move), it also leaves the hold every such instant cast leaves, which outlasts
`BOwk`: with the buff removed by script he still attacked nothing until an ordinary order or a hit
(`build/retail/tsc5.j`,
[the hold after an instant cast](instant-cast-acquire-hold.md)).

The blow that ends it shows its bonus over him in the critical strike's style, "40!" at rank 1
(`tools/parity/probes/input-gain-place.j`'s s11, #2139). It showed nothing here. The buff's code (0xc36d40) prints Data C
without a test for 0, so a copy without a bonus shows "0!", read there and not seen on the screen. A blow that takes no
bonus, as on a building, has no text. Test: `wc3_combat_text.a_strike_out_of_wind_walk_shows_its_bonus`.

That blow cannot miss: DataD ("Never miss") is 1 at every stock rank of `AOwk` and `ANwk`
([#3395](https://github.com/saschb2b/open-work-work/issues/3395)). Measured with
`tools/parity/probes/wind-walk-evasion.j`: it hit a Footman who always evades, and all twelve times a cursed
Blademaster (33%) dealt it. The blows after it missed as ever, and so did one that landed in
[the fade](#the-fade-before-wind-walk-hides). Nothing read the field here, so the opening blow could miss, and he stayed
hidden then. `S_WindWalkBlowLands` answers for `attack_hit_share` (`skills/s_attack.c`) before Evasion, Drunken Haze,
Curse and the [high ground](attack-damage.md#high-ground-miss) are rolled. That the haze and the high ground count too,
and that a copy with DataD 0 can miss, follows from the field's name and is not measured. The critical strikes have the
same field (DataE of `AOcr`, `ACct` and `ANdb`, 0 in the stock data), which is not read yet. Tests:
`wc3_wind_walk_fade.his_blow_out_of_it_cannot_be_evaded`, `his_blow_out_of_it_lands_through_a_curse`,
`a_copy_without_data_d_can_miss` and `his_blow_in_the_fade_can_be_evaded`.

### The fade before Wind Walk hides

**1.29.2 gives the caster `BOwk` and its speed at the cast but hides him only when DataA ("Transition Time (seconds)",
0.6 at every stock rank of `AOwk` and `ANwk`) is over** ([#2990](https://github.com/saschb2b/open-work-work/issues/2990)).
The engine hid him in the cast's frame. Measured with `tools/parity/probes/wind-walk-fade.j`, 32 pairs of a level 10
Blademaster and an enemy that cannot detect him, and his look with `wind-walk-view.j`, rows of them each a little
further on. Times count from the cast.

| What happens | 1.29.2 |
|---|---|
| `IsUnitInvisible` for the enemy's player | true from 0.60 s, not at 0.58 s |
| A Rifleman's shot or an Archer's arrow lands at 0.16 or 0.24 s | it hits |
| A Footman attacking him | its order ends at 0.60 s |
| Storm Bolt ordered at 0.20 to 0.50 s (its cast point is 0.4 s later) | cancelled at the cast point |
| Storm Bolt ordered at 0.70 s | refused |
| Storm Bolts thrown at 0.40 and 0.50 s, an arrow loosed at 0.12 s, in flight at 0.60 s | they reach him, show their impact and do nothing |
| The same bolt and arrow at a Blademaster without Wind Walk who gets Ghost (`Agho`) at 0.60 s | nothing either |
| His own blow lands at 0.50 s | ordinary damage, no DataC, and he still hides at 0.60 s |
| His attack, between two blows at 0.60 s | the order ends with the backswing, 0.5 s after the blow |
| His attack ordered at 0.50 s, in its swing at 0.60 s | swing and order end |
| Attack or smart ordered at 0.10 s on a Footman 700 or 1400 away | he walks up, stands 172 to 179 from it and does nothing |
| How he looks | fades evenly from whole to half, to his owner and to an enemy alike, who then no longer sees him |
| Attack-move ordered at 0.10 s past a Footman | he passes it and ends at the point, hidden |
| Attack ordered at 2.00 s | strikes with DataC and shows him |
| Mirror Image ordered at 0.10 or 2.00 s | `BOwk` and the speed end 0.02 s later, 0.28 s before its effect |
| Wind Walk ordered again at 8.00 s, cooldown over | refused, its button dark ([a spell that is still on](command-card-layout.md#a-spell-that-is-still-on)) |

In the engine, `BOwk`'s saved `next_tick` holds the moment he hides. It is 0 once he is hidden, which is also what an
older save holds, so the save version stays. `CAbilityWindWalk` takes `A_STATUS_TICK`, sets `RF_HIDDEN` and calls
`S_AttackLetGo` (`skills/s_attack_lost.c`), the [walk of a lost target](attack-target-lost.md). A copy with DataA 0
hides at the cast. `S_UnitStatusIsTemporaryInvisibility` leaves out a fading `BOwk`, and `S_WindWalkProgress` gives
`G_UnitTint` the fade. `G_MissileTargetHidden` (`core/g_phys.c`) ends any homing missile, attack or spell, whose
target its player cannot see on arrival; the flight (`SV_Physics_Toss`) and a Storm Bolt's hit clock
(`S_RunFrameHit`) both ask it. An area shot strikes the ground as before. A spell's begin
(`spell_publish_begin`) sends `A_SPELL_COMMIT` too, which ends the Wind Walk. `G_FindNearestEnemy` finds nobody for a
unit that answers `A_NO_SELF_ACQUIRE`, so an attack-move, a patrol and Hold Position keep him hidden as well.

Not measured: whether he walks through units during the fade (here he does, as `BOwk` is on), and what an attack of
his does that was under way as another invisibility hid him. Patrol and Hold Position under Wind Walk follow the
attack-move by analogy. One of the 32 pairs still differs: a scripted `smart` on a unit of a player slot the map does
not list only walks here ([#3041](https://github.com/saschb2b/open-work-work/issues/3041)).

While `BOwk` is active, both steering and final movement commits ignore dynamic unit collision but retain static terrain/building pathing. `S_StatusIsUndispellable()` treats `BOwk` as non-dispellable. The breaking attack reads Data C from the rawcode saved in `BOwk.data`, rather than assuming `AOwk`. Wind Walk and temporary Invisibility share `RF_HIDDEN`; removing either effect preserves the flag while the other remains active.

## Item invisibility data flow

```text
AIvi registry row
    -> CAbilityItemInvis
    -> S_SpellCurrentCode()
    -> AbilityData BuffID
    -> S_SpellDuration(code, 1, G_UnitIsHero(target))
    -> authored timed status with AIvi source identity
    -> existing temporary-invisibility break/detection rules
```

Tests use deliberately non-stock Dur/HeroDur values so this path cannot pass by hard-coding the stock potion duration.

## Save/load

No new edict pointer or callback field is introduced. Ghost uses an existing persisted `runtime.flags` bit, and Wind Walk uses the already-persisted `heroabilitystatus_t.data` field for applying-ability identity. Focused save/load tests cover both semantics so future serializer changes cannot silently drop them.

## Planned compatibility decisions for unresolved retail details

The remaining retail evidence is not precise enough to recover every low-level collision or animation-frame boundary. The rules below are the documented implementation policy for the still-unimplemented `Abur` work (`Aeth` is measured and implemented); they are not claims that those mechanics are already present in the runtime. Keep each policy centralized so later corrections remain local.

### `Aeth` Ghost (Visible)

`Aeth` does **not** grant invisibility and never enters the detector-gated visibility path. Measured in 1.29.2 with
probe maps (a Footman walking past each holder, a Peasant's `IssueBuildOrderById` of a Farm over it, a Sorceress's
Polymorph and a Shadow Hunter's Hex on a Footman given `Aeth` by `UnitAddAbility`):

| Holder | A Footman walking through | A Farm placed over it |
|---|---|---|
| own Sentry Ward (`Adt1,Aeth`) | straight through | placed |
| enemy Sentry Ward | straight through | placed |
| own Footman given `Aeth` | straight through | |
| own Sentry Ward with `Aeth` removed | about 75 around it | refused |
| own Footman, enemy Footman (no `Aeth`) | about 67 around it | refused |

Polymorph and Hex took the units given `Aeth` and put `Bply`/`BOhx` on them, so Immune to Morph Effects (DataA, 1)
does not shield from them. Measured in 1.29.2 for #2759: unit-vs-unit pass-through is strictly blocker-side for both
`Aeth` and `Agho` — a plain Peasant walked straight through a wall of 7 `Aeth` or 7 `Agho` Priests (`dy=0.0`), while
a Peasant carrying `Aeth` or `Agho` still detoured around 7 plain Priests (`dy=111.3`), and neither ability lets a
unit walk through buildings. Not measured: what DataA does and a holder with DataB 0.

The engine: `CAbilityGhostVisible` (`s_creep_abilities.c`) sets `UNIT_BALANCE_GHOST_VISIBLE` on its holder on
`A_UNIT_INIT`/`A_ENABLE`/`A_LEVEL_CHANGED`, and `UNIT_BALANCE_NO_BUILD_BLOCK` when its DataB (Does Not Block
Buildings) is not 0; `A_DISABLE`/`A_UNIT_REMOVE` clear both. `filter_blockers` (`s_move.c`) skips both
`UNIT_BALANCE_GHOST_VISIBLE` and `UNIT_BALANCE_GHOST_INVISIBLE` holders, so no mover collides with them, and
`G_LiveUnitBlocksBuild` (`g_building.c`) skips a unit with the second bit. The collision radius stays for combat,
targeting and overlays. Tests: `games/warcraft-3/game/tests/t_ghost_visible.c` and
`games/warcraft-3/game/tests/t_builder_wall_pathing.c`.

### `Abur` Burrow

`Abur` is a dedicated modal ability with four explicit states:

```text
NORMAL
  -> BURROWING
  -> BURROWED
  -> UNBURROWING
  -> NORMAL
```

Use **completion-boundary semantics** for the uncertain animation-frame details. Do not gradually apply gameplay properties during the animation. This gives deterministic behavior and a clean save/load contract while remaining easy to adjust if retail observation later establishes a different frame boundary.

On entry to `BURROWING`:

- stop the current move/attack action through the normal order lifecycle;
- lock new movement, attack, and spell/ability commits for the transition;
- keep the unit visible and otherwise in its normal regen/aura state until the transition completes;
- play/select the authored burrow transition sequence where available.

When the Burrow transition completes, enter `BURROWED` atomically:

- add the Burrow gameplay-invisibility cause;
- keep the unit stationary;
- reject manual attack and automatic acquisition;
- apply authored Burrow regeneration (stock Fiend/Beetle values are test expectations, not hard-coded logic);
- suppress ordinary Blight regeneration so it does not stack with Burrow regeneration;
- exclude the unit as an aura recipient;
- expose the Unburrow command instead of Burrow;
- remain burrowed if detected: detection reveals the burrowed presentation but never cancels the state.

**Detectors reveal burrowed units (measured, #1813).** In 1.29.2 a Sentry Ward reveals Crypt Fiends burrowed 300,
600, 850 and 1000 away from it, just as it reveals invisible Shades at those distances: `IsUnitInvisible` false,
`IsUnitVisible` and `IsUnitDetected` true for the ward's owner. A Shade's True Sight reveals burrowed Fiends 300 and 600
away (probe `tools/parity/probes/unit-detection-reach.j` for the reach, `tools/parity/probes/unit-ward-burrow.j` for
burrowed units). The engine does the same through `S_UnitIsDetectedByPlayer` after the first scan
(#1725). In `unit-stealth-cargo.j` the ward never reveals the Fiends because 1.29.2 refused its `evileye` target
point, a rock doodad's unwalkable pathing ([Sentry Ward](sentry-ward.md#target-point)), not because
detection skips burrowed units.

On entry to `UNBURROWING`, retain the full `BURROWED` gameplay state for the duration of the transition. The unit therefore remains stationary, non-attacking, Burrow-regenerating, aura-ineligible, and detector-gated until Unburrow completes. When the transition completes, remove all Burrow gameplay modifiers atomically and return to `NORMAL`.

This deliberately chooses a conservative inverse contract: Burrow properties start only after Burrow finishes and end only after Unburrow finishes. It avoids a half-burrowed unit being simultaneously visible but using hidden-unit combat/regen rules, and it avoids frame-specific constants that are not supported by current evidence.

During either transition, incompatible new orders are rejected rather than cancelling the transition implicitly. Death/ability removal is an explicit inverse: cancel the transition, clear Burrow gameplay modifiers/timers, and continue the ordinary death/removal lifecycle without leaving stale invisibility, regen, aura, or movement state. Save/load must preserve the modal state and remaining transition time if Open Work Work supports saving during the transition.

Fully burrowed units are treated as stationary modal units, not merely invisible normal units. Systems with state-specific eligibility (for example transport/teleport mechanics) should query a centralized `S_UnitIsBurrowed()`-style predicate rather than checking `Abur`, `RF_HIDDEN`, or unit rawcodes independently.

### Confidence and future correction

High-confidence retail behavior remains authoritative: Burrow grants invisibility, prevents attacking, changes regeneration, does not stack normal Blight regeneration, and excludes aura effects. The exact Burrow transition boundaries are explicit Open Work Work compatibility decisions based on the best available feedback rather than claimed retail facts. If controlled retail testing later disproves that choice, update this section and the single owning policy/state machine together.

## Verification

Focused automated coverage lives in:

- `games/warcraft-3/game/tests/t_spell.c`: authored Wind Walk duration/cooldown, `AOwk`/`ANwk` procedure coverage, undispellable `BOwk`, applying-rawcode save/load, overlapping Wind Walk/temporary-invisibility expiry, and Ghost aura exclusion through the shared gameplay-invisibility contract.
- `games/warcraft-3/game/tests/t_collision.c`: Wind Walk movement through a live unit while retaining the normal movement order path.
- `games/warcraft-3/game/tests/t_wind_walk_fade.c`: the fade, what enemies and their missiles do during and after it, his own attacks and spells in it, a saved fade.
- `games/warcraft-3/game/tests/t_wind_walk_hold.c`: the cast ends an attack (ordered, and a creep's own cast, once), and an idle Blademaster under it acquires no enemy until it ends.
- `games/warcraft-3/game/tests/t_items.c`: non-stock `AIvi` Dur/HeroDur/BuffID, selection/control while active, timed expiry/recast and break cleanup, invalid dead-carrier use, and rejection without visibility changes when the status table is full.
- `games/warcraft-3/game/tests/t_spell.c`: non-stock `Aivs` BuffID, temporary-invisibility break/expiry ownership, and Wind Walk overlap in both expiry orders.
- `games/warcraft-3/game/tests/t_shadowmeld.c`: owner ghost alpha for timed invisibility.
- `games/warcraft-3/game/tests/t_game.c`: a moving Binv unit keeps revealing newly entered fog.
- `games/warcraft-3/game/tests/t_wards.c`: Ghost lifecycle, player-relative invisibility, and save/load.

When validating locally, use focused patterns before the full suite, for example:

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.wind_walk*'
make test-wc3-engine WC3_PATTERN='wc3_collision.wind_walk*'
make test-wc3-engine WC3_PATTERN='wc3_items.invisibility_item*'
make test-wc3-engine WC3_PATTERN='wc3_spell.ghost*'
make test-wc3-engine WC3_PATTERN='wc3_save.ghost*'
```

This implementation was designed to consume normalized Warcraft data rather than hard-coded unit rawcodes or stock numeric tables, preserving ROC/TFT/custom-object compatibility at the existing accessor boundary.
