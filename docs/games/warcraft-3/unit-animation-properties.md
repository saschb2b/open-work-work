# Warcraft III Unit Animation Properties And Transformation Forms

## Required Animation Names

Warcraft unit profile data may provide `animProps` (`uani`, Required Animation Names). Open Work Work copies that authored value into the per-unit `animation_props` set when `SP_SpawnUnit()` initializes a unit. The engine keeps the logical animation request separately in `animation_request`; animation lookup then combines the request tags with the unit's active Required Animation Names. [Clips from a script](#clips-from-a-script) follow another rule.

`AddUnitAnimationProperties` mutates the active per-unit tag set and immediately reselects the retained logical animation family. This state is inline edict data, so ordinary WC3 save/load persists it with the unit record.

Stock data gives most second forms `alternateex` (`edcm`, `edtm`, `nmdm`, `Edmm`, `Eilm`, `Eevm`), while their models only have
`Alternate` clips. 1.29.2 takes the two for different names (#3221, `tools/parity/probes/input-script-clips3.j`): an `Edmm` or `Eilm`
that `CreateUnit` made shows the elf, and only Metamorphosis, which adds `alternate`, shows the demon. A created bear and crow
have `alternate` from their ability, as below. Ours took `Alternate` clips for `alternateex` and showed a demon.

## Numbered Variants

Clips of one name and the same tags are variants of each other: a Footman has "Stand - 1", "Stand - 2" and "Stand - 4".
1.29.2 gives each the weight 1 / 2^`rarity` when it loads the model (`0xcc81d0`), so a step up halves the chance. It draws
one for every request (`0x966c10`) and again at the end of every loop (`0x983940`), from a random stream of its own:

- **All clips draw**: stands, walks, swings, spells, deaths, and the stands of doodads. An idle Footman looks about, two
  swings of a fight differ, a geyser bursts in one stand of five (#3228, #2977).
- **Rarity.** Stock models use −3 to 10. The first variant of 66 families is not the likeliest, as in a grave
  ("Stand - 2", rarity 2, before "Stand", rarity 0).
- **`SetUnitAnimationWithRarity`** draws among the likeliest variants alone (`RARITY_FREQUENT`) or the rarest alone
  (`RARITY_RARE`), at each loop's end too. Eight Footmen given one of them stand in step.
- **`SetDoodadAnimation`** without `animRandom` keeps the first variant of the model.

Ours drew a walk alone, each variant as likely as the next, and repeated the first of everything else. `core/g_model.c`
now holds the rule: `G_SetUnitAnimation` draws when the request is not the clip that plays, since our moves ask for their
clip on every tick, and `G_RestartClip` draws for the next loop and the next swing. A mark before the saved
`animation_request` (`clipDraw_t` in `core/g_model.h`) keeps the rarer rules for the loops to come. The draw reads
`G_Rand`'s state without a step of it, so a clip never moves a script's `GetRandomInt`.

Filmed with `tools/parity/probes/input-clip-variants.j` (Footmen on the map of `shadow-strength.py --plain`) and
`input-clip-variants-2.j` (geysers of `(6)Highperch.w3x`). Tests: `games/warcraft-3/game/tests/t_clip_variants.c`. The
renderer draws a [shore wave's stands](terrain-tiles-and-water.md#shore-waves-measured) by the same weights. Not done:
portraits, which play one variant.

## Units Created In A Second Form

A map may create a burrowed, submerged or stone unit directly (#3213). Its unit data names no `animProps`, because the ability adds `Alternate` when it turns the unit. 1.29.2 (`tools/parity/probes/input-created-forms.j` on the map of `shadow-strength.py --plain`) gives these units the tag from birth: the four burrowed types lie under their mound, the three submerged Naga under their ripples, and the Gargoyle is a statue. Enemies do not see the burrowed and submerged ones. `unburrow` and `unstoneform` are taken, `unsubmerge` in deep water alone. Ours stood above the ground until the first order.

The ability answers `A_UNIT_INIT`, which every spawn and type change sends, for the form that is its `UnitID`: `CAbilityCryptFiendBurrow`, `submerge_ability`, `CAbilityStoneForm`, `CAbilityRavenForm` and, for Bear Form, `CAbilityMetamorphosis`. Tests: `games/warcraft-3/game/tests/t_created_forms.c`.

## Clips From A Script

`units/script_clip.c` plays what a map's script gives its units, as 1.29.2 does (#3206). Measured with
`tools/parity/probes/input-script-clips.j` and `input-script-clips2.j` to `input-script-clips6.j` on the map of
`shadow-strength.py --plain`:

- **Choice.** `SetUnitAnimation`, `SetUnitAnimationWithRarity` and queued clips take the script's words and the `animProps`
  the unit's type is authored with. Tags added since do not count. "stand" shows a rooted Ancient on its legs, a burrowed
  Crypt Fiend above the ground, a Peasant without its lumber. A Keep and a Guard Tower keep their look, whose tags are
  authored, even after a script took them off.
  Where no clip has both, the words win: "stand upgrade third" shows a Guard Tower as an Arcane Tower.
- **No change.** An empty name, a name the model has no clip for, and an index outside the model do nothing. So does
  "walk" for a unit that could walk, standing or not. A burrowed Crypt Fiend has no speed and takes it.
- **By index.** `SetUnitAnimationByIndex` plays that clip of the model as it is, a walk in place too.
- **How long.** A looping clip goes on, with [a variant drawn](#numbered-variants) for each loop. A one-shot one (attack,
  death, spell) holds its last frame. Both stay through stop, hold position, a pause and hiding. `ResetUnitAnimation` is
  "stand", so it keeps the untagged look.
- **Queue.** `QueueUnitAnimation` starts a clip when the one before it ends. Several names play in turn.
- **Tags.** `AddUnitAnimationProperties` ends the clip at once and shows the unit's own state with its tags, also when no tag
  changed. Spaces part the tags. "upgrade,first" names none and changes nothing.
- **Busy units.** A walking unit does not take a clip. A fighting one shows it until its next swing. A building site
  shows it in place of its unfinished self. A corpse shows it until its next stage of decay.
- **Paused and stunned units** go on moving in place. One stopped on its way stands, and takes a clip like any other
  standing unit. It walks on afterwards. One stopped in a fight or at a tree stands too, and begins its swing anew
  (`input-held-poses.j`, [what a stun leaves of an order](held-orders.md#what-a-stun-leaves-of-an-order)).

Ours added every tag, put the unit's stand back at the clip's end, did nothing for a queued clip and for an index, and
froze paused and stunned units. `UNIT_FLAG_SCRIPT_CLIP` marks a unit that shows a script's clip. `animation_request` holds the
script's name ("#10" for an index) and `queued_animation` the names behind it, one to a line. All three are saved. The
Enchanted Gemstone Obelisk of the Horde campaign ("stand second" until its gem is back) had a rule of its own for this,
which is gone. Tests: `games/warcraft-3/game/tests/t_script_clip.c`.

## Raven Form Orders

WC3 exposes two stock abilities that use the `ravenform` / `unravenform` order pair: Medivh Crow Form (`Amrf`) and Druid of the Talon Storm Crow Form (`Arav`). Each ability's object data owns its own transformation endpoints:

- AbilityData Data A (`Data11` in ROC, `DataA1` in TFT) is the base unit type;
- AbilityData `UnitID1` is the raven/alternate unit type.

The immediate orders `ravenform` and `unravenform` first choose the stock transform ability whose authored Data A / UnitID endpoints contain the current unit, then transform the existing edict between those two authored types. The edict/JASS handle is retained rather than replacing the unit with a new entity. Rebinding the type reruns the normal unit-data initialization, including model, movement layer, collision, attacks, authored Required Animation Names, and other presentation state, while preserving current health/mana ratios and temporary combat bonuses.

Preplaced alternate-form campaign units are valid transformation endpoints: the Prologue campaign's Medivh starts as the raven and later orders that same unit to return to the base form. Both forms list the ability in UnitAbilities (retail's `nmed` and `nmdm` list `Amrf`; `edot` and `edtm` list `Arav`), which the cast below requires.

Both orders are casts on the shared path (#1689, #1718, #1670). 1.29.2 took Storm Crow Form's `Cost1` (50) each way, refused a Druid whose owner lacked `Redt`, turned the Druid at once on `ravenform` (a takeoff), and turned it back 1.6 s after `unravenform` (a landing: `DataD` 1 + `Dur` 0.6, read at 1.7 s), as [spell cast phases](spell-cast-phases.md#when-a-unit-morph-changes-type) describes. Before, the orders took an immediate path that paid nothing, checked no research and turned at once both ways. An order for the form the unit is already in is [refused](spell-cast-phases.md#the-order-back) (#3293). `A_VALIDATE` checks the endpoints and `G_UnitAbilityResearchAvailable`. `A_EXECUTE` turns at once for the takeoff and only plays Morph Alternate for the landing, and `A_MORPH_END` turns the crow back at the hold's end. Two rows share the orders, so `unit_order_ability_try` (`s_skills.c`) also matches the orders a registry row names: "unravenform" otherwise found Medivh's `Amrf` row first. The old path's `G_ClearUnitOrderQueue` is gone, because queued orders wait for the hold (#1474). Tests: `games/warcraft-3/game/tests/t_raven_form_cast.c` and `wc3_unit.*raven*`.

The type rebind happens at the takeoff's effect, and for the landing at the hold's end. Presentation runs the shared model's authored morph sequence as an active `umove_t`. Human-to-raven temporarily removes the form's `alternate` tag to select the untagged `Morph` clip, restores it while that clip is active, and enters the raven stand family when it completes. Raven-to-human plays `Morph Alternate` on the crow through the landing's hold, with the crow's tag lifted the same way, and the turn at the hold's end enters the ordinary stand family. The morph move explicitly starts at the selected sequence's first frame, including for cinematic units that may otherwise be paused.

`M_MoveFrame()` restarts the animation that is active *after* an end callback returns. This matters for morph completion: an end callback can replace `Morph Alternate` with `Stand`, and resetting the frame to the completed morph's start would make the newly rebound human model sample an unrelated frame for one tick, producing a visible blank between forms.

Transformation effects and sounds, and automatic reversion driven by duration or a buff, remain separate compatibility work. The post-morph takeoff interpolates the destination flying form's authored fly height over the ability's Data C duration. The landing's descent through its hold isn't modelled: the crow keeps its height until it turns.

## Ability Ownership

`skills/s_raven.c` registers `a_raven_form` for both `Amrf` and `Arav`. The ability owns endpoint resolution,
command-card toggling, `ravenform`/`unravenform` orders, both morph `umove_t` records, completion callbacks, and takeoff.
`G_TransformUnitType` remains the generic in-place type-rebind operation shared with other transformation abilities.

`ability_t.orders`/`.order` declare immediate orders; `FindAbilityByOrder` resolves them without spell-name branches
in `m_unit.c`. Persistent `.update` callbacks run through `S_RunAbilityUpdates` in `monster_think`. `InitAbilities`
builds a unique callback list once, so two rawcodes using one handler do not tick it twice and each unit tick avoids
scanning the full ability registry. If an order replaces forward Morph before its end callback runs, the Raven update
starts the pending ascent without replacing that order. Callbacks own eligibility and pause policy: Raven's ascent continues after Move
replaces the morph order, including while paused, preserving #398's independent timer behavior. Animation itself
still pauses. Morph moves have no acquisition think callback, so idle AI cannot replace a morph with Attack.

The takeoff values are inline `edict.raven` state, explicitly described by `raven_fields` in `g_save.c` and covered
by ROC/TFT round-trip tests. The generic `currentmove` relocation retains ability-owned morph moves.

## Investigation Notes

- #398 (`dd551065`) introduced morph/takeoff in `m_unit.c` and a direct Raven update in `monster_think`.
  These now belong to the ability; generic animation completion remains in `M_MoveFrame`.
- The animation regression trace showed `old=morph alternate old_start=0 new=stand alternate new_start=1000`;
  restarting the completed clip selected the wrong frame after the callback.
- Live ROC Prologue01 originally rejected `nmdm`: `Amrf` loaded `UnitID1=nmdm`, but its base ID was zero.
  Archive inspection showed `Data11=nmed`; the DDX schema loaded ROC Data11..Data34 only as numbers.
  `BZ_AB_ROW` now populates both numeric and FOURCC views, as the TFT DataA..DataI schema already did.
  Do not patch Raven with hardcoded unit IDs or per-format column lookup.

- Prologue01 orders Move 0.5 seconds after `ravenform`. The interruption trace showed `move=walk`,
  `anim=Stand Alternate`, `height=0` with takeoff still pending: replacing `currentmove` bypasses the Morph
  end callback. The ability update now starts ascent when the pending morph has been replaced.

## Verification

Focused unit tests install both synthetic `Amrf` and unrelated `Arav` object data and verify that the Medivh-style endpoint resolves through `Amrf`, then verify that:

- `ravenform` changes the same unit from Data A to UnitID and adopts the alternate type's `animProps`;
- `unravenform` restores the Data A unit type and clears the alternate type's authored properties;
- a preplaced alternate-form endpoint can execute `unravenform` without first being transformed by Open Work Work.
- Raven Form holds the transformed unit on its support surface through `Morph`, then interpolates to its authored fly height.

The `mdxgen morph` fixture supplies distinct base/alternate Stand, Walk, and Morph clips at the original
`Units/Creeps/Medivh/Medivh.mdx` archive path. It is generated into the fixture MPQ only. Dispatch tests cover
registered orders, toggle state, nonmatching units, ordinary-unit update no-ops, morph completion, ascent during
Move/pause, reversal, and both data-column schemas.

Use the automated reproducers for functionality checks; they replace repeated launches of Prologue01:

```sh
make test-wc3-engine WC3_PATTERN='wc3_unit.*'
make test-wc3-engine WC3_PATTERN='wc3_combat.mmoveframe*'
make test-wc3-engine WC3_PATTERN='wc3_slk.roc_ability_data_preserves_object_ids_and_numbers'
make test-wc3-engine WC3_PATTERN='wc3_save.*'
make test
```

These headless fixture tests exercise the same order, callback, interruption, and persistence situations as the campaign.
If another gameplay failure is reported, extend the reproducer rather than relying on another manual replay. See
[test-first verification](https://github.com/saschb2b/open-work-work/blob/main/CONTRIBUTING.md#test-first-behavior-verification).

The original live-archive reproducer is retained for an uncovered visual/platform question only; identify that gap before
using it (repeat with `-tft` if the gap depends on archive variants):

```sh
build/bin/openwarcraft3 -data 'data/Warcraft III' -roc -com_fast_forward +set sv_cheats 1 +map Maps/Campaign/Prologue01.w3m +jass Trig_End_Cinematic_Actions +com_frame_limit 1600
```
