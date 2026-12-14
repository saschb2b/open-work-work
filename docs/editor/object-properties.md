# Object properties

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

World Editor's properties dialogs for a placed object: Unit Properties (`WESTRING_UNITPROPS`) for a unit, building,
hero, item or start location of `war3mapUnits.doo`, Doodad Properties (`WESTRING_DOODPROPS`) for a doodad or
destructable of `war3map.doo`. A double-click on a placed object, or Edit > Edit Properties
(`WESTRING_MENU_EDITPROPS`) with one selected, opens the one for the selection. **TODO:** World Editor's accelerator
for it is in its code, not its data; the menu item has no key.

![Unit Properties of a gold mine on Twisted Meadows in a German install: its icon and name, owner Neutral Passive, facing 270, hit points 100 of 150000, Normal acquisition, 10000 gold and no custom colour, with an Items Dropped page beside General](../images/editor-m3-objprops.jpg)

The picture is a hidden-window run on `(4)TwistedMeadows.w3x` with a local patch (not committed) that selects its
gold mine (`war3mapUnits.doo` record 3) and opens the dialog.

- **Its parts.** `UI\WorldEditLayout.txt`'s `[UnitPropertiesDialog]` and `[DoodadPropsDialog]` (the same in both
  editions): `Dlg_Size`, `Tabs_Pos`/`_Size`, `Pane_Pos`/`_Size`, and per area its controls' `_Pos` and `_Size`
  relative to the area and its height (`NameAreaH`, `OwnerAreaH`, `RotationAreaH`, `HPAreaH`, `ManaAreaH`,
  `LevelAreaH`, `AcqAreaH`, `ResourceAreaH`, `WaygateAreaH`, `ColorAreaH`, `InvSlotH`; the doodad's `NameAreaH`,
  `VariationAreaH`, `RotationAreaH`, `ScaleAreaH`, `HPAreaH`). The waygate menu's size key is spelled
  `WayGateRegionMenu_Size` in retail. A key the file lacks is logged (`ed_objprops_data.c`).
