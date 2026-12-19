# Event filters and units in range

How 1.29.2 uses the `boolexpr` of an event registration, and when `TriggerRegisterUnitInRange` finds a unit
([#3072](https://github.com/saschb2b/open-work-work/issues/3072)). Code: `script/event_filters.c` and
`script/unit_range.c`. Tests: `wc3_event_filters.*`, `wc3_units_in_range.*`.

## Filters

A filter runs when its event is handed to its trigger: after the triggers registered before it, right before that
trigger's condition. `GetTriggerUnit` is null in it and `GetTriggerEventId` is 0, except that a range filter's trigger unit is the
unit that came. A disabled trigger still asks its filter. The filters of enter and leave regions have no trigger unit
either and run earlier, see [order of region events](region-event-order.md). Outside a filter `GetFilterUnit` is null, also
in the trigger's own condition and action. Ours gave the trigger unit.

`tools/parity/probes/event-filter-kinds.j` raises the events one after the other, each with a filter that refuses, and
`event-filters.j` a few of them with filters that pass. Most events ask with their own unit: the ordered, the selected,
the casting one, the building that trains or upgrades. The exceptions (`filter_uses` in `event_filters.c`):

| `TriggerRegisterPlayerUnitEvent` | Filter |
| --- | --- |
| `ATTACKED` | asked with the attacker |
| `SUMMON` | asked with the summoner |
| `LOADED` | asked with the transport |
| `RESCUED` | asked with the [rescuer](rescue.md) |
| `TRAIN_FINISH` | asked with the trained unit |
| `PAWN_ITEM` | asked with the shop |
| `DEATH`, `CHANGE_OWNER`, `RESEARCH_*`, `HERO_*`, `DROP_ITEM`, `PICKUP_ITEM`, `USE_ITEM` | not asked, the trigger always runs |

| `TriggerRegisterFilterUnitEvent` | Filter |
| --- | --- |
| `ACQUIRED_TARGET`, `TARGET_IN_RANGE` | asked with the target |
| `ATTACKED` | asked with the attacker |
| `SUMMON` | asked with the summoned unit |
| `PAWN_ITEM` | asked with the shop |
| `TRAIN_FINISH` | asked with the trained unit |
| `RESCUED` | asked with the [rescuer](rescue.md) |
| `ISSUED_*ORDER`, `TRAIN_START`, `TRAIN_CANCEL` | not asked, the trigger always runs |
| `DAMAGED`, `DEATH`, `DECAY`, `SELECTED`, `DESELECTED` | neither the filter nor the trigger ever runs |

Ours dropped the filter of a player-unit event, so its trigger ran for every unit of the player. It refused
`TriggerRegisterFilterUnitEvent`, so no such trigger ran.

`GetTriggerUnit` in `EVENT_PLAYER_UNIT_SUMMON` is the summoned unit, in `EVENT_UNIT_SUMMON` the summoner. Ours gave the
summoner in both.

## Units in range

`tools/parity/probes/range-looks.j` watches a paused Footman with a range of 300.

- 1.29.2 looks every 0.125 s. It takes every unit in range that it did not find there at the look before: one that
  walked in, but also one that stood there before the registration, was made there, shown, unloaded or revived.
- A unit that leaves and returns between two looks does not count again.
- A unit the filter refused is asked again only after it was away at a look.
- The range reaches the edge of the unit that comes. A Peasant (collision 16) counts from 310 and not from 320, a Town
  Hall (176) from 440 and not from 480.
- The watched unit may be hidden or dead. A hidden or dead unit that comes does not count, nor does a corpse or a unit
  with Locust. Buildings, flyers and invisible units count.
- Each registration has its own range, filter and memory. The filter runs right before its trigger, unit by unit.

Ours only counted a step across the range and, once, a newly made unit.

`G_LookForUnitsInRange` runs at the end of `G_RunEntities`, so ours looks every 0.1 s. Each unit remembers where the last
look found it (`edict_t.look`), and a registration that it has had its first look (`event_t.limit_seen`). Both are in the
[save](save-load.md) since version 303.
