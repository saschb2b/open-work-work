# Load events and alliance changes

Which registered events never fired here and what 1.29.2 does with them
([#3073](https://github.com/saschb2b/open-work-work/issues/3073)). Code: `S_CargoPublishLoaded` (`skills/s_cargo.c`)
and `G_RunAllianceEventsNow` (`script/limit_events.c`). Tests: `wc3_load_events.*`, `wc3_alliance_change.*`.

## Load events

`EVENT_PLAYER_UNIT_LOADED` and `EVENT_UNIT_LOADED` belong to the unit that is taken. The player event goes to that
unit's owner, the unit event to a trigger that registered that unit. A trigger registered for the holder hears nothing.
Measured with `tools/parity/probes/load-events.j`:

| Holder | Taken by | Player event for |
| --- | --- | --- |
| Goblin Zeppelin | its `load`, the passenger's `smart` | the passenger's owner |
| Burrow | the Peon's `smart`, `battlestations` | the Peon's owner |
| Entangled Gold Mine | the Wisp's `harvest` | the Wisp's owner |
| Meat Wagon | `loadcorpse` | the corpse's owner |
| Meat Wagon with Exhume Corpses | the research, by itself | Neutral Passive, who owns the Ghoul it digs up |
| Kodo Beast | `devour` | the swallowed unit's owner |

- `GetTriggerUnit` and `GetLoadedUnit` are the taken unit, `GetTransportUnit` is the holder.
- The player event comes first, then the unit event.
- The unit is already hidden, and `IsUnitInTransport` and `IsUnitLoaded` are true. That holds in a Kodo's stomach too.
- Letting a unit out raises no event of its own.

When the holder is killed or removed, each living passenger gets a `stop` event and then reads no current order
(`S_CargoHolderGone`). `tools/parity/probes/passenger-stop.j` measured it for a Zeppelin, a Burrow, an Entangled Gold Mine
and a Kodo. `KillUnit` raises it before it returns, `RemoveUnit` afterwards. Ours raised none.

Devour's `UNIT_FLAG_PAUSED` refusal was wrong: 1.29.2 swallows a unit that a script has paused.

## Alliance changes

`TriggerRegisterPlayerAllianceChange(t, player, setting)` runs its trigger inside `SetPlayerAlliance`, before the native
returns, when that player's setting toward any other player really changes. Setting the value it already has raises
nothing, nor does the other player's setting, another kind of setting or a player's setting toward itself.
`GetTriggerPlayer` is null, and the trigger registered last runs first. The registration used to be refused.
`TriggerRegisterPlayerEvent(EVENT_PLAYER_ALLIANCE_CHANGED)` hears `ALLIANCE_PASSIVE` alone. Probe:
`tools/parity/probes/alliance-change.j`.

## Events 1.29.2 did not raise either

`rescue-events.j` also registered the player and the unit form of two more events:

| Event | What was tried |
| --- | --- |
| `EVENT_UNIT_DETECTED` | an invisible Footman that an enemy with True Sight walks up to |
| `EVENT_UNIT_HIDDEN` | Wind Walk, and `ShowUnit(u, false)` |

## Not matched yet

- A `smart` from a passenger makes the Zeppelin issue `load` and fly over in 1.29.2, and the unit waits. Ours walks to it
  ([#3002](https://github.com/saschb2b/open-work-work/issues/3002)).
- At the event a Zeppelin still reads `load` as its order and a Burrow's Peon `smart` or `board`. Ours read none.
- Devour swallows from further away in 1.29.2 ([#3176](https://github.com/saschb2b/open-work-work/issues/3176)).
- Rescue events are measured and not raised yet ([#3175](https://github.com/saschb2b/open-work-work/issues/3175)).