- **The name over the tabs.** `Tabs_Pos` (5, 50 in retail) leaves a band over the tabs that the name area
  (`NameAreaH` 36: the icon and the name) fills, on every page (`Ed_ObjBand`); the General page starts with the owner
  (a doodad's with the variation). Read so, retail's numbers agree with each other: `AttArea_Pos` (200, 25, "so that
  it can be positioned to the right side of the HP/Mana areas") puts Use Default Attributes beside the facing and
  strength, agility and intelligence beside hit points, mana and level, and a unit's areas fit `Pane_Size`. Drawn as
  the page's first area, the name left the band empty and the checkbox under the owner menu (issues
  [#1464](https://github.com/saschb2b/open-work-work/issues/1464), [#1465](https://github.com/saschb2b/open-work-work/issues/1465)).
  **TODO:** where in the band World Editor puts it is its code's; the editor puts it at `Pane_Pos`'s x, centred in
  the band.
- **Growing.** The General page shows the areas the object has, top to bottom; they can sum to more than
  `Pane_Size` (a hero's owner, facing, hit points, mana, level, acquisition and colour: 195 of 170 pixels), so the
  dialog, its tab frame and its buttons grow by the difference. **TODO:** World Editor's
  growing is its code's; not compared. Labels are at least their text wide, as in Map Properties, so a German
  `WESTRING_DP_SCALE` ("Skalierung (%)") runs under the X label that its 50-pixel `ScaleLabel_Size` leaves room for.
- **Its texts.** `UI\WorldEditStrings.txt`: the tabs `WESTRING_UPTAB_GENERAL`, `_INVENTORY`, `_DROPTABLE` and
  `WESTRING_DPTAB_*`; `WESTRING_OWNER`, `WESTRING_UPROPS_ROTATION`, `_HITPOINTS`, `_HPINFO` ("of %d"), `_MANA`,
  `_MPINFO`, `_LEVEL`, `_LEVELINFO`, `_DEFATTS`, `_STR`, `_AGI`, `_INT`, `_ACQUIRERADIUS`, `_AR_NORMAL`, `_AR_CAMP`,
  `WESTRING_GOLDAMOUNT`, `_WAYGATEACTIVE`, `_WAYGATEDEST`, `_NOREGIONS`, `_CUSTOMCOLOR`, `WESTRING_UNITCOLOR_00` to
  `_11`, `WESTRING_NONE`, `_DROPTABLE*`, `_INVENTORY`, `_INVSLOT`; `WESTRING_VARIATION`, `WESTRING_ROTATION`,
  `WESTRING_DP_SCALE`, `_X`, `_Y`, `_Z`, `WESTRING_DP_LIFE`, `WESTRING_DPROPS_HPINFO`. A `%d` is replaced by the
  number, not used as a format. The undo names are `WESTRING_UNDO_MODIFY_UNIT` and `_DOODAD`. **TODO:** the doodad
  dialog's rotation label is read as `WESTRING_ROTATION`; World Editor's choice is in its code.
- **Which areas.** Owner for all but items: the Unit palette's owners (the map's players, Neutral Hostile, Neutral
  Passive), and the record's own owner after them when it is none of theirs, under World Editor's name for it
  (`Ed_OwnerName`, [the Inspector](inspector.md#owner): the TFT fixture's gold mine at 15, in a map whose neutrals are
  24 to 27, shows `WESTRING_PLAYER_15`, the key of a string that fixture lacks; it showed "15"); a start location's
  owner is greyed. **TODO:** whether World Editor 1.29.2 lets a
  start location change player is not compared. Facing in whole degrees for all. Hit points (life percent of
  `UnitBalance.slk` `HP`), acquisition range (Normal `-1`, Camp `-2`) and custom colour for units, buildings and
  heroes. Mana (points of `manaN`) when `manaN` is not 0. Level "of `MaxHeroLevel`" (`Units\MiscGame.txt [Misc]`,
  retail 10) for a hero, and Use Default Attributes with strength, agility and intelligence (`STR`, `AGI`, `INT`) for a
  hero of a subversion 11 file. Gold when `UnitAbilities.slk`'s `abilList` has `Agld`, the waygate (active, and a
  region of the Regions layer, `war3map.w3r` as loaded or drawn) when it has `Awrp`. The Inventory page for a hero or
  `AInv`; Items Dropped for every unit, and for a destructable of a version 8 `war3map.doo`. Doodad Properties:
  variation (`numVar`, numbered from 1), facing, scale X, Y and Z in percent, and for a destructable life percent "of
  `HP`" (`DestructableData.slk`).
- **How a field is kept.** Each number shows the record as opened; only a field whose text was edited is written
  back, so a facing or scale the dialog would round keeps its stored float. `W3_SetUnitField` (`w3_units.c`, shared
  with `maptool -units -set`) writes a unit's fields in the forms the 1.29.2 maps keep: life 100% and mana equal to
  `manaN` as `-1` (the unit's own), else life at least 1 and mana at least 0; a facing taken modulo 360 and stored in
  radians; a level from 1 to `MaxHeroLevel`; gold at least 0. Attributes are written from the fields when Use Default
  Attributes is off, 0 when on. A doodad's life is 0 to 100, its scale the percentage over 100.
- **OK and Cancel.** The dialog edits a copy of the record (`W3_CopyRecord`, through the codec: encode the one record,
  decode it again). OK, or Enter in a field, compares the copy's bytes with the record's (`W3_SameRecord`): the same
  is no edit; else the copy replaces the record as one edit (`CMD_MODIFY`, `Ed_Modify`, which the Region and Camera palettes also use), its pathing and shadows
  rebuilt under the doodad as it was and as it is (`Ed_PathPlace`). Undo and redo swap the records. Cancel drops the
  copy. The press that opened the dialog is not taken as a click on it until its button is let go.
- **Not yet.** Its fields that retail maps hold but this dialog does not settle keep their values: the inventory's
  item chooser (World Editor's own dialog; the buttons are greyed), changed abilities and their levels (no Abilities page; `AbilLabel_*` is read by none), random units and
  items (`random`, `randGroup`, `randTable`). Items Dropped edits the record's own sets and opens the map's item
  tables ([creep drops](creep-drops.md)). Variation numbering,
  the bounds of each field and the dialog's growth are World Editor's code's and not compared.

The game creates a World Editor map's units through its script: `war3map.j`'s `CreateAllUnits` and the functions after
it, which World Editor writes from `war3mapUnits.doo` on save. `games/warcraft-3/game/core/g_spawn.c` skips every
`war3mapUnits.doo` placement with a model (`G_MapObjectCreatedByMapScript`) unless the cvar
`wc3_load_units_from_map_data` is 1. So a unit placed ([units and items](units-and-items.md)) or changed in a properties
dialog in a World Editor map plays in the game only once the editor generates those functions, a task of its own after
the Scenario script generator. A map whose script creates no units plays its placements with
`wc3_load_units_from_map_data 1`: `Maps/Launch-placed.w3m` (`tools/wc3fixturegen.py placed`: a footman of player 0
and a gold mine of Neutral Passive, 27, with 12500 gold, as World Editor places them) and `Maps/Launch-units.w3m`, the
same after `maptool -units -set 0:owner=1 -set 1:gold=7777 -save` at test-assets, spawn the footman for player 0 and 1
and the mine with 12500 and 7777 gold (`process_map_launch.placed_*`, `.units_*` in `make test-wc3-map-launch`).

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_objprops.c`, `ed_objprops.h` | The dialogs: the copy, the fields as shown and edited, the areas by kind, the pages, OK's edit and Cancel |
| `games/warcraft-3/editor/ed_objprops_data.c` | The parts, area heights and texts from World Editor's files (`Ed_LoadObjProps`), `MaxHeroLevel` |
| `ed_doc.c` | `Ed_Modify`: a record replaced as one edit (`CMD_MODIFY`), undo and redo swap it back |
| `ed_path.c` | `Ed_PathPlace`: a properties edit rebuilds under the doodad's old and new record |
| `ed_ui.c`, `ed_view.c` | Edit > Edit Properties; the double-click |
| `games/warcraft-3/common/w3_mapfiles.c` | `W3_CopyRecord`, `W3_SameRecord`: one record through its codec |
| `games/warcraft-3/common/w3_units.c` | `W3_SetUnitField`, `W3_UnitFieldByName`, `W3_UnitHas`; `HP`, `manaN`, `STR`, `AGI`, `INT` and `abilList` read |
| `tools/maptool.c` | `-units -set N:FIELD=VALUE -save` |

```bash
build/bin/maptool -units "Maps/(4)LostTemple.w3m" -data War3.mpq -set 3:gold=7777 -set 0:owner=1 -save out.w3m
```

- **Checks.** `editor.object_properties_data_follows_the_edition`, `editor.object_properties_gold_is_one_edit`,
  `editor.object_properties_owner_redraws_and_cancel_makes_no_edit`, `editor.object_properties_doodad_scale_and_life`,
  `editor.object_properties_hero_level_and_attributes` and `editor.unit_fields_are_written_as_world_editor_keeps_them`
  in `make test-commands` (`test_editor_objprops.c`), and
  `editor_objlayout.the_name_area_sits_over_the_tabs_and_the_attributes_beside_the_facing` (`test_editor_objlayout.c`:
  a hero's name over the tabs on its General and Inventory pages, its attributes' checkbox on the facing's row), on `Pathing.w3m` and `Pathing.w3x`. The fixture sections are
  retail's with every number moved by 2 (Reign of Chaos) or 4 (The Frozen Throne), the strings tagged `-R`/`-X`;
  `UnitBalance.slk` gives `HXhe` 611 hit points, 222 mana and attributes 21, 12, 17 (TFT 722, 333, 23, 14, 19),
  `DestructableData.slk` `XBar` 55 hit points (TFT 65), `MiscGame.txt` `MaxHeroLevel` 12 (TFT 14), and `hXca` has
  `Awrp,AInv`. Covered by mouse and keyboard in both editions: a click then a double-click on the gold mine opening its
  dialog with owner and gold; 7777 typed and Enter, one edit named Modify Units; undo by the Edit menu restoring the
  map byte for byte on save, redo bringing it back; Edit > Edit Properties on the footman, its owner menu giving it to
  player 2 and the viewport drawing it in that colour, undo giving it back; Cancel dropping a typed facing and an
  unchanged OK making no edit; Doodad Properties of `XBar` with "of 55 Life", life 40% and scale X 150% one edit named
  Modify Doodads (a destructable that is no bridge stamps no pathing) and its undo; `XTst`'s facing changed with its
  16 cells rebuilt and undone; a hero from the palette with its hit points, mana, "of 12 Levels" or "of 14 Levels", a
  typed level 20 kept to `MaxHeroLevel`, in TFT its attributes written, and still keeping every rule but the level
  (`W3_UnitCheck`); `W3_SetUnitField`'s forms and names.
