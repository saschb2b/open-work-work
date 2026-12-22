# The autocast of a form and of a late research

A unit's autocast starts with its type's [default active ability](autocast.md#default-active-ability). Two things come
after the creation: the unit turns into its other form, and the research its default waits for is finished. Both are in
`games/warcraft-3/game/skills/s_form_autocast.c`.

Measured in 1.29.2 with `tools/parity/probes/crow-landing-autocast.j` (#3324) and
`tools/parity/probes/autocast-at-research.j` (#3296), for the Druid of the Talon with its Storm Crow and the Crypt Fiend
with its burrow. Tests: `games/warcraft-3/game/tests/t_form_autocast.c`.

## Each form keeps its own switch

The druid's Faerie Fire (`Afae`) and the crow's (`Afa2`, which waits for `Reec`) are two switches. A turn leaves one as
it is and takes up the other:

| The form it turns into | How its autocast starts | From then on |
|---|---|---|
| The other form (the crow), first time | On, whatever the druid's was | As the unit last had it there |
| The normal form (the druid), in a unit made as a druid | As it was at the takeoff | The same |
| The normal form, in a unit made as a crow | Off, until its player switches it on | The same |

The normal form is the one the form ability names in `DataA`, the other its `UnitID`. An autocast whose research is
missing counts as off when the unit leaves that form.

`unitState_t.form_type` and `form_autocast` hold the type the unit turned from last and the autocast that had on, 0 for
off. `form_autocast_take` swaps them with the unit's own at each turn. Both are saved.

Ours switched the new form's default on at every turn: a druid whose player had switched Faerie Fire off landed with it
on, and so did one made as a crow.

A form without a default (`auto` blank) is left as it was: its own autocasts, such as a Militia's Repair, have not been
measured. Nor has an ability that both forms carry, which only a custom map has.

### The on order

The unit issues the on order of its new form's autocast if that is on, and no order if it is off. It is an event alone:
the form's own order stays the unit's current one, to the cast's `ENDCAST` (`spell-end-moments.j`, #3293).

| Turn | When | Current order at the event |
|---|---|---|
| Landing | 1.6 s, as the unit turns | `unravenform` |
| Rising from a burrow | 1.4 to 1.5 s, as the unit turns | `unburrow` |
| Takeoff of the crow | 0.6 s, as its hold (`Dur`) ends | `ravenform` |
| The Destroyer's | 1.0 s of its 1.1 s | `avengerform` |

A takeoff turns the unit at once and has the order its altitude's change (`DataC`) later, or at the end of the hold if
that comes first (`spell_rise_think`, `destroyer-form-orders.j`, #3323). The crow was taken for silent before (#1866,
#2824): without `Reec`, which the older probes had not researched, it is.

## A default whose research comes late

Selecting an autocast and casting it are separate. `A_AUTOCAST_SET` is not gated by research, so a Shaman (`auto=Ablo`,
`[Ablo] Requires=Rost`, `Requiresamount=2`) trained before Shaman Master Training keeps `Ablo` as its selection
(`unitState_t.autocast`, `AI_AUTOCAST_ACTIVE`). Until the research completes:

- `G_UnitAutocastIsOn` answers false, so the command card shows no glow and `G_TryUnitAutocast` does nothing;
- `A_AUTOCAST_ACQUIRE` stays gated by `G_UnitAbilityResearchAvailable` in `S_AbilityMessage`;
- the unit is made, and rises from its burrow, without an on order (`autocast-pending-order.j`, #3293), and refuses the
  off order.

The research switches the default on in every unit that has it in its form of that moment, and the unit issues the on
order (`S_ResearchAutocasts`, called by `G_ApplyTechLevelToOwnedUnits`):

- at the level the ability asks for: `Rost` 1 does nothing, `Rost` 2 gives `bloodluston`;
- inside the script's `SetPlayerTechResearched`, or ahead of `EVENT_PLAYER_UNIT_RESEARCH_FINISH` when a building did it;
- as an event alone: a standing unit reads 0 as its current order there, and a unit on patrol walks on.

A unit in its other form does not hear of it and stays off there: a Crypt Fiend in its burrow at the end of `Ruwb` rises
with Web off, and a crow made before `Reec` that landed before it takes off again with Faerie Fire off. Its player can
switch it on.

The idle scan of the unit runs again on the next frame. In 1.29.2 a crow cast Faerie Fire within half a second of
Enchanted Crows (#2244).
