# WC3 Ability, Buff, And Item Presentation Effects

## Contract

For the gameplay distinction between an ability and its applied buff, including
the demo's `Ablo`/`Bblo` Bloodlust registrations, see
[Abilities versus buffs](demo-ability-classes.md#abilities-versus-buffs).

Warcraft III gameplay owns effect timing and semantics. The renderer never decides that an art model deals damage, heals a unit, applies a buff, or consumes an item. Game code first performs or validates the simulation action and then requests presentation by Warcraft rawcode and effect slot.

The game-side effect selector is `wc3EffectType_t` in `games/warcraft-3/game/g_local.h`:

| Effect type | Warcraft presentation field |
|---|---|
| `WC3_EFFECT_EFFECT` | `EffectArt` / `Effectart` |
| `WC3_EFFECT_TARGET` | `TargetArt` / `Targetart` |
| `WC3_EFFECT_CASTER` | `CasterArt` / `Casterart` |
| `WC3_EFFECT_SPECIAL` | `SpecialArt` / `Specialart` |
| `WC3_EFFECT_AREA_EFFECT` | `AreaEffectArt` / `Areaeffectart` |
| `WC3_EFFECT_MISSILE` | `MissileArt` / `Missileart` |
| `WC3_EFFECT_LIGHTNING` | dedicated `LightningData.slk` ribbon path; ability code selects authored lightning rawcodes and shared rendering consumes resolved endpoints |

`games/warcraft-3/game/units/g_effects.c` is the common WC3 presentation entry point. It keeps content selection in the game module: it resolves an art path, registers that model, and exposes the result as an ordinary game edict. No spell rawcode or WC3 effect category is added to shared engine state.

This is adjacent to, but intentionally different from, `entityState_t.effect/effect_flags`: that compact server-selected effect channel is useful when presentation is an attribute of another entity, such as building damage fire. Spell/JASS effects need independent handles and lifetimes, so they are represented by independent edicts instead.

See also [Server-Selected Presentation Effects](../../architecture/server-selected-effects.md) and [Inventory And Items](inventory-and-items.md).

## Faerie Fire And Wand Of Shadowsight Vision

Faerie Fire (`Afae`, `Afa2`, and creep `ACff`) applies the `Bfae` status with
an authored armor reduction and a unit-specific vision mark. The TFT Wand of
Shadowsight (`wshs`/`Ashs`) applies its `Bshs` status and the same vision mark,
without Faerie Fire's armor reduction. Both casts record the caster's player
number as `status.data = player + 1` (zero means no vision source).
The fog-of-war entity visibility/hover gates read the active status directly,
including the remaining duration, and grant vision to that player and players
receiving their shared vision. `IsUnitVisible` queries the same current-visibility
gate (rather than the explored-building snapshot rule). The sight follows the target as it moves away,
including into unexplored terrain; it does **not** reveal surrounding terrain,
turn into an area sight source, or act as invisible-unit detection. Script-hidden
and undetected invisible units still obey their independent visibility rules.

The `Bfae` status is authoritative for removal and persistence: expiry, dispel,
status replacement, target death, and save/load do not need a parallel sight
counter or thinker. Refresh/recast updates the casting player. Spell Steal
redirecting a negative `Bfae` status assigns the mark to the stealing player.

## Flare Gun

The TFT Flare Gun (`fgun`) grants the point-targeted `AIfa` ability. It uses the
same Flare execution as `Afla`: the item enters point targeting, and accepting a
point creates a timed reveal source owned by the user. The reveal radius and
duration come from the item ability's `Area1` and `Dur1` data, so the area reveal
and its lifetime remain data-driven. The Flare source also detects invisible
enemy units within the same authored radius. Detection lasts for the reveal's
full duration: 15 seconds for the `Afla` unit ability and 45 seconds for the
retail `AIfa` item ability. The item charge is consumed only after a point is
accepted. `wc3_spell.flare_reveals_invisible_unit_for_fifteen_seconds` covers
the `Afla` detection and expiry path.

The Crystal Ball (`crys`) uses `AIta` to reveal a selected point for the
authored `Dur1` duration and `Area1` radius. Its timed area source owns both
terrain reveal and invisible-enemy detection: entering units become detectable,
leaving units lose detection, and expiry removes both effects. Detection is
available to the owner and players sharing its vision. Unlike Dust, Crystal
Ball does not attach a lingering `Bdet` status to units present at cast time.
Installed TFT values are 10 seconds and 900. The retail Crystal Ball regression
checks targeting, entry, exit, viewer ownership, and expiry.

## Horn Of The Clouds

The TFT Horn of the Clouds (`sfog`) uses alias `AIfg` for Cloud of Fog
(`Aclf`). It accepts a ground point and applies the authored `Bclf` status to
enemy ranged buildings in its area. `S_HumanCanAttack` consumes that status,
and its duration expires with the authored spell lifetime. The status stops
the buildings from attacking.

## Data Flow

Ability-authored presentation follows:

```text
ability/rawcode + wc3EffectType_t + index
    -> G_AbilityEffectArt
    -> Ability Func configuration lookup
    -> alias field, then base AbilityData.code field as fallback
    -> comma-separated art selection
    -> G_RegisterModel
    -> independent effect edict
```

`G_AbilityEffectArt` first checks the requested ability alias. Custom ability aliases can therefore override their base ability's art. If the alias has no value, `AbilityData.code` is used as a fallback. If an art list contains multiple comma-separated paths, `index` selects the requested element; an out-of-range index falls back to the final configured element. Empty/`-`/`_` entries do not create effects.

Typed `AbilityBuffData` now retains the buff `TargetArt`, `SpecialArt`, `EffectArt`, and `Missileart` columns in addition to the existing icon/tooltip fields. If no ability Func value is found, the resolver checks the requested buff rawcode (and its buff `code` base row where present). This enables generic JASS/buff rawcode art lookup without making a buff model authoritative for gameplay lifetime. Attachment metadata and effect sounds are not normalized by this slice.

## Effect Edict Lifecycle

`G_SpawnModelEffect` creates an independent edict for a model path. `G_SpawnAbilityEffectAtPoint` and `G_SpawnAbilityEffectTarget` add the Warcraft ability-data lookup above it.

A target effect:

- copies the target's position/facing;
- uses `MOVETYPE_LINK` to follow the target;
- keeps the target's `spawn_time` as a generation guard so a recycled edict slot cannot become the new attachment target;
- frees itself if that target ceases to be the same live edict.

A point effect uses the supplied world X/Y and `CM_GetHeightAtPoint` for Z.

Temporary effects try `birth`, then `stand`, and free when that sequence completes. If neither sequence exists, the temporary edict is freed rather than leaked indefinitely.

Persistent effects try `birth`, transition to looping `stand`, and remain until `G_DestroyEffect`. Destruction
detaches the effect and attempts `death`. If a point effect is destroyed on its creation tick and has no Death
sequence, it plays its initial Birth or Stand once and frees its edict at the end of that sequence. A repeated
destroy leaves that playback in progress. Later destruction without Death frees the effect immediately.
The [timed retail probe](leak-cleanup-idioms.md#same-frame-point-effects) compares the drawn art with coordinate
readback after destruction.

`G_EffectSetAttachment` turns every attachment string but `origin` into a socket name (`hand,left` becomes
`Hand Left`) and sends it with `EF_NAMED_ATTACHMENT`, the parent's entity number in `hover_value` and the name in
`s.name`. The renderer (`R_W3ResolveAttachmentMatrix` in `r_game.c`) puts the effect on the parent model's first
visible attachment whose name starts with it, case-insensitively, so `Overhead` finds Footman's `OverHead Ref`.
`overhead` also keeps its old height in the effect's own origin (the unit's radius x 2.5), which the renderer uses
when the parent model has no such attachment or is not in the scene. Covered by `t_effect_overhead_attach.c` and
`renderer_game.overhead_art_sits_at_the_parents_overhead_ref`.

### Size and place on a unit

Measured in 1.29.2 for [#3109](https://github.com/saschb2b/open-work-work/issues/3109) with
`tools/parity/probes/input-effect-scale.j` (pictures of both engines, stages s1 to s11):

- **The art is as large as its unit.** Aura rings, buff art and `AddSpecialEffectTarget` at every socket take the
  unit's live scale: an Ogre Lord's `modelScale` 1.7, `SetUnitScale` (which replaces that value, and whose first number
  counts for all three axes), or Avatar's growth, also when the unit changes size after the art. Ours kept 1.
- **`BlzSetSpecialEffectScale` does nothing to art on a unit**, at once or later. It works on art on the ground.
- **The art stands where the unit is drawn.** A Footman's model stands half a cell south-west of its point
  ([even footprints](pathing-footprint.md#model-and-selection-circle)); ours left origin art on the point.
- **A socket's bone turns the art.** A treasure chest on a Footman's hand or head leans with it; ours stood upright.

`G_PoseAttachedEffect` (`units/effect_attach.c`) writes the unit's scale and `WC3_PositionModel`'s shift into the
snapshot of linked art, and into the art itself when `G_DestroyEffect` takes it off. `R_W3ResolveAttachmentMatrix`
uses the socket's whole matrix, without the parent's scale, which the art's own snapshot already has. No field of the
snapshot or the save is new. Tests: `t_effect_unit_scale.c`, `renderer_game.socket_art_turns_and_scales_with_the_parents_bone`.

Still different, with what 1.29.2 does:

- Art whose `DestroyEffect` plays a Death sequence goes on walking with its unit, and takes its later scale.
  Ours stays behind.
- Art on `origin` sits at the model's `Origin Ref`, which is 64 below a Gryphon Rider's origin, 73 below a Zeppelin's
  and up to 45 above a building's. Ours sits at the unit's own origin.
- A script's socket name ends at its first comma and its words count in any order: `hand,left` is `hand`, the first
  hand in the file (a Footman's right), `left hand` is the left one. A name the model lacks, like `weapon` or `nosuch`
  on a Farm, takes the model's first socket (`Overhead Ref`). The data's `Targetattach=hand,left` does mean the left.
- `AddSpecialEffectTarget` on an item shows nothing, at `origin` and `overhead`.

### Buff target art

Every buff shows its `TargetArt` at its `Targetattach` while it lasts, whichever ability applied it, as 1.29.2 does
(117 buff sections of the 1.29.2 `Units\*AbilityFunc.txt` name one; Earthquake's `BOeq` marker is one that no
ability code draws). `unit_applystatus` (`m_unit.c`) sets `WC3_STATUS_BUFF_TARGET_ART` when `G_BuffHasTargetArt`
(`g_effects.c`) finds one, and `G_SpawnStatusEffectTarget` spawns it, one model (or one per `Targetattachcount`) per
buff and unit, tagged with the buff in `status_effect_code`:

- **An ability rawcode is no buff.** Some abilities keep their own rawcode as a status marker; its section's
  `TargetArt` is the spell's one-shot impact art, so `G_BuffHasTargetArt` skips every code with an `AbilityData` row.
- **Only `TargetArt` counts.** A buff's `EffectArt` is a one-shot: 17 buffs name only that, most of them a summon's
  expiry puff (`feralspiritdone.mdl` on `BOsf`). An empty or `_` entry names none (`Bdet`, `BHav`).
- **Removal is by the tag.** Expiry, dispel, transfer and death (`unit_statusdeath`) destroy the buff's tagged art
  unless another live slot of the same buff remains. The flag does not gate it: producers that rewrite `buff_flags`
  after applying (Faerie Fire) left their art behind otherwise.
- **Applying the same buff again keeps the model playing.** Earthquake reapplies `BOeq` every second; destroying the
  art on that replacement restarted its birth animation each time.
- **Producers that still ask** (`unit_status_enabletargetart`, about 30 call sites) find the existing model and get
  no second one. Producers that drew the buff's model themselves no longer do: Unsummon's `Buns` and Phoenix Fire's
  `Bpxf` per-hit copy. Life Drain draws `Bdcl`/`Bdtl` through its channel. The same live channel
  supplies [the two script markers](drain-channel-pulses.md#life-drain-visual-ownership).
- **Saves** keep the effect edict with its tag, so a loaded buff's art still leaves with it.

`games/warcraft-3/game/tests/t_buff_target_art.c` covers it (fixture sections in the test archive's
`Units/OrcAbilityFunc.txt`).

### The fires of Immolation

Each kind keeps the first buff of its row's `BuffID` on its holder, and that buff's art is the fire (#3156). Measured in
1.29.2 with `GetUnitAbilityLevel` and pictures (`tools/parity/probes/input-immolation.j`):

| Ability | Stock units | Buff | Fire on the holder | Burn on a unit it hits |
|---|---|---|---|---|
| `Apig` | Fire panda (`npn1`, `npn4`) | `Bpig` | `ImmolationRedTarget` at the chest | `ImmolationRedDamage`, chest |
| `ANpi` | Infernal | `BNpi` | none, the model has its own | `ImmolationDamage`, head |
| `AEim`, `ACim` | Demon Hunter, Illidan, Salamander | `BEim` | `ImmolationTarget` | `ImmolationDamage`, head |
| `AIcf` | Cloak of Flames | `BIcf` | `ImmolationTarget` | `ImmolationDamage`, head |

`immolation_buff` (`s_immolation.c`) reads the row, so a map's own buff counts. ROC's table has no `BuffID` column,
there the family's stock buff stands in. Every kind wore `BEim` before: the panda burned green, the Infernal in a fire
it has not, and a script asking for `Bpig` or `BNpi` found nothing. A unit with a permanent and a lit Immolation shared
one status for both; now each has its own, and only one of them burns a unit
([one source of a kind](status-effects.md#a-paused-or-hidden-unit), #3202).

**Its beat** (#3216, `input-immolation.j`, `fire-again.j`). The first burn comes 0.01 s after the lighting, then one each
second; here it came a second late. A fire put out 1.3 s in and lit again at 1.5 s burns a unit it had burned first at
2.51 s, for the old burn's mark still lies on it.

**Put out by a script** (`fire-back.j`, `fire-return.j`). `UnitRemoveBuffs` and `UnitRemoveAbility(u, 'BNpi')` put a
permanent fire or a cloak's out at once, without an order. It is back, inside the call, when

- a unit of the same player is made, killed, given away or taken away (`RemoveUnit` at the removal's end), or a research
  of that player is set;
- its holder is given to another player, paused and unpaused, or revived;
- the ability is removed and added, or the cloak dropped and picked up.

Hiding and showing the holder does not light it. Here it was lit again at the next frame. `S_PutOutFire` marks the
holder (`UNIT_FLAG_FIRE_OUT`, `UNIT_FLAG_CLOAK_OUT`), `S_RelightFires` runs at those events and asks
`level.fires_out` first. Tests: `wc3_fire_relight.*`, `wc3_pulse_marks.*`, `wc3_immolation*`.

## Production Callers

The following existing abilities now use the common resolver rather than owning separate art-path lookup code:

- Holy Light: `WC3_EFFECT_TARGET` on the affected unit.
- Blink: `WC3_EFFECT_SPECIAL` before relocation and `WC3_EFFECT_AREA_EFFECT` after relocation.
- Immolation (`AEim`, `ACim`, `ANpi`, `Apig`) and Cloak of Flames (`AIcf`): `G_SpawnBuffSpecialArt` spawns the
  `Specialart` of the [buff its row names](#the-fires-of-immolation) as a one-shot at its `Specialattach` on each unit a pulse damages; a unit the
  pulse does not hurt (spell immune, out of Area) shows none.
- Devotion Aura and Unholy Aura: the ability `TargetArt` is one persistent `WC3_EFFECT_TARGET` on the owner (the ground pattern). The winning buff `TargetArt` is a second persistent `WC3_EFFECT_TARGET` on each recipient (the soft glow). ROC has no `BuffID` column, so recipients already show the ability art and the owner does not spawn a second copy. See [Aura Targets And Overlays](aura-targets-and-overlays.md).
- regeneration auras (`Aoar`, `Aabr`, `Aarm`, including Fountain aliases): the
  selected recipient `buffID` supplies persistent `WC3_EFFECT_TARGET` art while the
  recipient remains inside the live aura.
- Natural Neutral Hostile creep sleep: persistent hidden `ACsp` `WC3_EFFECT_TARGET`
  attached at `overhead`; wake/behavior replacement destroys the effect through
  the same independent-effect lifecycle.  See [Neutral Creep Sleep](creep-sleep.md).
- Haunted Gold Mine (`Abgm`): one persistent `WC3_EFFECT_EFFECT`, a rune circle, for
  each mining-ring slot, DataD from the mine's own origin and facing it. The ability
  owns them, whether or not a Gold Mine lies below
  ([#3087](https://github.com/saschb2b/open-work-work/issues/3087), measured in 1.29.2
  with `tools/parity/probes/input-mine-circles.j`): they go with `RemoveUnit` and
  `UnitRemoveAbility`, and a Farm given `Abgm` gets them. A killed mine keeps them for
  its `UnitData.death` (3 s), until the ruin starts to decay. A hidden mine keeps them,
  and a mine moved or scaled by a script leaves them as they lie.
- Wisp Harvest (`Awha`): persistent `WC3_EFFECT_TARGET` follows the reserved
  tree and uses `DataC` as its vertical attachment offset. The same effect
  carries authored `EffectSoundLooped`, so retask/removal destroys the model
  and stops the looping harvest sound through one lifecycle.
- Moon Well (`Ambt`): persistent race-indexed `WC3_EFFECT_EFFECT` follows the
  well and uses `DataD * mana fraction` as its vertical offset; successful
  replenish also emits temporary caster/special art. The authored `MoonWell`
  model has no mana-level animation: `MoonWellTarget` supplies the water plane.
  RoC stores the height as `Data14=30`, while TFT stores `DataD=30`; both
  ability-function tables point to the same `MoonWellTarget.mdl` art (the MPQ
  asset is `.mdx`). Its finite `Stand` sequence must remain visible at its last
  frame, and its effect think must keep applying the mana-dependent offset.
- Entangle Gold Mine (`Aent`): persistent `WC3_EFFECT_CASTER` follows the
  casting tree and is owned by the entangled overlay so mine teardown removes
  it deterministically. The overlay separately owns the caster/ability
  relationship used for hidden/permanent command state, so gameplay semantics
  do not depend on an art field being present.
- Thunder Bolt / Fire Bolt: `WC3_EFFECT_MISSILE` supplies the existing projectile edict's model; projectile speed, tracking, damage, stun, and impact lifecycle remain in `s_thunderbolt.c`.
- supported immediate item abilities in `s_item.c`: `WC3_EFFECT_TARGET` after a successful gameplay effect.
- Scroll of Protection (`spro` / `AIda`): the item ability applies its authored
  area/duration `Bdef` status to allowed friendly targets and uses the same
  `TARGET` art resolver. Combat and the HUD derive the temporary armor bonus
  from the live status, so expiry needs no extra callback/save field.

These migrations are deliberately presentation-only. They do not change damage/healing calculations, target validation, projectile movement, or spell cooldown/mana behavior.

## JASS Effect Handles

`games/warcraft-3/game/api/api_effect.h` now routes the following natives through independent effect edicts:

- `AddSpecialEffect`
- `AddSpecialEffectLoc`
- `AddSpecialEffectTarget`
- `DestroyEffect`
- `AddSpellEffect`
- `AddSpellEffectLoc`
- `AddSpellEffectById`
- `AddSpellEffectByIdLoc`
- `AddSpellEffectTarget`
- `AddSpellEffectTargetById`

`AddSpecialEffect*` takes an explicit model path. `AddSpellEffect*` by rawcode resolves the ability's presentation
field; the forms that take a string [make no effect](ability-effect-sounds.md#lookup), as in 1.29.2.
Each JASS `effect` names a slot in `level.effects`. Its edict index and serial identify the art separately
from the target unit. Destroying an effect leaves the target's `model2` alone.

For point effects, `BlzSetSpecialEffectPosition` and `BlzSetSpecialEffectHeight` accept absolute Z coordinates.
`AddSpecialEffect` and `AddSpecialEffectLoc` use `GetLocationZ` at creation. In 1.29.2 the nearest W3E
corner supplies its water height when flagged wet and submerged. Otherwise the ground interpolates.
On a Lordaeron Summer map, give the dry and wet vertices at X −384 and −256 the same bed (−192)
and water level (96 before Water.slk). At X −352 all three calls read −192. At −320 they read 6.4.
Raising only the wet vertex's water level by 64 gives 70.4 at −320 and −288. At the opposite bank
the bed rises from −192 at 256 to 128 at 384, both wet flags set. X 320 reads −32, the interpolated
ground. See `wc3_jass_effect_water.*`. Explicit Z still permits submerged art.

Run `python3 tools/oww.py parity tools/parity/probes/effect-axes.j --record` on Lost Temple.
Each single-axis move replaces one coordinate of the **creation point**. After Position (10, 20, 30),
X = 310 gives (310, 200, 127.5). Height keeps the current XY. PositionLoc takes XY from the location
and restores creation Z even at (−3000, 80), where the ground is −0.5. None changes the baseline,
including across a timer tick. `s.origin2` aliases the current XY. The handle keeps the original XYZ.

`DestroyEffect` snapshots XYZ once and detaches the handle before starting any final animation.
The art can disappear immediately or keep playing past readback expiry. A frozen final sequence
resumes at normal speed so its end callback can free the art. The next allocation can
reuse an expired slot. The original serial keeps stale globals and hashtable entries isolated.
`effect-clock.j` checks the [five-second boundary](https://github.com/saschb2b/open-work-work/issues/2257)
on one clock. At exactly five seconds timers started before destruction still see the position.
Timers started afterwards see zero. Use `level.timer_at` inside a callback to distinguish subframe times.
In `effect-expiry.j` retail first reads zero at period 161 for all 16 start phases. Our timer rounds
31.25 ms to 31.3 ms, so 160 periods already span 5008 ms. The 10 ms control avoids that rounding.

`BlzSetSpecialEffectTime` seeks in seconds from the current sequence's start. The game writes the
millisecond frame inside the sequence's half-open interval and leaves playback speed alone. A missing
model has no sequence to seek. In `tools/parity/probes/effect-time.j`, 1.29.2 holds five Holy Bolts at
speed zero. At 0, 0.4, 0.8, 1.2 and 2 seconds the flash peaks in column two and fades toward the right.
The Farms above sample ten times those offsets. Only the last has raised scaffolding at 20 seconds.
The generated Birth fixture in `wc3_jass_effect_time.*` starts at 1001 ms to catch absolute frame writes.

In 1.29.2 the arguments to `BlzSetSpecialEffectOrientation` turn point art about **X, Y, Z** in
radians. Yaw tips the rider toward −Y, Pitch tips the horse's nose down and Roll turns it north.
The model matrix is `Rx(yaw) Ry(pitch) Rz(roll)` on column vectors (`Matrix4_rotate` with
`ROTATE_ZYX`). Unit facing uses different conventions. Each setter replaces its own component.
The snapshot heading carries Roll. Nonselectable point art has neither hover text nor a socket,
so its game-specific `hover_value` carries Yaw in the low half and Pitch in the high half, each
in 65536 steps per turn. The view matrix cache includes this value. Attached art follows its parent
and named sockets keep the parent number in that field.

Pack `tools/parity/probes/effect-rotation.j` into a new map using `maptool -script`. Run
`python3 tools/oww.py retail build/rotation.w3x --size 1024x768 --timeout 46 --do 'wait 30; shot axes'`.
At frame 480 here and in the retail shot the top row shows identity and single quarter turns.
The middle row repeats them through Orientation and sets Yaw twice. The front row shows
(0.6, 0.9, 1.3) together, separately in both orders, then with Pitch reset to zero.
An earlier control with all three angles at 1.5707963 gave different retail poses for reversed
calls at the Pitch singularity. This build retains the independent components there.

The Undead01 intro trace showed two `MassTeleportCaster` effects being added, but cleanup called `DestroyEffect` only for the later handle. The earlier JASS handle was overwritten and lost. Its flagged non-looping `Stand` now stops rendering at the sequence boundary, while its edict remains live because no `DestroyEffect` can reach it.

TODO: Decide whether the engine should diagnose or reclaim effects whose last JASS handle reference is overwritten. A variable reassignment alone does not prove the handle is lost; another JASS variable or array entry may still alias it. The JASS VM currently exposes global assignment names at its value-copy point, so an opt-in overwrite trace is feasible for globals; local and array assignments need additional instrumentation.

Weather effects use a separate map-lifetime handle/renderer path rather than effect edicts: W3I/W3R/JASS weather is keyed by `TerrainArt\Weather.slk`, carried in the per-frame game datagram, and emitted through the shared particle pool. See [Weather](weather.md) for the implemented fields and deliberate compatibility gaps. Warcraft lightning now uses the same ownership principle with a distinct endpoint registry: game code resolves `LightningEffect` rawcodes and endpoints, the datagram carries presentation-only `LIGHTNINGEFFECT` records, and `r_lightning.c` resolves `Splats\LightningData.slk` into a generic camera-facing textured ribbon. Ability bolts retain entity pointers plus spawn-generation identities so their endpoints follow moving units safely after save/load; explicitly positioned JASS bolts remain coordinate-driven. Lightning remains separate from the MDX model-effect resolver because it has two moving endpoints rather than one model transform.

## Item Use And Charges

`IsItemIdPowerup` and `IsItemIdPawnable` read the loaded type's `ItemData` flags, including map overrides.
An unknown item ID returns false. The Manual of Health is a powerup and pawnable, and its merchant stock flag is
false. `SetItemPawnable` affects `IsItemPawnable` for that item instance. The type query keeps the authored value.
These are the type checks used by `CheckItemcodeStatus` in Blizzard.j. [#2020](https://github.com/saschb2b/open-work-work/issues/2020)

Item object data remains authoritative for item properties. `abilList` is an
`ItemData.slk` column, so active command dispatch resolves it through the typed
`ItemData_t.abilList` row first. `FindConfigValue(itemRawcode, "abilList")` is
retained only as a compatibility fallback for custom/legacy data; that helper
searches TXT/INI configuration and is not an authoritative ItemData SLK lookup.
Item abilities without a target ([item aims](item-aims.md)) declare `AB_ITEM` and handle `A_ITEM_USE` when they can
synchronously report whether the gameplay effect actually happened. The
callback is append-only at the end of `ability_t`; existing dispatch-field
offsets must not be changed.

The inventory command walks `abilList` in authored order and uses the first registered ability it can handle. An item without a target runs in `G_UseItemNow` with its spell events around the effect ([an item without a target](script-item-use.md#an-item-without-a-target)). Command-backed uses end in `G_CompleteItemUse`:

```text
inventory click
    -> item ability validates carrier/state
    -> targeted spell command
    -> gameplay A_EXECUTE succeeds
    -> optional ability TARGET art
    -> EVENT_PLAYER_UNIT_USE_ITEM / EVENT_UNIT_USE_ITEM
         source = originating item
    -> charge/perishable completion
```

Speed-family powerups are a deliberate exception to inventory-slot insertion: `AIsp`/`AIsa`/`APsa` resolve directly against the acquiring unit, use authored `Area`/`Dur`/`HeroDur`/`BuffID`/target-mask data, and retain the consumed item handle until its queued events release it. Such a pickup reports a pickup, the item's death and a drop, and no use ([item life](item-life.md#death)). The active status drives movement to `Misc.MaxUnitSpeed` (including `war3mapMisc.txt` overrides) for its lifetime. `AIlu` Bundle of Lumber grants the authored `DataA` directly to the acquiring player (including negative custom-map amounts) without harvesting upkeep. `AIha` Healing Runes and `AImr`/`APmr`/`APmg` Mana Runes share that slot-free pickup lifecycle and apply authored immediate AoE healing or mana restoration to valid friendly units without requiring wounded or mana-depleted recipients. The `APrl`/`APrr` Resurrection Runes inherit Resurrection data from `AHre` and use authored `DataA`/`Area` to revive the requested number of nearby friendly ordinary corpses at full life, preferring higher-level corpses and then nearer equal-level corpses; Heroes retain altar revival and structures remain excluded. When no eligible corpse is nearby, they report the failed use and remain in the world. Other unsupported powerup families are not auto-consumed.

Rune of Shielding (`rsps`/`ANse`) grants authored `BuffID` (`BNss` in TFT) to eligible
nearby allies within authored `Area`. The status is an untimed, nonstacking
one-use shield. `S_TryBlockSpellShield` consumes it on supported hostile
unit-target spell resolution, including Thunder Bolt, Fire Bolt, and Death Coil impacts, while
Ensnare, Web, Finger of Death, beneficial spells, and point/area spells bypass it.
`ANss` Amulet recharge is still TODO; additional custom missile impact paths and
persistent buff TargetArt ownership remain separate coverage gaps.


Failed uses do not publish use-item events and do not consume a charge. For example, a single-target healing item used on a full-health target returns failure; the `AIha` area-healing powerup follows the separate behavior described above. Targeted item commands preserve the source item and its spawn generation while the shared spell path walks into range, so cancellation, a rejected target, or a stale/moved item cannot consume a charge accidentally.

`G_ConsumeItemCharge` remains the ordinary charge helper. `G_CompleteItemUse` adds event-context lifetime semantics: when a successful use consumes the final charge of a perishable item, the item leaves the carrier immediately but its handle remains valid until queued use-item events and any sleeping JASS response coroutine are finished. This is required for retail-style `GetManipulatedItem()` conditions such as Orc08's Soul Gem trigger. Non-perishable items decrement to zero and remain present.

`AIso` and `Asou` share the Soul Trap lifecycle in `skills/s_item.c`: successful targeted use keeps the target edict alive but out of world interaction, binds the filled `soul` item, reveals the carrier to the trapped unit's owner, and releases the target at carrier death. The stock target rules and Orc08 item-event identity are covered in [Inventory And Items](inventory-and-items.md#soul-gem-gsou-soul-aiso-asou); custom target-mask edge cases remain a separate parity area.

Spell command dispatch has a similar rawcode boundary: a WC3 FourCC held in a
`DWORD` is not a C string. Runtime lookup must convert it through
`GetClassName(code)` and `FindAbilityForCommand`, rather than casting `&code` to
`LPCSTR`. The latter reads beyond the four rawcode bytes and made a command such
as Holy Light (`AHhb`) fail or succeed depending on unrelated stack contents.

## Farseer Ability Notes

The uploaded Warsmash reference implements `AOcl` Chain Lightning and `AOsf` Feral Spirit, but does not register implementations for `AOfs` Far Sight or `AOeq` Earthquake. Open Work Work therefore uses Warsmash as the mechanical reference where it exists and keeps the latter two data-driven rather than claiming Warsmash parity.

Chain Lightning reads damage from Data A, target count from Data B, per-jump damage reduction from Data C, and jump radius from Area. Damage starts 250 ms after EFFECT and repeats every 250 ms on the skill hit clock (#1791). Each delayed jump chooses the nearest valid unvisited enemy in the authored jump radius that the caster's player [sees](lightning.md#where-the-next-bolt-goes), with edict order breaking exact distance ties. Internal no-client marker edicts retain pointer plus spawn-generation identity for every previously struck target, so delayed selection cannot jump back to an earlier unit or confuse a reused edict slot with that earlier unit. The chain remains capped at 32 targets. Every delayed jump rechecks the authored target mask as well as enemy/alive/range/visited state. Open Work Work applies target art for each struck unit, plays the authored one-shot `Effectsound`, and emits the ability's authored `LightningEffect` entries: index 0 for caster-to-primary-target and index 1 for later jumps. Their shape, ends and fade are in [lightning bolts](lightning.md). The same registry backs JASS `AddLightning`/`AddLightningEx`, movement, color, destruction, and hashtable/save identity. Unit-target spell clicks are accepted before the caster is in range: the caster follows the selected unit with the normal movement path and commits the spell once the authored cast range is reached. Replacing that movement order cancels the pending cast.

RoC 1.0's `Units\AbilityData.slk` has no `EfctID` or `LightningEffect` columns. Its `AOeq` effect class is therefore selected as `XOeq` by a compatibility shim; the stock `[XOeq] Effectart` in `OrcAbilityFunc.txt` points to `EarthQuakeTarget.mdl`. RoC 1.0 also omits `AOcl`'s lightning list, while `Splats\LightningData.slk` contains both stock rows. The compatibility shim maps lightning index 0 to `CLPB` and later indices to `CLSB`, matching the 1.29-authored `LightningEffect=CLPB,CLSB` list. Both shims are compiled only with `BZ_COMPAT_WORKAROUNDS` and log once when used. 1.29's `AOeq` row directly provides `EfctID1` through `EfctID4` as `XOeq`.

Far Sight snapshots the casting player, target point, authored Area, and normal duration into an independent thinker. The thinker owns expiration, while `G_FowUpdate` reapplies the active reveal after rebuilding ordinary unit sight and before script fog modifiers, so frame ordering cannot reduce Far Sight to a one-frame reveal. The reveal uses the existing shared-vision propagation in `G_FowSetStateRadius` and no longer depends on the caster remaining alive after the cast. The same live Far Sight thinker is a player-aware true-sight source: the casting player and players receiving that player's shared vision can detect invisible units inside its authored Area for the same saved lifetime. Known gameplay invisibility (`Apiv`, `Binv`, `BOwk`, Sentry Ward, or Stasis Trap) is evaluated per viewer for networking, selection, automatic acquisition, attack continuation, and spell target checks; owners/shared-vision allies retain access and hostile viewers require true sight. `RF_HIDDEN` is cleared only in an eligible viewer's outgoing snapshot, so detection cannot accidentally expose cargo, mine workers, training/revival placeholders, or other non-invisibility users of that broad render flag. The thinker now also owns the authored persistent `Areaeffectart` (falling back to `EffectArt`) plus one-shot/looped ability sound presentation and destroys that presentation on expiry.

Feral Spirit reads its summoned unit from UnitID, count from Data B, lifetime from the normal duration field, and spawn distance from Area. Recasting kills surviving summons created by the caster's previous `AOsf` cast, then creates the new summons at the same authored point in front of the caster ([measured](summon-spots.md)). Spirit Wolves and Rexxar/Beastmaster summons (`ANsg` Grizzly, `ANsq` Quilbeast, `ANsw` Hawk, and campaign `Arsg` Misha / `Arsq` Quilbeast) use the BuffID’s EffectArt or the unit’s SpecialArt fallback as a one-shot on creation and magical disappearance. On expiry and combat death they preserve ordinary death events/food/bounty cleanup, then retire the hidden body without blood, the Death animation/sound, or a corpse. During Spirit Wolf recast, both the outgoing wolves and incoming summons show the magical burst, matching retail replacement behavior. Other timed-life summons keep their existing death presentation. The generic attack path consumes stock creep Critical Strike (`ACct`), which makes the authored Dire/Shadow Wolf critical-strike ability functional. Stock Permanent Invisibility (`Apiv`) is registered as a passive and represented by a dedicated per-unit reveal deadline instead of `RF_HIDDEN`: after the authored transition time on spawn the unit is invisible to hostile viewers unless detected, while starting an attack or committing a spell restarts that authored reveal/transition window. Undetected units are excluded from hostile automatic acquisition, ongoing hostile attack validity, unit-target spell validation, networking, and selection; owners/shared-vision allies retain access, and Far Sight/passive detectors expose the unit only to the corresponding viewer. A zero authored transition keeps the unit continuously invisible across attacks/casts, while a negative transition disables entry into permanent invisibility. The reveal deadline is authoritative saved state, so save/load cannot make a revealed Shadow Wolf vanish early or reset its transition.

Force of Nature (`AEfn`, the creeps' `ACfr` and a map's copies) needs one tree inside its Area. It fells every tree there and makes as many
Treants as trees, up to Data A ([where they stand](summon-spots.md)). With fewer trees it makes fewer Treants and still spends the whole cost and cooldown. The hero probe
(`build/retail/heroprobe.py nightelf`, issue #1374) had a rank 1 Keeper (2 Treants) cast on a lone tree: one Treant.
The engine used to refuse any area with fewer than Data A trees (`force_of_nature_validate` in `s_summon.c`,
`wc3_force_of_nature_trees.*`).

Earthquake remains a fixed-point channel. Data A supplies the initial effect delay, Data B supplies per-second structure/destructable damage, Data C supplies movement-speed reduction, `Area` supplies the affected radius, and normal duration controls channel lifetime. The retail masks for both `AOeq` and `SNeq` are exactly `ground,structure,debris,tree`; neither row authors `enemy`, `friend`, `neutral`, `air`, `organic`, `mechanical`, `ancient`, `ward`, `vulnerable`, or `invulnerable`. Ground units and structures use those unit categories, while destructables are admitted through `tree` and `debris`. The absence of a relationship token means the data does not author a friend/enemy/neutral restriction, and the generic mask rule (ours and Warsmash's `canBeTargetedBy`) reads that as "any player". That matches the original release, where Earthquake damaged the caster's own buildings; a later Blizzard patch stopped that without changing the mask (reported by a contributor; the patch number is not recorded here). The default build follows the patched rule: with no authored relationship token, `earthquake_allows_unit` admits enemies only. That rule is about building damage alone: the slow (`BOeq`) goes onto every ground unit in the area, the caster's own, allied ones and the Far Seer himself included, as 1.29.2 put it on the Far Seer and his own Footman from 1.0 to 27.0 s (`hero-effects-orc.j`, round "Earthquake", #1790; test `t_earthquake_own_units.c`). Each pulse sets the slow to 2.0 s (`EARTHQUAKE_SLOW_SECS`): 1.29.2's ended 2.0 to 2.2 s after the last pulse at the probe's 0.2 s poll, the engine's 1.5 s ended 0.6 s earlier. A unit or building is in the area when its collision circle reaches into it ([area spell reach](area-spell-reach.md)): 1.29.2's Scout Tower about 310 from the centre of a 250 Earthquake took 50 a second, which the engine never dealt. `make WC3_EARTHQUAKE_FRIENDLY_FIRE=1` builds the pre-patch behaviour, the authored mask as written. `wc3_spell.earthquake_retail_mask_is_enemy_only_and_reaches_invisible_units` asserts whichever rule the build selects. The movement path consumes the active `BOeq` reduction for ordinary and group-speed calculations and preserves Warcraft's 140 minimum speed for units authored faster than that threshold. The unit speed limits apply after it ([movement speed and its limits](unit-stat-modifiers.md#movement-speed-and-its-limits)), so under the stock `MinUnitSpeed=150` a shaken unit walks at 150.

Each pulse applies the second authored BuffID, stock `BOea`, to affected buildings for one second. In the 1.29.2
probe for #2064, the damage callbacks at 0.80, 1.80 and 2.80 s already see the buff. The caster's undamaged Scout
Tower receives it too. Stopping at 3.10 s leaves the final building buff until 3.80 s, while the land-unit slow
remains active until its separate two-second timer ends.

### Earthquake retail presentation chain

The retail object-data chain is `AOeq.EfctID1=XOeq`; the ability audit exposes that field as `EfctID=XOeq`. `SNeq` also has `EfctID1=XOeq`. No separate `Effects` field appears in the inspected ability row; the retail reference is `EfctID`. The presentation fields from `Units\\OrcAbilityFunc.txt` and object data are:

The data check used the repository's `War3.mpq` and `War3x.mpq`; the relevant ability rows agree between those archives.

| Rawcode | Art | TargetArt | CasterArt | EffectArt | AreaEffectArt | SpecialArt | MissileArt | Buffs | EfctID | Effectsound | Effectsoundlooped |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `AOeq` | button `ReplaceableTextures\\CommandButtons\\BTNEarthquake.blp` | — | — | — | — | — | — | `BOeq,BOea` | `XOeq` | — | — |
| `BOeq` | — | `Abilities\\Spells\\Orc\\StasisTrap\\StasisTotemTarget.mdl` | — | — | — | — | — | — | — | — | — |
| `BOea` | — | — | — | — | — | — | — | — | — | — | — |
| `XOeq` | — | — | — | `Abilities\\Spells\\Orc\\EarthQuake\\EarthQuakeTarget.mdl` | — | — | — | — | — | — | `EarthquakeLoop` |

`AOeq` also has `ResearchArt=ReplaceableTextures\\CommandButtons\\BTNEarthquake.blp`, which is a research icon rather than world presentation. The archive contains the effect model as `Abilities\\Spells\\Orc\\EarthQuake\\EarthquakeTarget.mdx`; the authored `.mdl` path resolves to that asset through Warcraft's model-path lookup. `SNeq` has the same `EfctID` and is an alternate ability row, not an assumption based on rawcode spelling. No `Effectsound` is authored on these rows. The table's `—` means no populated presentation value was found in the inspected retail rows/config.

The model has `SEQS` Birth (167–1200), Stand (1233–10274), Death (62300–63267), four `TEXS` paths (`Textures\\EQ_Rock2.blp`, `Textures\\Dust5A.blp`, `Textures\\LavaLump.blp`, `Textures\\Red_Glow3.blp`), two `PRE2` emitters, one `EVTS`, and no `PREM`, `RIBB`, `ATCH`, or `LITE`. Its eight event objects are all root nodes with no parent and no global sequence:

| Event name | Family / key | Sequence | Node pivot (model units) | Data lookup |
|---|---|---|---|---|
| `SNDXAEQK` | `SND`, frame 167 | Birth | `(-5.516, 11.992, 91.675)` | `AnimLookups` `AEQK` -> label `Earthquake` -> `AnimSounds` `Earthquake` -> `Abilities\\Spells\\Orc\\EarthQuake\\EarthquakeRock.wav` |
| `UBRATHND` | `UBR`, frame 1033 | Birth | `(7.568, 7.219, 12.750)` | `UberSplatData` `THND` |
| `UBRbTHND` | `UBR`, frame 1300 | Stand | `(173.838, -24.387, 12.750)` | `UberSplatData` `THND` |
| `UBRdTHND` | `UBR`, frame 2801 | Stand | `(-130.571, -182.247, 12.750)` | `UberSplatData` `THND` |
| `UBReTHND` | `UBR`, frame 4559 | Stand | `(-130.571, 180.168, 12.750)` | `UberSplatData` `THND` |
| `UBRfTHND` | `UBR`, frame 5922 | Stand | `(95.024, 91.402, 12.750)` | `UberSplatData` `THND` |
| `UBRgTHND` | `UBR`, frame 7979 | Stand | `(-109.460, -57.197, 12.750)` | `UberSplatData` `THND` |
| `UBRcTHND` | `UBR`, frame 9787 | Stand | `(125.551, -125.525, 12.750)` | `UberSplatData` `THND` |

There are no `SPN`, `SPL`, or `FPT` events, so the stock chain has no nested child model and does not use `Splats\\SplatData.slk`. `UberSplatData.slk` row `THND` resolves to `ReplaceableTextures\\Splats\\ThunderClapUbersplat.blp`: `Scale=280`, `BirthTime=0.2`, `PauseTime=2`, `Decay=2`; Start/Middle/End RGB are all 255 and alpha is 0/255/0. `BlendMode=1`, which 1.29.2 does not read in this table: the cracks are blended like any mark ([splats in 1.29.2](mdx-event-objects.md#splats-in-1292)). `Sound="NULL"` is the table's empty sentinel and does not name a sound. The generic warning now treats `NULL`, `-`, and `_` as empty optional sound values.

The renderer already handles the stock model's `PRE2`, `SND`, and `UBR` shapes generically. It resolves event rows in renderer asset scope, so map archive overrides keep their normal priority. The game-side area presentation follows the selected `AbilityData.EfctID` when direct ability fields do not provide art or sound: direct ability values keep precedence, then the effect object's `AreaEffectArt`/`EffectArt` and one-shot/looped sound fields are considered. This makes the `XOeq` model and loop sound data-driven; the model's `SNDXAEQK` supplies the one-shot rock sound. The model presentation uses the existing effect-entity path; the separate provisional terrain pulses are described below.

For in-game visual checking, active Earthquake ticks also emit provisional `TerrainDeformRandom`-shaped pulses centered at the cast point. They use authored `Area` for radius and guessed values of ±48 height units, 200 ms update interval, and 1000 ms lifetime. These are explicitly unverified presentation guesses, not claims about retail Earthquake or `Oeq4`; see [Terrain Deformation](terrain-deformation.md).

For the generic event parser and renderer contracts, see [MDX Event Objects](mdx-event-objects.md); this Earthquake chain uses its `PRE2`, `SND`, and `UBR` paths and does not exercise `SPN`, `SPL`, or `FPT`.

`BOeq` is a buff class (`CBuffEarthquake`) and authors `TargetArt=Abilities\\Spells\\Orc\\StasisTrap\\StasisTotemTarget.mdl` with `Targetattach=overhead`; `BOea` is a buff class (`CBuffEarthquakeAoe`) listed alongside `BOeq` on `AOeq`, but has no corresponding art fields in the inspected Func data. Those authored buff-target fields are distinct from the `XOeq` area model. Each unit slowed by `BOeq` shows that overhead model while the slow lasts, through the generic [buff target art](#buff-target-art). `XOeq` is an effect class (`CEffectEarthquake` in extracted retail class metadata), not a buff rawcode; its `EffectArt` selects the model whose `UBR` events resolve terrain decals. These facts establish an effect-object-to-model-to-UberSplat data chain, but do not establish whether the executable also treats `XOeq` as gameplay state, how it owns the model's lifetime, or whether it reads `Oeq4`.

### Earthquake data questions still open

`AbilityMetaData.slk` defines `Oeq4` as `AbilityData` Data index 4, displays it as `Final Area`, permits `0..99999`, and lists `AOeq,SNeq` as supported IDs. Both stock rows have `Area=250` and `Oeq4=250`. The equality does not establish that `Oeq4` is a radius or an effect scale; no reliable executable/runtime read site was recovered. Its semantics remain unresolved, and the provisional deformation pulse does not read it.

| Retail row | Area | Oeq1 / Oeq2 / Oeq3 / Oeq4 | Duration | EffectArt / AreaEffectArt | BuffID | EfctID |
|---|---:|---|---:|---|---|---|
| `AOeq` | 250 | `0.5 / 50 / 0.75 / 250` | 25 | no direct value / no direct value | `BOeq,BOea` | `XOeq` |
| `SNeq` | 250 | `0.5 / 50 / 0.75 / 250` | 25 | no direct value / no direct value | `BOeq` | `XOeq` |

These values are identical for the timing, damage, slow, area, and effect reference; the buff list differs. The model and loop sound are inherited through `EfctID=XOeq`, as described above.

The retail data establishes that `AOeq` lists both `BOeq` and `BOea`, while `SNeq` lists only `BOeq`. The class metadata identifies them as buff classes, but does not establish `BOea`'s gameplay contribution. Overlapping casts and modified `Oeq3` values were not tested in retail. Open Work Work's shared status storage replaces/refreshes an existing status with the same buff rawcode unless a `BuffStackType` override says otherwise; this is a code fact, not evidence of retail stacking behavior. No Earthquake-specific stacking rule was added.

Lightning's shape, texture run, ends and lives are in [lightning bolts](lightning.md). The shared registry also owns JASS lightning handles, so spell and script bolts use the same renderer and save/hashtable identity.

Persistent ability state stays in its owning procedure: `CAbilityPermanentInvisibility` receives spawn, add, remove, and level-change messages, while projectile physics publishes an impact message that lets `CAbilityDefend` own missile reflection. The renderer caches every missing `LightningData.slk` row for the current map, so alternating unresolved effect IDs do not produce per-frame warnings.

## Known Gaps

The following are deliberately outside this implementation slice:

- attachment points beyond the first case-insensitive prefix match (`g_effects.c`);
- playback of `EffectSound` and `EffectSoundLooped` is covered in [Ability Effect Sounds](ability-effect-sounds.md);
- Ghost (`Agho`) uses the player-aware invisibility path (`s_wards.c`); Ghost (Visible) (`Aeth`) is still a no-op; Shadow Meld now uses dedicated saved state and the same owner/shared-vision/detector visibility query as the implemented `Apiv`/`Binv`/`BOwk`/ward mechanics;
- Earthquake `Oeq4`/`Final Area` semantics, `BOea`'s contribution, and overlapping-Earthquake stacking remain unverified;
- automatic `powerup` acquisition/use outside the implemented Speed (`AIsp`/`AIsa`/`APsa`), Gold (`AIgo`), Lumber (`AIlu`), Area Healing (`AIha`), and Area Mana (`AImr`/`APmr`/`APmg`) families;
- spell cast-point/backswing timing changes;
- a fully generalized missile-art/arc object separate from existing projectile simulation.
- save/load rebinding for independent effect-edict animation callbacks and persistent effect ownership.

Do not work around these by adding spell-specific asset paths to the renderer or new WC3-specific flags to shared engine structs. Extend the game-side effect resolver/lifecycle instead.

## Verification

Relevant in-engine tests are:

- `wc3_slk.ability_buff_ui_columns_decode`
- `wc3_effects.ability_effect_art_selects_requested_entry_and_last_fallback`
- `wc3_movement.haunted_mine_uses_acolyte_ring_slots_and_parent_gold`
- `wc3_api.effect_natives_return_independent_handles`
- `wc3_items.perishable_success_consumes_charge_and_removes_at_zero`
- `wc3_items.nonperishable_use_decrements_charges_but_keeps_item_at_zero`
- `wc3_items.inventory_click_uses_itemdata_ability_list_and_applies_scroll`
- `wc3_spell.holy_light_rawcode_lookup_is_nul_safe`
- `wc3_spell.chain_lightning_bounces_respect_authored_target_mask`
- `wc3_spell.chain_lightning_delays_each_jump_and_never_rehits_previous_targets`
- `wc3_spell.chain_lightning_stops_if_caster_slot_is_reused`
- `wc3_spell.far_sight_reapplies_visibility_until_authored_duration_expires`
- `wc3_spell.far_sight_detects_permanent_invisibility_only_for_its_viewers`
- `wc3_spell.permanent_invisibility_uses_authored_transition_after_spawn_and_reveal`
- `wc3_spell.active_spell_commit_restarts_permanent_invisibility_transition`
- `wc3_spell.sentry_true_sight_makes_known_rf_hidden_invisibility_selectable_for_viewer`
- `wc3_spell.true_sight_snapshot_and_selection_are_viewer_local`
- `wc3_spell.permanent_invisibility_blocks_hostile_acquisition_and_spell_targets_until_detected`
- `wc3_spell.true_sight_only_reveals_rf_hidden_states_known_to_be_invisibility`
- `wc3_spell.earthquake_waits_for_effect_delay_slows_ground_and_damages_structures_and_trees`
- `wc3_spell.earthquake_respects_authored_relationship_and_destructable_tokens`
- `wc3_spell.hero_passives_use_authored_data_and_runtime_consumers` (includes stock `ACct`)
- `wc3_save.round_trip_entity_c_callbacks` (includes live Far Sight/delayed Chain Lightning thinker state, visited-target marker identity, and the Permanent Invisibility reveal deadline)
- `wc3_api.game_datagram_carries_and_expires_lightning_snapshot`
- `wc3_save.lightning_registry_round_trip`

The focused WC3 engine tests cover the data-driven Chain Lightning cadence and target lifecycle, attached lightning datagrams, JASS lightning identity, Far Sight persistence and viewer-local detection, Earthquake cleanup, Feral Spirit critical strikes, Permanent Invisibility transitions, and save/load restoration. Run `make test-wc3-engine` for both ROC and TFT schema modes, then `make test` for the repository-wide regression suite. Visual validation should additionally cover the authored primary/secondary lightning textures, moving-unit endpoints, persistent area art/looped audio, and save/load while a live presentation effect is active.
