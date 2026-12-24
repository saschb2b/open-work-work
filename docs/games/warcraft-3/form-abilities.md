# The abilities a unit keeps as its type changes

A unit gets another type as it takes its other form (a morph, a burrow, a Hero's Metamorphosis) and as a building is
upgraded. `G_TransformUnitType` (`games/warcraft-3/game/units/m_unit.c`) does each of them. The handle, the owner and the
guard post stay. This page is about what a script gave the unit or took from it
([#3267](https://github.com/saschb2b/open-work-work/issues/3267)). The autocast of a form has
[a page of its own](form-autocast.md).

Measured in 1.29.2 with `tools/parity/probes/morph-abilities.j` (the forms of 12 units, there and back),
`morph-abilities2.j` (a Keep, a Guard Tower, a Spirit Tower and the order events) and `morph-own-ability.j` (a morph's own
ability).

## What a script gave or took

| What the script did before | After the turn, on the way there and back |
|---|---|
| `UnitAddAbility` | gone |
| `UnitAddAbility`, then `UnitMakeAbilityPermanent` | kept |
| `UnitAddAbility` of a Hero ability (`ANcr`, `AEme`, `ANrg`) to a Hero | kept, as the ones it learned |
| `UnitRemoveAbility` of the type's own, Attack included | there again as soon as the unit has a type with it |
| The same on a building that is upgraded (`Abds` of a Scout Tower) | still gone |
| `UnitRemoveAbility` of a Hero ability it had learned | still gone |
| `SetUnitInvulnerable(u, true)`, which gives `Avul` | gone, and the unit takes damage |
| The same, then `UnitMakeAbilityPermanent(u, true, 'Avul')` | kept, and the unit takes none |

A Hero ability given to a unit that is no Hero is not measured. Ours drops it.

`G_FormLeave` (`units/unit_form.c`) takes the given abilities away while the unit still has its old type, so that each
ends with its bonus, and forgets what was taken from a unit, but not from a building. `G_FormTake` then gives Attack
back and raises the [off orders](issued-target-order-events.md#off-orders-as-a-unit-goes) of a Defend or an Immolation
that went. Ours kept
both lists through every turn: Defend given to a Druid of the Claw stayed on the bear, and a Roar taken from it was gone
for good. `SetUnitInvulnerable` adds and removes `Avul` as 1.29.2 does. It set a flag alone.

An ability the engine gives for its own ends must be made permanent, or the next turn takes it: the Soul Trap's `Asou`
(`skills/s_item.c`) is. A melee start makes the Town Hall's `Amic` permanent in `Blizzard.j`.

Tests: `tools/oww.py test wc3-engine 'wc3_form_abilities.*'`.

A Robo-Goblin that is sent back loses the life of its Strength bonus at the order in 1.29.2 and at the turn here.
