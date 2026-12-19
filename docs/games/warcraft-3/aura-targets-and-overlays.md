# Aura Targets And Overlays

## Data Contract

`AbilityData.slk` stores aura range, strength, and target rules. Reign of Chaos has
one `targs` column shared by every ability rank. The Frozen Throne uses `targs1`,
`targs2`, and later rank columns. The `ability_schema` in `g_metadata.c` assigns
the shared column to all four stored levels, then lets any per-rank column
override it. A null rank mask means unrestricted targeting to
`aura_allows_target`; losing RoC's shared mask therefore changes gameplay.

For Human02, the generated `war3map.j` learns `AHad` three times for Uther
(`Huth`, Player 9).
The RoC `AHad` row has `targs=air,ground,friend,self,vuln,invu` and `Area3=900`.
Before the shared-column correction, `G_AbilityLevel(AHad, 3)->targs` was null.
`ability_audit` now uses the same schema mapping; its RoC rank-three line should
report the shared target mask. The bounded authoritative-data check is:

```sh
build/bin/ability_audit -data 'data/Warcraft III' -roc -raw AHad
```

The local regression fixture in `t_slk.c` carries the RoC shared column and
separate TFT rank columns. `t_spell.c` checks rank-three Devotion Aura against a
ground unit and a disallowed target type.

## Recipient And Effect Lifecycle

`monster_think` calls `S_RunAbilityUpdates` for units and destructables because
both use the animation clock. `S_UpdateUnitPassiveEffects` is the aura
presentation entry point; `S_AuraUnitActive` is shared by numeric aura effects
and presentation target filtering. Both exclude `SVF_STATIC_SCENERY`, which
map doodads and destructables receive during spawn. A non-null
`data.UnitBalance` pointer is not a unit test: `G_UnitBalance` returns a static
zero row for unknown rawcodes, and `G_BindEntityData` binds that pointer to
scenery too.

