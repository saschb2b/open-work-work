# Gargoyle Stone Form

## Contract

`CAbilityStoneForm` in `game/skills/s_stone_form.c` owns the reversible unit-type change. The `Astn` ability row in `AbilityData.slk` supplies the two endpoints: `DataA1` (`level[0].data[0].id`) is the ordinary unit rawcode and `UnitID1` (`level[0].unitID`) is the stone-form rawcode. Do not encode Gargoyle IDs in the procedure; custom object data can author different endpoints.

The visible statue form also requires the model's `alternate` animation property. Warcraft's stock Stone Form Gargoyle reuses the Gargoyle model and presents its stone geometry through the Alternate animation family, so the ability adds `alternate` after the stone-form rebind and the reverse rebind restores the ordinary form's authored animation properties. The alternate unit type remains authoritative for gameplay stats; the animation property is presentation state.

The procedure validates that the current unit is one endpoint, transforms the same edict with `G_TransformUnitType`, then clears movement goals/progress and returns it to Stand. A landing (`stoneform`) does so at `A_MORPH_END`, 1.0 s after the order (`DataD` + `Dur`), and a takeoff (`unstoneform`) at once, neither waiting the castpt; see [when a unit morph changes type](spell-cast-phases.md#when-a-unit-morph-changes-type). This preserves script and selection identity while the shared transform path rebinds authored unit data. Immediate orders reach the shared spell path, which checks ability ownership before execution.

A command-card Stone Form click is a focused-subgroup command. If several Gargoyles of the active unit type are selected, every controllable member of that focused type subgroup gets the order (`S_FormCommand`, #3293; the click used to cast without one, so its spell events read no order). Other selected unit types are not transformed. The subgroup rawcode is captured before the first transform because `G_TransformUnitType` changes each Gargoyle's `class_id` in place.

## Cooldown

The `Cool1` of 30 s belongs to leaving the stone form, not to entering it. In 1.29.2 a statue took `unstoneform` 3 s
after `stoneform` (the computer's healed Gargoyles, [AI spell casting](ai-spell-casting.md)) and 14 s after it (a
script's order, #1671). The shared cast path starts the cooldown at its commit, before the effect, so entering clears
it in `stone_form_order` and the cast back starts it. Before, the order back was refused until the 30 s ran out, and
only the computer's Gargoyles cleared it, in `ai_cast_stone`. Not measured: whether 1.29.2 lets a Gargoyle that just
left turn to stone again inside the 30 s. Test: `wc3_morph_back.stone_form_takes_unstoneform`.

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
