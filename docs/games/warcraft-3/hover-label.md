# The Label Over A Unit Under The Cursor

What the small box over a unit, building, item or gate says, for each player who points at it
([#3011](https://github.com/saschb2b/open-work-work/issues/3011)). Ours named every unit by its type in white.
Where the box hangs and how large the bars are: [height and size](#height-and-size). The layers behind it:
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
| Tree, debris whose `selectable` in `DestructableData.slk` is 0 (spikes, a wharf; TFT) | none, no ring, plain cursor |

- **Colour:** `UI\MiscData.txt` `[SelectionCircle]`, as the ring: ColorFriend for an ally who shares control,
  ColorNeutral for another ally or a player at peace, ColorEnemy for an enemy. The player's own colour plays no part.
- **Names:** a name of any length is shown whole. A colour code inside it holds until its `|r`; the rest goes on in the
  relation's colour, not in white. `SetPlayerName` counts at once, `""` removes the label.
- **An empty slot has no name.** `GetPlayerName` answers "Player 3", but the label stays empty until a script names the
  slot, even with those very words.
- **A neutral player's name never shows,** also after `SetPlayerName`.
- **Bars:** an invulnerable building has no bar, with the cursor or with Alt held. An invulnerable unit keeps its bar,
  whether `Avul` or `SetUnitInvulnerable` made it so. A Goblin Merchant without `Avul` has one. A breakable object keeps
  its bar after `SetDestructableInvulnerable`; holding Alt shows none over it.

## Height and size

Measured in TFT at 1024x768, where one FDF unit is 1280 pixels, with `tools/parity/probes/input-label-height.j` (52
things) and `input-label-view.j` (camera distances, transports, hurt units, labels without a bar)
([#3089](https://github.com/saschb2b/open-work-work/issues/3089),
[#3086](https://github.com/saschb2b/open-work-work/issues/3086)).

| | 1.29.2 |
|---|---|
| The point all hangs on, over a unit or building | 16 world units above the model's bounds in the current sequence times the type's `modelScale` |
| over an item | 100 above its origin, whatever the model |
| over a breakable object | 200 above its origin, whatever the model or its scale |
| Life bar | 0.004 high, its inner top edge on that point |
| Frame | opaque black, 0.001 around all bars together |
| Width of a bar | selection radius times 0.001: `UnitUI.slk` `scale` times 36, or half of `selcircsize` |
| Label | its lower edge on the point, 0.00225 higher over a life bar |
| Its text | `MiscUI.txt`'s `[FontHeights]` `UnitTipUnitName`, 0.011, the lines 0.01575 apart in a box 0.023 tall for one (1600x1200, [#2987](https://github.com/saschb2b/open-work-work/issues/2987)); ours was 0.010 |

Pixels of a bar's width: Footman 46, Paladin 58, Farm 115, Barracks 230, barrel 51, crates 38, igloo 164. The camera's
distance changes none of it, nor does `SetUnitScale`.

- **Colours:** the texture of both bars is `SimpleHpBarConsoleSmall`; life runs green, yellow, red, mana is pure blue.
- **Mana** shows with Alt only. It takes the life bar's place, which moves up by one bar; no gap parts them.
- **How the heights were found:** stages s1 to s9 show the same things from 900, 1650 and 2500 away. A height above the
  ground grows on screen as the camera comes near, an offset on the screen does not, so the three distances part the two:
  199.8 and 4.9 pixels for crates, 100 for items, 13 to 17 for a Footman and 14.5 to 19 for 27 kinds of units.
- **Places of a transport** (Zeppelin, Meat Wagon, Burrow, mines with Wisps) show to the owner alone and only while
  someone is inside, also without the cursor. They hang below the lowest bar, 0.005 high, and leave it where it is: gaps
  of 0.002, taken places yellow, free ones the same picture at about 0.15, black at 0.7 behind them.

## How ours works

- `UI_PublishHoverLabel` (`games/warcraft-3/game/hud/hover_label.c`) writes the name's number for one viewer into the
  snapshot's existing `name` slot and the level or gold into `hover_value`; the client adds the "Level" or "Gold:" line
  from the words the host sent with the layout. Nothing new goes over the wire.
- **Two names over another player's Hero:** the owner's line is a name of its own, in the bits above the level
  (`ENT_HOVER_LABEL`), and `SCR_ContextName` puts it over the Hero's. One text for both was new to the pool at each first
  meeting, so every client learned of it. Lines, unit names and a line over each type of mine are named while the map
  loads (`UI_NameHoverOwner`, [named media](../../architecture/named-media.md#two-names-in-one-label)).
- **The name pool** (`CS_GENERAL`, 4,096 slots of 32 bytes, eight to a configstring): a text longer than 31 bytes runs on
  through the next slots of the same configstring, `G_NameConfigstring` finds the run and cuts only past 255 bytes,
  between characters. It cut every name after 31 bytes, also in the middle of an umlaut. A renamed player's old lines are
  given back (`G_ForgetName`).
- **Who has a name:** `G_PlayerOwnName` (`games/warcraft-3/game/player/g_player_name.c`). HACK: `jass.name` of an empty
  slot holds "Player 3" from the start, so a script that gives the slot exactly this name shows no label here.
- **Items** take their name from the profile's `Name`, as the inventory does, and from `BlzSetItemName`. They showed
  `ItemData.slk`'s English comment ("potion of healing") in every language.
- **The pointer's ring** needs neither a label nor a bar: `CL_EntityAllowsWorldHover` also accepts an entity with an
  overlay category, which every unit in sight has. Otherwise your own invulnerable building could not be hovered.
- **The pointer's colour** goes by the relation too, except over a mine and an item
  ([measured](cursor-rendering.md#race-targeting-and-held-item-integration)).

- **Width and height of the bars:** the server sends one layout for all things. A row (`FT_FRAME`) of
  `LAYER_WORLD_HOVER` names its width per unit of selection radius in `value`, and the client multiplies
  (`SCR_HoverRowWidth`). Bars and frames stretch over their row.
- **The point:** `R_EntityOverheadPosition` (`games/warcraft-3/renderer/r_game.c`). The snapshot does not say what a thing
  is, so a thing under the pointer that is no unit counts as a breakable object when the game lets it show a bar
  (`renderEntity_t.hover_bar`), else as an item.

## Not the same yet

- `SetUnitScale` lifts our bar with the model. The client knows only the product of both scales; telling them apart needs
  another field in the snapshot.
- Our text keeps its own size, which the owner chose for readability.
- Not measured: what an observer or a replay's viewer reads. Ours treats them as a player without alliances.

## Tests

`wc3_hover_label.*` (each viewer, Heroes, mines, neutrals, empty slots, renames, long names, bars, cargo, the name pool,
nothing named at a first sight),
`client_layout.hover_rows_are_as_wide_as_the_selection_radius`, `client_layout.empty_segments_take_their_own_colour`,
`renderer_game.hover_label_height_of_units_items_and_breakables`,
`client_layout.context_name_spans_the_slots_of_one_configstring`,
`client_layout.context_name_puts_the_owners_line_over_the_name`,
`client_input.name_only_entity_survives_default_hover_filter`.

```sh
python3 tools/oww.py test wc3-engine 'wc3_hover_label.*'
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-hover-label.j tools/parity/probes/input-hover-label.txt --size 1024x768
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-label-height.j tools/parity/probes/input-label-height.txt --size 1024x768
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-label-view.j tools/parity/probes/input-label-view.txt --size 1024x768
```
