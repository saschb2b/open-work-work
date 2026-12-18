# Upgrades

Part of the [map editor](../editor.md): a tab of the [Object Editor](object-editor.md), milestone
[M4: map properties and object data (begun)](map-properties.md).

The Upgrades tab (`WESTRING_OE_TYPECAT_UPGR`, roots `WESTRING_GE_STANDARDUPGRS` and `WESTRING_GE_CUSTOMUPGRS`, the
dialogs' and menu's `WESTRING_GE_*` and `WESTRING_MENU_OE_UPGR_*`) edits `war3map.w3q`. Its kind row in
`w3_obj_kinds` (`games/warcraft-3/common/w3_objects.c`) names what differs from the other tabs; the tree, list,
dialogs, edits and undo are the Object Editor's own code.

| What | Where it comes from |
|---|---|
| Standard upgrades | the rows of `Units\UpgradeData.slk` (`upgradeid`); a row with `version` 1 is The Frozen Throne's (31 of 1.29.2's rows). The tree puts each under its `race`, named by that field's type (`unitRace` in `UI\UnitEditorData.txt`); the races the type does not list (`naga`, `unknown`) share one node shown as `?`. **TODO:** World Editor's tree is its code's; grouping by race, this order and where it puts those races are not compared |
| Fields | `Units\UpgradeMetaData.slk`, 37 rows in 1.29.2, identical in `War3.mpq` and `War3x.mpq`; the categories `data` and `tech` join `[ObjectEditorCategories]` |
| A value per level | `repeat` 1: `gnam`, `gnsf`, `gtp1`, `gub1`, `ghk1`, `gar1`, `greq`, `grqc`. The list shows such a field once for each level, 1 to the upgrade's own `glvl` (the kind's `levels` field; a map's modification of it counts at once), named `WESTRING_GEVAL_LVL` ("Level %d") before its label. The rows without a level come first, then each level's. **TODO:** how World Editor puts the level and the label together, and its row order, are not compared |
| A level's standard value | a `Profile` key holds every level as one comma list (`Name=Iron Forged Swords,Steel Forged Swords,Mithril Forged Swords`); an element in quotes keeps its commas (`Ubertip`). `appendIndex` 1 (`greq`, `grqc`) is a key per level instead: `Requires`, `Requires1`, `Requires2`. A list shorter than the levels gives its last element. **TODO:** that last-element rule is the game's (`G_StringForLevel`); World Editor's is not compared |
| One value | `gglb`/`gglm`, `glmb`/`glmm`, `gtib`/`gtim` (base and increment a level), `glvl`, `gcls`, `grac`, `ginh`, `glob`, the effects, and `gbpx`/`gbpy`, `Buttonpos`'s two elements by `index` |
| Effects | `gef1` to `gef4` (`effectType` `EffectID`, `effectIndex` 1 to 4) pick an effect of the type `upgradeEffect`; `gbaN`, `gmoN`, `gcoN` (`Base`, `Mod`, `Code`) are its values. Their `displayName` is "Effect N - %s", filled with the name `Units\UpgradeEffectMetaData.slk` gives that effect's value (`effectID`, `dataType`, `displayName` a `WESTRING_EEVAL_*` key), whose `minVal` and `maxVal` also limit it. A value the chosen effect has no row for is not shown: none at all while the effect is none. **TODO:** whether World Editor hides or greys them is not compared |
| None | a field with `canBeEmpty` and a type with choices offers `WESTRING_NONE` first in its drop-down and shows it for an empty value or the tables' `_` |

- **The list follows the chosen row.** Up and Down scroll the field list so that the chosen row shows
  (`Ed_ObjReveal`); an upgrade of ten levels has 96 rows.
- **`war3map.w3q`** as the 18 maps of a 1.29.2 install that have one hold it (17 at version 2, 1 at version 1; 8,201
  modifications): always the extended layout (a level and a data-pointer word in each modification, in version 1
  too); a leveled field's modification has its level, 1 on, any other level 0; the data pointer is always 0; an
  effect and a class are strings (the empty string for none), `gbaN` and `gmoN` unreals, `grqc` a string, the costs
  and `glvl` integers. The word that ends a modification is 0 or the object's id; the codec keeps what it read. The
  editor writes these values, so a new custom upgrade's name is `gnam` at level 1.
- **The game** plays what the tab writes (`games/warcraft-3/game/units/g_upgrade_map.c`):
  [map upgrades](../games/warcraft-3/research-and-upgrades.md#map-upgrades-war3mapw3q).

```bash
# A custom upgrade of ten levels on a copy of a map (never a map inside the install):
build/bin/maptool -objects copy.w3x -data War3.mpq -data War3x.mpq -data War3xLocal.mpq -new Rhse \
    -obj R000.glvl=10 -obj R000.gglb=100 -obj R000.gglm=50 -obj R000.gef1= -obj "R000.gnam:1=Wave Income" \
    -obj "R000.gnam:7=Wave Income VII" -save out.w3x
```

- **Checks.** `editor.upgrades_tab_shows_every_field_and_a_leveled_one_per_level` and
  `editor.upgrades_tab_makes_a_leveled_custom_upgrade_and_saves_it_as_world_editor_does` (`test_editor_upgrades.c`;
  `tools/oww.py test commands 'editor.upgrades*'`), in both editions. The fixture data has an upgrade of three
  levels with a quoted `Ubertip`, a `Tip` one value short and `Requires1`/`Requires2`, one of one level with an
  effect that has a code, one marked version 1, races and limits of its own, and The Frozen Throne's pathing map a
  `war3map.w3q` with leveled and unleveled modifications. The first walks the tree by mouse and compares labels and
  values, the hidden effect values and the map's own upgrades. The second makes a custom upgrade from the window's
  Edit menu, walks the list with Down to Levels and sets 10 (the list grows from 40 rows to 96), sets the gold
  increment, walks to the seventh level's name and names it, with Undo and Redo after each; sets Effect 1 to none;
  every edit undone, a save is the map as read; redone, the saved `war3map.w3q` holds exactly the five
  modifications with their levels. `wc3_mapcodec.*` and `maptool -roundtrip` read and write the fixture file byte
  for byte; the 18 retail files do the same (`maptool -roundtrip` on copies, 2026-12-06), and `maptool -objects`
  finds all 8,201 modifications of their 80 changed standard and 191 custom upgrades on a field of the metadata, in
  its type, at its level. `wc3_upgrade_map.*` (`make test-wc3-engine`) and
  `process_map_launch.objects_map_plays_its_custom_units` cover the game.
- **Not yet.** The Tech Tree fields as unit lists with names (a requirement shows as its ids); an icon preview.
