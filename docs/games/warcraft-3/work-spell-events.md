# Spell Events Of Repairing, Loading And Unloading

1.29.2 casts a worker's Repair and a transport's Load and Drop like spells, so a map's "starts the effect of an ability"
triggers hear them ([#3201](https://github.com/saschb2b/open-work-work/issues/3201)). Ours raised none. Code:
`skills/s_work_cast.c`, called from `s_repair.c`, `s_cargo.c` and `s_cargo_load.c`. Tests:
`python3 tools/oww.py test wc3-engine 'wc3_work_spell_events.*'`. The events of ordinary spells are in
[spell cast phases](spell-cast-phases.md#trigger-events).

## Repair

Measured with `tools/parity/probes/work-spell-events.j` on Lost Temple, for the Peasant (`Ahrp`), Peon (`Arep`), Acolyte
(`Arst`) and Wisp (`Aren`).

| When | Events |
| --- | --- |
| The worker is at the building: inside the order call, after the order's event, or as its walk ends | `SPELL_CHANNEL`, `SPELL_CAST`, `SPELL_EFFECT` together |
| The building is whole, is razed or cancelled, or the money runs out | `SPELL_FINISH`, `SPELL_ENDCAST`, the repair still the current order, then order 0 |
| Another order, the worker's death or `RemoveUnit` | `SPELL_ENDCAST` alone, before the new order's or the death's event, the repair still the current order |
| An order that ends the walk to the building | none |
| The same repair order again, at work | none, not even the order's event, and the order answers true |
| `PauseUnit` or a stun at work | `SPELL_ENDCAST` alone, the repair still the current order, then the hold's own order 851973 |
| The pause or the stun is over | the repair order's event, then the three of a new begin, with a new first payment |
| A helper [takes over a building site](building-construction/human-power-building.md#who-raises-the-building) | `SPELL_FINISH`, `SPELL_ENDCAST`, the repair order's event, then the three of a new begin |

The last three rows are from `work-held-events.j` (a Peasant who mends a Farm and one who helps at a site, each under
`PauseUnit` and a Storm Bolt) and `repair-takeover-events.j`, both for
[#3355](https://github.com/saschb2b/open-work-work/issues/3355).

- CHANNEL, CAST, EFFECT and a lone ENDCAST name the building. FINISH and the ENDCAST after it name nothing.
- An ordered repair or `smart` also gives the building's place. A repair the worker took up itself, by autocast, as the
  builder of a Human building or as the one who takes it over, reads (0, 0).
- A `stop` in the EFFECT trigger keeps the repair from happening. The order native still answers true.
- A script orders an Acolyte's repair as `restoration` (852202) and a Wisp's as `renew` (852161). Ours refused both.
- A Peasant raises the events at its own site, and so does each helper. A building Peon, Acolyte or Wisp, and gold and
  lumber harvesting, raise none.

## Loading and unloading

Measured with `tools/parity/probes/cargo-spell-events.j`, a Goblin Zeppelin and Footmen. The orders themselves are in
[transport script orders](transport-script-orders.md).

| Order | Events |
| --- | --- |
| `load` at a unit | in reach: CHANNEL, CAST, EFFECT of `Aloa` with the unit and its place, the unit's `stop` and `undefend`, then the loaded event, all inside the call. FINISH and ENDCAST with nothing 0.02 s later |
| `stop` in Load's EFFECT trigger | ENDCAST with the unit, which stays outside |
| `unloadall` at a point | on arrival CHANNEL, CAST, EFFECT of `Adro` with the point and no unit. FINISH and ENDCAST 0.5 s (the hold's `Dur`) after the last unit |
| `unload` of one unit, boarding a Burrow or a mine | none |

## Battle Stations and Stand Down

Measured with `tools/parity/probes/burrow-spell-events.j` and the two last Burrow cases of `cargo-spell-events.j`
([#3272](https://github.com/saschb2b/open-work-work/issues/3272)). Both are ordinary casts without a target: no cast
point, and the Burrow's backswing (`castbsw` 0.51 s, in ROC and TFT). Tests: `wc3_burrow_spell_events.*`.

| `battlestations` (852099, `Abtl`), `standdown` (852113, `Astd`) | Events and order |
| --- | --- |
| Taken | order event, CHANNEL, CAST, EFFECT, the Peons' orders, all inside the call. FINISH and ENDCAST 0.51 s later, then order 0. None of them names a target, not even the caster |
| `battlestations` with no Peon to call | refused, no event |
| `standdown` of an empty Burrow | taken, with every event |
| The same order again during the backswing | true, no event. A Peon that came near meanwhile is not called |
| `stop` in the EFFECT trigger | ENDCAST alone. No Peon is called or let out |
| `stop`, an attack or the other of the two during the backswing | ENDCAST alone, then the new order. Called Peons still come |
| An attack after `standdown` | refused, as nobody is aboard. The cast goes on |
| The Burrow's death or `RemoveUnit` | ENDCAST alone, before the death event |

A Burrow that was shooting stops for the cast and takes up an enemy again afterwards. Ours carried both out as plain
commands: no events, and the order read for good. They are now `AB_SPELL` rows that run through the shared cast path
(`CAbilityBattlestations` in `s_cargo.c`, `CAbilityStandDown` in `s_cargo_drop_all.c`). `S_OrderCastGoesOn` answers the
repeated order. The buttons give every selected Burrow the order, so they raise the same events.

## In the code

- `workCast_t` is the begun work: the ability, its target by edict number and spawn time, and its point. The record is
  freed when the work ends and is saved (version 313).
- `S_WorkCastBegin` publishes the first three events and runs their triggers before the work is done, so it answers
  false when one of them stopped the unit. Each event's triggers run before the next is raised, so an order given at
  CHANNEL is heard before CAST. That order is measured for items ([an item without a
  target](script-item-use.md#an-item-without-a-target), which begins one inside its call), not for work.
- `S_WorkCastFinish` ends work that is done. It runs its triggers while the order is current and answers false when one of
  them gave the unit something else to do.
- `S_TakeChannelEnd` also takes begun work, so a stop, a move, an attack order at a point and a death raise its ENDCAST
  on the path a cut channel uses. Any other way off the work goes through `S_WorkCastCut`.
- `S_WorkStartNow` begins the work of a unit already in reach once its order's event is published.
- `S_RepairGoesOn` answers a script's repeated repair order.
- `S_HoldEndsRepair` ends the work as a pause or a stun begins, ahead of the hold's own event. The worker walks up again
  behind it, so its next think after the hold begins anew.
- `G_StopConstruction` leaves a builder at work to its next think, which finds the site gone and ends the repair.

## Not matched yet

- Work ends on our 0.1 s frame, retail's within 0.01 to 0.03 s. An unloading Zeppelin and an autocast repair likewise
  start up to a frame later.
- A Peon or Wisp 288 from a finished building's centre walks 0.13 s before it repairs, an Acolyte 0.04 s. Ours counts
  them in reach at once.
- An order other than stop, smart, move, attack at a point or repair. Its ENDCAST comes first, but
  `GetUnitCurrentOrder` in that trigger already reads the new order.
- When the Burrow dies, 1.29.2 raises a second `board` target order for each Peon on its way, before the ENDCAST. When it
  is removed, each gets a `board` order at a point 0.5 s later. Ours raises neither.

## Not measured

- A player's repeated click on the building under repair. Ours begins the repair anew.
- A repeated `load`, and loading or unloading cut by a stun or by `PauseUnit`.
