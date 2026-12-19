# Rescuable units

Units that another player rescues by coming near: `SetUnitRescuable`, `SetUnitRescueRange`, rescuable player slots and the
two rescue events ([#3175](https://github.com/saschb2b/open-work-work/issues/3175)). The natives did nothing here and
nothing raised the events. Code: `script/unit_rescue.c`, `core/map_control.h` and `G_ConfiguredSlotAlliances`
(`core/g_utils.c`). Tests: `wc3_unit_rescue.*`.

The engine only raises the events. Blizzard.j's `TriggerActionUnitRescuedBJ` hands the unit over, recolors it and plays the
sound, or a map's own trigger does. Blizzard.j registers it for every player once a slot is rescuable or
`MakeUnitRescuableToForceBJ` was called.

All of it was measured in 1.29.2 on Lost Temple, two runs each:

| Probe in `tools/parity/probes/` | Shows |
| --- | --- |
| `rescue-events.j` | both events in the order they come, who rescues, who does not |
| `rescue-range.j` | the range, the moment of the looks, rescuers and owners |
| `rescue-marks.j` | several marks, unmarking, rescuable slots, the filter |
| `input-rescue.j` with `input-probe.py` | a picture: prisoners of Blizzard.j's `MakeUnitRescuableToForceBJ` change sides |

## Range and moment

- The range is 384 unless `SetUnitRescueRange` set one after the mark. A range set before the mark is lost. Marking again
  keeps the range. 0 finds nobody.
- It reaches from the centre of the marked unit to the edge of the rescuer, whatever the marked unit's own size: a Footman
  (collision 31) rescues from 414.6 and not from 415.0, a Peasant (16) and an Abomination (48) accordingly.
- The first look comes 0.5 s after the mark, the next ones every 0.5 s. Each unit keeps its own beat.
- `PauseUnit` on the marked unit stops its wait.

## Who rescues

- Of several units in range the oldest rescues, not the nearest.
- A unit that was just rescued and handed over rescues the next one in its own range, so a line of prisoners comes free
  one after the other.
- Workers, Heroes, buildings, wards, catapults, paused and invisible units and a computer's units rescue. Flyers, hidden
  and dead units and units with Locust do not.
- A sleeping, invulnerable, hidden or flying unit is rescued, also after it was given to another player, even to the
  rescuer. A dead or paused one is not.

## Marks

- **Only the first marked player counts.** `SetUnitRescuable(u, p, true)` for a second player does nothing, so
  `MakeUnitRescuableToForceBJ` for all players lets only Player 1 (red) rescue.
- `SetUnitRescuable(u, p, false)` for that first player ends it for good: marking again does nothing. For another player
  it changes nothing.
- A mark is used up by the rescue. After the events the unit can be marked anew, inside them it cannot.
- A marked unit has the ability `Arsc`: `GetUnitAbilityLevel(u, 'Arsc')` is 1 until it was rescued, also after it was
  unmarked. `UnitAddAbility(u, 'Arsc')` adds nothing.

## Events

`EVENT_PLAYER_UNIT_RESCUED` comes first, for the owner the unit had at the look, then `EVENT_UNIT_RESCUED`.
`GetTriggerUnit` is the rescued unit and `GetRescuer` the one that came. A trigger that hands the unit over does not start
the new owner's player trigger. Both [filters](event-filters.md#filters) are asked with the rescuer.

## Rescuable player slots

A unit is marked as it is made when its player's controller is `MAP_CONTROL_RESCUABLE` **and** that player grants somebody
`ALLIANCE_RESCUABLE`. The first player with the grant can rescue it. Either setting alone marks nothing, nor do settings that
come after the unit, nor giving a finished unit to such a player.

A slot that is rescuable in the map's player table or after `config()` begins passive both ways with everybody, so nobody
fights its units. It does not grant `ALLIANCE_RESCUABLE` by itself, and neither does
Blizzard.j: the map's script has to.

None of the 97 maps shipped with 1.29.2 calls a rescue native.

## Saves

The mark, its range and the moment of the next look are in the save (`rescue_t`) since version 307.

## Not matched yet

- Ours looks on frames of 0.1 s, so a rescue comes up to 0.1 s late.
- Two spots of the probes are blocked ground on Lost Temple. Ours moves a unit off them, 1.29.2 leaves it there
  ([#3126](https://github.com/saschb2b/open-work-work/issues/3126)), so `rescue-marks.j` and `rescue-range.j` differ there.
