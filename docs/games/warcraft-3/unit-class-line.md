# The level and class under a unit's name

The info panel has a line under the name of a selected unit. A Hero's reads `Level 2 Paladin`. Any other unit has its
level and its class there, as far as it has them ([#3305](https://github.com/saschb2b/open-work-work/issues/3305)).
Measured in 1.29.2 with `tools/parity/probes/input-class-line.j`, 61 units with a picture each:

| Unit | Line |
|---|---|
| Footman, Naga Myrmidon, Infernal, Sheep, Villager, Water Elemental, Mountain Giant | none |
| Meat Wagon, Siege Engine, Pocket Factory | `Mechanical` |
| Destroyer, Acolyte | `Undead` |
| Tauren | `Tauren` |
| Ogre Warrior | `Level 3` |
| Goblin Zeppelin | `Level 1 Mechanical` |
| Skeletal Orc Champion | `Level 8 Undead` |
| Monster Lure, of level 0 | `Level 0` |
| Farm, Ziggurat, Goblin Merchant, Fountain of Health | none |
| Forgotten One, a building of the race `creeps` | `Level 15` |

## Level

`INFOPANEL_LEVEL` and `INFOPANEL_LEVEL_CLASS` show for the race `creeps` in `UnitData`, whoever owns the unit: a player's
own Ogre Warrior, an enemy's and a hostile one read the same. No other race has the level, although a Footman's is 2.
The [hover label](hover-label.md) goes by the owner instead.

## Class

- The name comes from `[Categories]` in `Units\UnitGlobalStrings.txt`. A unit with several classes shows the first of
  Giant, Undead, Mechanical and Tauren. No unit of the stock data is a `giant`, so only a map shows that one. `Ward`,
  `Sapper`, `Peon`, `Ancient` and `TownHall` have no name there.
- `UnitAddType` and `UnitRemoveType` count: a Footman made Mechanical reads `Mechanical`, and a Skeleton Warrior without
  its undead type has no line.
- A building names no class, neither its own `Mechanical` nor one a script gives it. An uprooted Ancient is no building.

## When it changes

1.29.2 writes the line anew when a selected Ancient uproots. A type a script gives or takes while the unit is selected
does not show: 1.5 s later the panel was the old one. Ours does the same. The end of an Ancient's morph sends the panel
again (`ancient_root_commit` in `games/warcraft-3/game/skills/s_utility_abilities.c`).

A unit's timer (Hex, Polymorph) takes the line over
([timed status](timed-status-presentation.md#label-and-buff-icons)).

## In ours

`HUD_UnitClassLine` (`games/warcraft-3/game/hud/hud_class_line.c`) writes the line, for the
[panel of a hold](hold-panel.md) as well. Before, only undead units
([#2363](https://github.com/saschb2b/open-work-work/issues/2363)) and the Orc Transport Ship
([#2433](https://github.com/saschb2b/open-work-work/issues/2433)) had a class, and no unit a level. The tests are
`wc3_unit_class_line.*` and `wc3_ancient_root.a_change_of_mode_sends_the_info_panel_again`. The scene:

```bash
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-class-line.j \
  tools/parity/probes/input-class-line.txt --side both --timeout 500
```
