# The Label Over A Unit Under The Cursor

What the small box over a unit, building, item or gate says, for each player who points at it
([#3011](https://github.com/saschb2b/open-work-work/issues/3011)). Ours named every unit by its type in white.
Where the box is drawn and how the bars stack under it:
[world-unit hover health](economy-and-unit-presentation.md#world-unit-hover-health).

## What 1.29.2 says

Measured in TFT with `tools/parity/probes/input-hover-label.j` and `.txt`, 70 stages; the label is the same for a free
cursor and with the Move button armed. Lines start at one edge.

| Under the cursor | Label |
|---|---|
| Your own unit or building, also invulnerable or a shop | none, only the bar and the ring |
| Another player's unit, building or shop | the owner's name in the relation's colour, never the type |
| Your own Hero | proper name, "Level N" |
| Another player's Hero | the owner's name, then proper name and "Level N" in white |
| Your own Haunted Gold Mine | its name, "Gold: N" |
| Another player's | the owner's name, then its name and "Gold: N" |
| Neutral Hostile's unit or building | its own name; "Level N" unless the level is 0 (Farm, Healing Ward) |
| Neutral Hostile's gold mine | its name alone, no gold |
| Neutral Passive's Hero, gold mine | proper name and level; name and gold |
| Neutral Passive's building with `nbmmIcon` 1 in `UnitUI.slk` (shops, fountains, Tavern, Way Gate, camps) | its name |
| Any other Neutral Passive unit or building (Villager, Farm, City Building, Obelisk) | none |
| Neutral victim's and neutral extra's units, a neutral victim's Goblin Merchant | none; Heroes and mines as above |
| Item, gate | its name in white |
| Tree | none |

- **Colour:** `UI\MiscData.txt` `[SelectionCircle]`, as the ring: ColorFriend for an ally who shares control,
  ColorNeutral for another ally or a player at peace, ColorEnemy for an enemy. The player's own colour plays no part.
- **Names:** a name of any length is shown whole. A colour code inside it holds until its `|r`; the rest goes on in the
  relation's colour, not in white. `SetPlayerName` counts at once, `""` removes the label.
- **An empty slot has no name.** `GetPlayerName` answers "Player 3", but the label stays empty until a script names the
  slot, even with those very words.
- **A neutral player's name never shows,** also after `SetPlayerName`.
- **Bars:** an invulnerable building has no bar, with the cursor or with Alt held. An invulnerable unit keeps its bar,
  whether `Avul` or `SetUnitInvulnerable` made it so. A Goblin Merchant without `Avul` has one.

## How ours works

- `UI_PublishHoverLabel` (`games/warcraft-3/game/hud/hover_label.c`) writes the whole text for one viewer into the
  snapshot's existing `name` slot and the level or gold into `hover_value`; the client adds the "Level" or "Gold:" line
  from the words the host sent with the layout. Nothing new goes over the wire, and a client learns a player's name
  only over units it may point at.
- **The name pool** (`CS_GENERAL`, 256 slots of 32 bytes, eight to a configstring): a text longer than 31 bytes runs on
  through the next slots of the same configstring, `G_NameConfigstring` finds the run and cuts only past 255 bytes,
  between characters. It cut every name after 31 bytes, also in the middle of an umlaut.
- **Who has a name:** `G_PlayerOwnName` (`games/warcraft-3/game/player/g_player_name.c`). HACK: `jass.name` of an empty
  slot holds "Player 3" from the start, so a script that gives the slot exactly this name shows no label here.
- **Items** take their name from the profile's `Name`, as the inventory does, and from `BlzSetItemName`. They showed
  `ItemData.slk`'s English comment ("potion of healing") in every language.
- **The pointer's ring** needs neither a label nor a bar: `CL_EntityAllowsWorldHover` also accepts an entity with an
  overlay category, which every unit in sight has. Otherwise your own invulnerable building could not be hovered.

## Not the same yet

- The bars have one width here; 1.29.2's follow the unit's size
  ([#3086](https://github.com/saschb2b/open-work-work/issues/3086)).
- Our text keeps its own size, which the owner chose for readability.
- Not measured: what an observer or a replay's viewer reads. Ours treats them as a player without alliances.

## Tests

`wc3_hover_label.*` (each viewer, Heroes, mines, neutrals, empty slots, renames, long names, bars, the name pool),
`client_layout.context_name_spans_the_slots_of_one_configstring`,
`client_input.name_only_entity_survives_default_hover_filter`.

```sh
python3 tools/oww.py test wc3-engine 'wc3_hover_label.*'
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-hover-label.j tools/parity/probes/input-hover-label.txt --size 1024x768
```
