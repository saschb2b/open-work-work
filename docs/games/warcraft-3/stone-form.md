# Gargoyle Stone Form

## Contract

`CAbilityStoneForm` in `game/skills/s_stone_form.c` owns the reversible unit-type change. The `Astn` ability row in `AbilityData.slk` supplies the two endpoints: `DataA1` (`level[0].data[0].id`) is the ordinary unit rawcode and `UnitID1` (`level[0].unitID`) is the stone-form rawcode. Do not encode Gargoyle IDs in the procedure; custom object data can author different endpoints.

The visible statue form also requires the model's `alternate` animation property. Warcraft's stock Stone Form Gargoyle reuses the Gargoyle model and presents its stone geometry through the Alternate animation family, so the ability adds `alternate` after the stone-form rebind and the reverse rebind restores the ordinary form's authored animation properties. The alternate unit type remains authoritative for gameplay stats; the animation property is presentation state.

The procedure validates that the current unit is one endpoint, transforms the same edict with `G_TransformUnitType`, then clears movement goals/progress and returns it to Stand. A landing (`stoneform`) does so at `A_MORPH_END`, 1.0 s after the order (`DataD` + `Dur`), and a takeoff (`unstoneform`) at once, neither waiting the castpt; see [when a unit morph changes type](spell-cast-phases.md#when-a-unit-morph-changes-type). This preserves script and selection identity while the shared transform path rebinds authored unit data. Immediate orders reach the shared spell path, which checks ability ownership before execution.

A command-card Stone Form click is a focused-subgroup command. If several Gargoyles of the active unit type are selected, every controllable member of that focused type subgroup gets the order (`S_FormCommand`, #3293; the click used to cast without one, so its spell events read no order). Other selected unit types are not transformed. The subgroup rawcode is captured before the first transform because `G_TransformUnitType` changes each Gargoyle's `class_id` in place.

## Clips and heights

Filmed in 1.29.2 with `tools/parity/probes/input-stone-form.j` and its `.txt` on the map of `shadow-strength.py --plain`
([#3222](https://github.com/saschb2b/open-work-work/issues/3222)). Ours changed the one form into the other without a
clip, at once.

| Order | Clip | Type and shadow | The unit's own height | What a script reads |
|---|---|---|---|---|
| `stoneform` | `Morph` (2.5 s) from the order on, over the change of type | after 1.0 s | 240 to 0 in the first 0.5 s (`DataC`) | 0 from the order on |
| `unstoneform` | `Morph Alternate` (0.83 s) from the order on | at the order | 0 for 0.5 s (`Dur`), then to 240 in 0.5 s (`DataC`) | 240 from the order on |

`Morph` has the flight in it: its node `Dummy01` climbs from 0 to 195 in 0.5 s, stays there until 0.83 s and is back on
the ground at 1.3 s. That is what the Altitude Adjustment Duration is for. The unit's own height goes while the clip
takes over, so the Gargoyle stays in the air until it is a statue and then drops. With the height kept until the change
of type it flies twice as high. `Morph Alternate` has none, and the Gargoyle rises by its own height.

Both clips are untagged while the statue stands under `alternate`. `stone_form_play` lifts the tag to select the clip
and puts it back at once, so whatever comes next stands in the right form. `stone_form_turn` keeps the landing's clip
and frame over `G_TransformUnitType`. `S_ChangeHeight` (`s_raven.c`) moves the height on a straight line from where the
unit is, under any order: a Gargoyle told to move during its takeoff starts at 0.5 s and goes on rising. A model without
the clips stands. The clips need no save entry: moves are saved by address, the height in `raven_t`.

Tests: `wc3_stone_form_clips.*`.

## Cooldown

The `Cool1` of 30 s belongs to leaving the stone form, not to entering it. In 1.29.2 a statue took `unstoneform` 1.3 s
after `stoneform` (`input-stone-form.j`), 3 s after it (the computer's healed Gargoyles,
[AI spell casting](ai-spell-casting.md)) and 14 s after it (a script's order, #1671). A Gargoyle that had left the stone
1.5 s before refused `stoneform`. The shared cast path starts the cooldown at its commit, before the effect, so entering
clears it in `stone_form_turn` and the cast back starts it. Before, the order back was refused until the 30 s ran out,
and only the computer's Gargoyles cleared it, in `ai_cast_stone`. Test: `wc3_morph_back.stone_form_takes_unstoneform`.

## Regeneration

In 1.29.2 the statue regains `DataE1` (Life Regeneration Rate, 8) life a second (#1672). The probe's Gargoyle, at
205/410 on normal ground at day, read 228, 268 and 308 at 5, 10 and 15 s. Both forms' own `regenHP` 2 is
`regenType` blight, so it doesn't count there. `CAbilityStoneForm` answers the `A_LIFE_REGEN` query with `DataE` (in
milli-HP) while the unit is the `UnitID` form. `S_UnitAbilityLifeRegen` (`s_skills.c`) sums every authored ability's
answer, and `g_phys.c` adds it to the HP regeneration rate like item regeneration, on any ground. That covers a unit
placed or created as `ugrm` too. Whether retail adds the blight 2 on blight is #1784. Test:
`games/warcraft-3/game/tests/t_stone_form_regen.c`.

## Verification

`wc3_unit.stoneform_order_requires_authored_ability_ownership` checks an unowned request is rejected. `wc3_unit.stoneform_uses_authored_transform_endpoints_in_both_directions` supplies non-stock rawcodes in the Astn AbilityData fixture, checks both rebindings, verifies the stone form gains the runtime `alternate` presentation tag, and verifies the ordinary form restores its authored animation properties. `wc3_unit.stoneform_command_applies_to_focused_unit_type_subgroup` checks command-card propagation reaches every selected member of the focused form without crossing into another selected type subgroup. Run them with:

```sh
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_unit.stoneform_*'
```

The round-trip fixture issues `stoneform` and `unstoneform` through `unit_issueimmediateorder`, exercising ownership lookup, shared no-target spell validation, and both authored transforms. The separate ownership test confirms an unowned request is rejected.