`regen_aura_cache_update` builds one shared provider snapshot per simulation
frame (and again if the ability-data generation changes). For each in-use edict,
`aura_resolve_owned_abilities` walks the native `abilList` once, then the
runtime-added list, then ranked hero slots; it fills the 14 distinct aura-family
slots as it goes. This is equivalent to calling `S_ResolveAbilityAlias` once
per family but avoids parsing the same list for every family. The first matching
alias within each source category wins, and native abilities outrank added and
hero entries. Removed native/added skills are ignored; hero slots retain their
actual levels. Separate combat DataA/DataB consumers share the resolved ability.
The snapshot does not persist across frames: changes to runtime skills, hero
ranks and ability data are still observed on the next provider refresh.
An edict with neither `data.UnitAbilities` nor `unit_state` (the destructables
that are most of a large map's edicts) owns no aura and is skipped before the
resolver. One walk over the edicts fills both the provider list and the effect
slots; neither half reads what the other writes. `S_AuraProviderOwnershipChanged`
(an ability, rank or item change) forces another scan in the same frame. In
DotA 6.83c, with about 5,000 edicts, the scan was 7% of `G_RunFrame`'s CPU
samples over the first 1,200 ticks (#1268).

Every unit spawned reports an ownership change (`G_BindEntityData`), and a DotA
creep wave spawns tens of creeps in one tick, each queried at once, so a full
walk per creep was about a quarter of a wave tick (#2166). A scan therefore
visits only the edicts that matter (`skills/s_aura_scan.c`). It keeps two lists
from the last scan in edict order: *hot* edicts (providers, whose `active` flag
can change any frame, and aura effects) and *cold* ones (units with
`data.UnitAbilities` or `unit_state` that own no aura). It merges them with the
edicts touched since (`S_AuraScanTouch` from `G_InitEdict`, `G_BindEntityData`,
`G_InitUnitState` and `S_AuraProviderOwnershipChanged`, the only places an edict
gains one of those fields or an aura). Hot and touched edicts are visited; a
cold one is carried over unvisited, because what it owns only changes through a
touch while the owned-ability cache is on (always in production; in the tests
only after `S_TestUseAuraOwnershipCache(true)`). A DotA wave tick thus visits
the providers, the effects and the new creeps, not every unit and tree of the
map's 5,000 edicts. The result is the same list a full walk builds: every
provider's `active` flag is taken afresh, freed edicts drop out, and the effect
bindings come out first in edict order. Every edict is still walked after a
reset (a new map, `G_PoolsReset` on a load, a test's `reset_entities`), on new
ability data, after a global ownership change or a per-unit generation wrap,
when more than 1,024 edicts were touched between two scans, and when
`level.edict_serial` moved by other than the reported spawns.
`S_TestAuraScanMatchesFull` (`t_aura_scan_listed.c`) compares a listed scan with
a full walk. Run once after every listed scan of the whole wc3-engine suite,
with the ownership cache forced on, it found no difference.

`aura_owned_family_mask` additionally caches the rawcode-to-family bitmask in a
256-entry, generation-tagged direct-mapped lookup. It caches *classification*
(including non-aura rawcodes), not whether a particular unit owns the ability.
Native and runtime-added entries are checked with `G_ActorHasSkill` only if
the classification can provide an aura, and hero ranks are still taken live.
One rawcode can match both an explicit aura ID and a different inherited
`AbilityData.code`; both family bits must be retained to match
`S_ResolveAbilityAlias` independently for each family. A hash collision is a
miss, not a false match. Ability-data replacement changes
`G_AbilityDataGeneration()`, invalidating both positive and negative entries.
No unit, save, network or effect-lifecycle state is added.

`aura_combat_owned_slots` maps the 14 authored combat cache keys directly to
the resolved family slots (including duplicate DataA/DataB uses). Keep it in
sync with `aura_cache_keys`; the discovery regression oracle verifies that
mapping before comparing every family's alias and rank with the standalone
resolver. Tests also cover filtered ownership checks, metadata replacement,
rawcode collisions and cross-family alias matches.

`wc3_spell.aura_provider_discovery_preserves_alias_precedence_and_ranks`
compares the bulk discovery results against the standalone resolver across
native aliases, added abilities, hero ranks, removed aliases and direct
fixture edits. `combat_aura_alias_resolution_scales_with_edicts` also checks
that discovery visits each live edict at most once per cache rebuild.

`skills/s_aura_art.c` draws every aura from one table, `aura_art`: for each family
`S_UpdateHeroAuraEffects` selects the strongest eligible aura for each recipient
and keeps that buff's `TargetArt` on the recipient. The ability's own `TargetArt`
is a second effect, spawned only on the unit that owns the aura. See
[What each aura shows](#what-each-aura-shows) for the measured rules.

| | Brilliance Aura | Devotion Aura | Unholy Aura |
|---|---|---|---|
| Ability rawcode | `AHab` | `AHad` | `AUau` |
| Ability `TargetArt` (caster ground pattern) | `Abilities\Spells\Human\Brilliance\Brilliance.mdl` | `Abilities\Spells\Human\DevotionAura\DevotionAura.mdl` | `Abilities\Spells\Undead\UnholyAura\UnholyAura.mdl` |
| Buff rawcode | `BHab` | `BHad` | `BUau` |
| Buff `TargetArt` (recipient glow) | `Abilities\Spells\Other\GeneralAuraTarget\GeneralAuraTarget.mdl` | `Abilities\Spells\Other\GeneralAuraTarget\GeneralAuraTarget.mdl` | `Abilities\Spells\Other\GeneralAuraTarget\GeneralAuraTarget.mdl` |

ROC `War3.mpq` and TFT `War3x.mpq` both author those strings in
`Units/HumanAbilityFunc.txt` and `Units/UndeadAbilityFunc.txt`. `Targetattach`
is `origin` for each. TFT ranks set `AHad` `BuffID` to `BHad` and `AUau` to
`BUau` (`ability_audit -tft -raw AHad`). ROC `AbilityData.slk` has no `BuffID`
column, but the RoC executable has a hardcoded Devotion Aura mapping from
`AHad` to `BHad`. The missing field therefore does not mean the recipient uses
the caster's model. For RoC Devotion, render ability art once on the owner and
buff art on each other eligible recipient, as TFT data does explicitly. The owner
has the buff when `targs` includes `self`, but never wears its glow. The executable path
and registration evidence are documented in [RoC Aura Registrations](roc-aura-registrations.md).

This engine mapping has only been traced for `AHad`→`BHad` in this investigation.
The matching Open Work Work fallback is the `roc_buff` column of `aura_art`, gated by
`BZ_COMPAT_WORKAROUNDS`; it applies when the resolved aura has no authored buff
ID. Explicit `BuffID` values continue to take precedence. Do not generalize the
mapping to every aura from the class registration table alone.

Each effect is a persistent `WC3_EFFECT_TARGET` owned by the unit it follows.
Both effects store the base rawcode (`AHad` or `AUau`) in `summon_ability`,
and `aura_effect_role` records `AURA_EFFECT_SOURCE` or `AURA_EFFECT_RECIPIENT`
when the edict is spawned. `regen_aura_cache_update` clears the bindings
every simulation frame (`S_AuraArtUnbind`) and rebinds each live edict by that
stable role (`S_AuraArtBind`). It clears only rows that hold a pointer, below
`regen_overlay_rows`, the highest `num_edicts` seen since
`G_ResetHeroPassiveCaches`: every row is written at a live edict's
number, so the rows above hold nothing. The one writer (`aura_art_sync`)
re-checks a slot's `inuse`, owner, target and
`summon_ability` before keeping it anyway. It does
not resolve current artwork to decide ownership. A custom alias can author a
different rune from its base ability; after removal the alias is absent, and
the base model cannot identify the old rune. Model-based classification put
that rune and the recipient glow into one slot, leaving the rune untracked
indefinitely when another provider kept the glow alive.

The saved role keeps both effects distinguishable across skill removal, art
changes, and save/load. Save format 72 serializes the role and rejects earlier
saves, following the normal no-migration policy. There is no network change.
See [Save/Load](save-load.md).

Brilliance Aura uses the same source-pattern and recipient-glow pair as
Devotion and Unholy Aura, and exposes its active recipient buff virtually in
the selected-unit status strip. Only friendly recipients with a positive max
mana value receive its mana bonus or presentation. TFT reads the authored `AHab` `BuffID`
(`BHab`); RoC has no `BuffID` column, so the `BZ_COMPAT_WORKAROUNDS` mapping
supplies `BHab` for stock `AHab`. Vampiric's extra buff `SpecialArt`
is a separate contract.

In `tools/parity/probes/brilliance-invisibility.j` (TFT Lost Temple, #1771), two Paladins 680 units from Khadgar's
Pipe gained about 16 mana over ten seconds in 1.29.2 and both reported `BHab`. One had drunk a Potion of
Invisibility. The visible and invisible pairs at 1,400 units and beside a Paladin without a Pipe all gained
about 8.5 mana and reported no buff. The Pipe's `AIba` row supplies 0.75 mana per second within 900.

Brilliance's recipient check permits the active item invisibility status. It uses the same range and target
mask for mana regeneration and the virtual buff. The recipient cache refreshes when it switches between
ordinary eligibility and the Brilliance-only state. The source check still reads ordinary aura eligibility.
The attached recipient effect follows the unit's normal snapshot visibility.

Scripts see the same virtual buffs. `GetUnitAbilityLevel(u, buff)` (and so `UnitHasBuffBJ`) answers 1 for a
recipient's aura buff through `S_UnitHasAuraBuff` (`skills/s_aura_buffs.c`), as 1.29.2 does for every unit inside
Devotion, Unholy, Endurance, Brilliance, Trueshot, Vampiric and Thorns Aura, the Hero included, and for the Crypt
Lord's own Spiked Carapace (`BUts`) (hero-effect kit, #1840). The recipient buffs carry the edict lifetime they were written for
(`aura_buffs_serial`): a unit in a recycled slot read the freed unit's aura buff until its own first update.

Retail 1.29.2 counts Devotion once on a recipient with `aura=true` and no magic, physical, or automatic-dispel
filter (#2044). The positive filter includes it and the negative filter excludes it. `UnitHasBuffsEx` tests the
same count as `UnitCountBuffsEx`. Ordinary buffs can still count with the aura option enabled: Devotion plus Inner
Fire counts as two with the positive aura filter and one with the positive magical filter.

`UnitRemoveBuffs(u, true, false)` and `UnitRemoveBuffsEx(u, true, false, false, false, false, true, false)` clear
the measured Devotion effect and armor in the calling callback. The provider keeps its established contact. In
the 50 ms probe, a removal at 1.00 s reapplied at the 2.05 s provider refresh. The filtered removal also cleared
Inner Fire when both were present. Dispel Magic removed Inner Fire and left Devotion active on both the mixed
and aura-only recipients.

Slow Aura's `Basl` counts and leaves with the negative filter, every other aura's buff with the positive one
([what each aura shows](#what-each-aura-shows)).

The daylight Lost Temple probe `tools/parity/probes/aura-buff-filters.j` checks all seven Hero auras and Ancient
Janggo separately. In 1.29.2 each recipient had one positive aura buff, zero with the magical filter, zero
immediately after filtered removal at 1 s and one again at 2.5 s. The three speed grants dropped from 297 to
270 and returned to 297 (rounded). Use daylight so Shadowmeld does not hide the Trueshot provider.

`S_CountAuraBuffs` reads the same family getters as the buff-level native. `S_RemoveAuraBuffs` releases the
timed grants while preserving provider contacts. For cached grants it clears each affected data column and
holds the icon and values off until the regular cache refresh. That temporary mask follows the cache lifetime
and is rebuilt on load. Spiked Carapace is a personal passive outside the aura families.

## What each aura shows

Measured in 1.29.2 for [#3108](https://github.com/saschb2b/open-work-work/issues/3108) with
`tools/parity/probes/input-aura-each-art.j` (pictures, one carrier of every aura beside one unit) and
`aura-recipient-rules.j` (buffs and life). Ours had seven families with art; the same table now serves all of them.

- The **carrier** wears its ability's `Targetart`, whichever way it has the ability: its type, a script or a held
  item. War Drums and Command Aura share `DrumsCasterHeal.mdl`, a thin orange ring that pulses and is gone between
  pulses; Aura of Blight's is the pink cloud `ObsidianRegenAura.mdl`; Slow Aura, `Aoar` and `Aarm` name none.
- **Everyone else the aura helps** wears the buff's `Targetart`: `GeneralAuraTarget.mdl` for every family but Slow
  Aura, whose `Basl` is `Tornado_Target.mdl`. Each buff has its own copy, so stacked auras glow brighter.
- A unit that **carries a family never wears that family's glow**, also beside a second carrier and for another
  ability of the family (`AHad` beside `ACav`). It still has the buff: `GetUnitAbilityLevel` reads 1. It wears the
  glow of the other families.
- `BOac`, `Bakb` and `Babr` count as positive auras, `Basl` as a negative one (`UnitCountBuffsEx`).
  `UnitRemoveBuffsEx` with the aura filter takes them off until the next check. The info panel draws `Basl`,
  `Bakb`, `BOac` in this order, and no icon for `Babr`.

Who gets one:

| Rule | 1.29.2 |
| --- | --- |
| Reach | `Area` plus the unit's collision size. 900: Footman (31) at 929 yes, 933 no; Abomination (48) 946 yes, 950 no. Slow Aura and `Aoar` the same |
| `friend` without `self` | Leaves the carrier out: a hurt Footman with `Aoar` gets neither `Boar` nor life |
| Trueshot, Command Aura, War Drums | `DataB` (Melee Bonus) and `DataC` (Ranged Bonus) choose the weapon, not the rawcode. Only a weapon `weapsOn` enables counts: the Paladin's second, ranged one gives no Trueshot |
| The same, no weapon | None for wards, buildings (a Farm, a Guard Tower) or a unit whose `Aatk` a script removed. Peasants, Mortar Teams, Sorceresses, Acolytes and Obsidian Statues have one |
| Vampiric Aura | Needs a melee weapon |
| Aura of Blight (`Aabr`) | Only hurt units of the type `undead`, off the blight ([regeneration](regeneration-auras.md#aura-of-blight)) |

`S_AuraReaches` and `S_AuraAttackAllows` (`skills/s_hero_passives.c`) hold the rules for the value and the art
alike. `t_aura_art.c` covers them.

Still different: every aura starts at its carrier's next 0.5 s check and ends 4 s after the last renewal, the schedule
`s_timed_aura.c` gives `AHad` and `AIae` alone; the others start and lose their buff at once. `DataD` (Flat Bonus)
of the three attack auras adds `DataA` as damage, not as a share: 20 gave 20 more, ours gives 20 times. The info panel
shows their bonus in green beside the damage (12 - 13 +2 under Command Aura and War Drums); ours does not.

The scenery bug made recipient art appear under crates and trees. The recipient
regression runs `monster_think` on a friendly unit and two static destructables,
then checks the buff state and attached effect edicts.

## How long a removed aura stays

A recipient's friendly aura values (`hero_aura_bonus` in `skills/s_hero_passives.c`) are recomputed at its 2 s
checks (`AURA_UPDATE_MS`) for families without a measured provider schedule. An ownership change
(`S_AuraProviderOwnershipChanged`: an item or ability added or removed) recomputes these values at once.
A source that **lost** the aura keeps the recipient's value until the second 2 s check that finds it gone
(`aura_cache_linger`; [#1695](https://github.com/saschb2b/open-work-work/issues/1695)).

1.29.2, `tools/parity/probes/item-aura-linger.j` on (4)LostTemple.w3m:

| Footman beside a Paladin whose | removed at | bonus ends, 1.29.2 | ours before | ours |
| --- | ---: | ---: | ---: | ---: |
| Ancient Janggo of Endurance (`RemoveItem`) | 1.0 s | 4.6 s | 1.0 s | 4.0 s |
| Ancient Janggo | 1.3 s | 4.6 s | 1.3 s | 4.0 s |
| Ancient Janggo | 1.6 s | 4.6 s | 1.6 s | 4.0 s |
| Devotion Aura (`UnitRemoveAbility`) | 1.0 s | 4.6 s | 1.0 s | 4.0 s |

The **Ancient Janggo's Endurance Aura** persists outside its range. **Devotion Aura** persists after its source unit
is removed or killed. In both cases the first regular check without the source keeps the bonus and recipient buff.
The second drops both. Returning into range at a check resets the missed-check count. The transient snapshot remembers
the sending edict's serial and the authored ability, so slot reuse preserves the old Devotion buff for its remaining time.

On (4)LostTemple, `tools/parity/probes/aura-source-expiry.j` found these timings in 1.29.2:

| Change during the probe | First observed | Buff and bonus ended |
| --- | ---: | ---: |
| Janggo recipient walks 1,000 or 2,000 and crosses 900 | 4.2 or 4.1 s | 8.1 s |
| Janggo recipient walks 3,000 and crosses 900 | 3.7 s | 6.1 s, still moving |
| Janggo recipient crosses 900, turns, and returns | 4.1 and 6.7 s | Kept |
| Devotion source removed before or after 2.1 s | 2.0 or 2.2 s | 4.6 or 6.1 s |
| Devotion source removed before or after 4.1 s | 4.0 or 4.2 s | 6.1 or 8.1 s |
| Devotion source killed or loses the learned ability | 3.1 s | 6.1 s |

### Provider checks for Devotion and the Ancient Janggo

`tools/parity/probes/aura-provider-timing.j` reads each numeric bonus and BuffID in the same 0.05 s callback.
The stock `AHad` and `AIae` providers check for new recipients every 0.5 s after acquiring the ability.
At 2, 4 and 6 s after acquisition the check also renews established contacts. Each application lasts 4 s.
Leaving and re-entering between contact checks leaves the established contact in place. A check must see the
recipient outside the aura before the next entry counts as a new contact.

| 1.29.2 control | First app or rank change | Expiry after last app |
| --- | ---: | ---: |
| Devotion source activated at 0, removed at 0.30 s | None | None |
| Devotion removed at 0.90 or 1.90 s | 0.55 s | 4.55 s |
| Devotion learned or Janggo equipped at 1.00 s on an existing unit | 1.55 s | 5.55 s when lost before 3.00 s |
| Provider created and given either aura at 1.00 s, lost at 3.30 s | 1.55 s | 7.05 s |
| Recipient enters either aura at 0.70 s, stays past 1.00 s and leaves at 1.60 s | 1.05 s | 5.05 s |
| Recipient enters at 0.70 s and leaves at 0.80 s | None | None |
| Devotion increases to rank 2 at 1.30 s | Rank 2 at 2.05 s | Same schedule |

The engine uses the ownership hook to start each measured provider and saves its first check and contact set.
Its numeric and buff queries read the same recipient effect and expiry. The other aura aliases use the existing
live refresh. Devotion continues supplying allies through `ShowUnit(false)`. Its caster art and the eligibility
of invisible, transported, training and hidden recipient units follow their ordinary rules. After the hidden
Paladin was removed at 7.5 s in the earlier probe, both the buff and armor expired at 10.1 s as usual.

## Known Pitfalls

Issue 594 (the Devotion ground pattern missing while the glow still renders) is
this art split, not a renderer failure. `DevotionAura.mdx` has no `TXAN` chunk.
Its layers are filter mode 4 (`LAYER_BLEND_ADDALPHA` in `MDLX_SetLayerBlend`:
`GL_SRC_ALPHA`, `GL_ONE`). Geosets 0–2 sample `AuraRune10.blp`; geoset 3 samples
`AuraRuneArrow1.blp` and fades that layer with material `KMTA` across Stand
(333–1400). Both textures are BLP1 JPEG. The arrow's last mip header is 1×0 and
is skipped; levels 0–6 still upload, so the texture stays complete. An orbit
render of the real model draws the rune and the arrow ring together.

Do not "fix" this by changing MDX blend modes. Geoset `ADD` / `ADDALPHA` in
`games/warcraft-3/renderer/mdx/r_mdx_geoset.c` are intentionally the opposite of
the shared particle path in `renderer/r_particles.c`.

`mdxtool --info` counts variable-size records as exclusive. Production
`r_mdx_load.c` treats the size as inclusive, which is what loads all four
DevotionAura geosets. Do not change the loader to match the tool. `mdxtool
--frame` is an offset inside the current sequence, not `entity.frame`.
`SaveFramePNG` reads the logical window size. On a Retina display the drawable
is larger, so the PNG is the bottom-left quadrant flipped vertically. A model
cropped into a corner of that PNG is not a placement bug.

## Verification

`wc3_spell.devotion_aura_source_shows_pattern_and_recipient_keeps_glow` uses
fixture `AHad` art `panel_sprite.mdx` and `BHad` art `anim_pulse.mdx`. The caster
keeps only the rune, the ally only the glow, a second refresh does not
stack a copy, leaving range removes the ally glow, and clearing the ability
removes the caster's rune.
`wc3_spell.devotion_aura_roc_compat_uses_bhad_recipient_art` omits `BuffID` and,
with `BZ_COMPAT_WORKAROUNDS` enabled, checks the caster pattern and recipient
glow from `BHad.TargetArt`. With the flag disabled,
`wc3_spell.devotion_aura_without_compat_uses_ability_art_fallback` checks the
generic ability-art fallback.
`wc3_spell.devotion_aura_custom_art_is_removed_while_another_source_keeps_glow`
and the matching `unholy_aura_custom_art_is_removed_while_another_source_keeps_glow`
use custom `XHfx`/`XUfx` aliases with `ui_panel.mdx` art, distinct from both the
base rune and buff glow. Removing one provider's skill retires its rune while
the other provider keeps its recipient glow alive over three scheduler
refreshes. Removing the remaining provider then clears all attached art.
Both tests repeat the lifecycle after saving two live source/recipient pairs,
clearing the runtime caches, and loading the save. The save suite separately
checks the role's field descriptor and rejects version 71.

```sh
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_spell.devotion_aura*'
build/bin/openwarcraft3-tests -data build/tests -tft +dedicated 1 +test 'wc3_spell.devotion_aura*'
```

The `+test` matcher is exact or a trailing-star prefix of `suite.name`. A
pattern that does not start with `wc3_spell.` matches nothing and still exits 0.
`make test-wc3-engine WC3_PATTERN='wc3_spell.devotion_aura*'` runs classic and
`-tft`.

```sh
build/bin/ability_audit -data 'data/Warcraft III' -roc -raw AHad
build/bin/ability_audit -data 'data/Warcraft III' -tft -raw AHad
```

Aura relations are evaluated from the provider's owner: `friend`/`allies` apply
to that player's own units and allied players, and `enemy`/`enemies` apply to
their enemies. Neutral player slots are classified exclusively as neutral even
when the default alliance table reports them as friendly. They receive an aura
only when its authored mask includes `neutral`. Human02's neutral sheep and
Human03's neutral passive villagers are not recipients of Devotion Aura in retail.
Neutral units remain distinct from static scenery; a mask can still explicitly
include them.

The map-script regressions mirror the authored cases: Human02's Uther (`Huth`) on
Player 9 with level-three `AHad` versus Neutral Passive `nshe`, and Human03's
`Hart` on Player 1 with level-three `AHad` versus Neutral Passive `nvil`. Each
also checks a same-owner ground unit as a positive control.

See [Regeneration Auras And Fountains](regeneration-auras.md) for the other aura
families and [Adding Warcraft III Abilities](ability-implementation.md)
for the RoC/TFT data workflow.
