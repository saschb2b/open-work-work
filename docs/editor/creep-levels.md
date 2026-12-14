# Creep levels in the Unit palette

Part of the [map editor](../editor.md): the [Unit palette](units-and-items.md), for building
[creep camps](creep-camps.md).

A melee camp is built to a level: the game sums its creeps' `UnitBalance.slk` `level` (`ed_camps.c`). World Editor
1.29.2's Unit palette shows only icons, so finding a level 3 creep meant hovering each one for its tooltip. Two
additions, the editor's own (`ed_creeplevel.c`):

- **Badges.** Under Neutral Hostile and Neutral - Naga (`Ed_CreepRace`: The Frozen Throne's melee camps hold Naga
  creeps too), each unit's icon carries its level in the bottom-right corner, white on dark so it reads on any art.
  A level 0 shows none; items and the start location never do. The search list (the palette's filter box) badges
  the same objects.
- **The level menu.** The row the items' level and class menus take, empty for the other races, holds the items'
  level menu for these two races: `WESTRING_ANYLEVEL`, then `WESTRING_LEVEL` 0 to the highest creep level of the
  tables (`edu.clevels`). A level lists only the creeps of that level; Any Level lists all. Another race puts the
  menu back on Any Level, since the items' levels and the creeps' are different menus.

A unit's level is its table row's (`w3UnitRow_t.level`); a custom unit of the map's object data shows its base's.
**TODO:** a level changed in the Object Editor (`ulev`) is not followed, as the custom unit's race and group are not
([units and items](units-and-items.md)).

**Design** (game-design skill, `interface/menus-and-screens.md`, chunk by frequency: the level is what a
cartographer sorts creeps by, so it sits on the icon and one menu away): the badge reuses the camp label's number
rather than a colour, which carries no meaning on its own.

Checks: `editor_creeplevels.the_unit_palette_shows_and_filters_creep_levels` (`test_editor_creeplevels.c`), in each
edition: Neutral Hostile shows the level menu and nXcr's level (3 in Reign of Chaos, 4 in The Frozen Throne, the
fixtures' `UnitBalance.slk`) on its icon; its level keeps it and the level below hides it; the items reset the menu
and show no badge; The Frozen Throne's Naga nXng shows level 7.
