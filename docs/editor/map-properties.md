# Map Properties

Part of the [map editor](../editor.md), milestone M4: map properties and object data (begun).

The Scenario menu (`WESTRING_MENU_SCENARIO`, between Layer and Advanced) opens World Editor 1.29.2's Map Properties
dialog (`WESTRING_MAPPROPS`) on one of its pages: Map Description, Map Options, Map Size and Camera Bounds, Map Loading
Screen and Map Prologue Screen (`WESTRING_MENU_MAPDESCRIPTION` ... `WESTRING_MENU_PROLOGUE`). The dialog works on
copies of `war3map.w3i` and `war3map.wts`; Cancel drops them. OK writes the changed fields into the copies, sets the
flag `0x400` (map properties opened), and makes one undoable edit (`CMD_PROPS`) of both files' bytes before and after,
which the Edit menu names `WESTRING_MAPPROPS`. **TODO:** World Editor's strings have no undo name for it. When nothing
differs, OK makes no edit. Undo and redo decode those bytes into the document's structs in place.

| Part | Where it comes from |
|---|---|
| Geometry | `UI\WorldEditLayout.txt`: `[MapPropsDialog]` (`Dlg`, `Tabs`, `Reset`, `Pane`), `[MP_Description]`, `[MP_Options]` (`Checks_Pos`, `CheckH`, `ChecksTotalH`; the keys after them count from the bottom of the flag checkboxes), `[FogControls]` (from `FogBase_Pos`), `[MP_Size]` (`ImageSize`, `ArrowSize`, `ArrowSpace`, `Center_Pos`), `[MP_LoadScreen]`, `[MP_Prologue]`. A page's positions count from `Pane_Pos`. Values may carry `//` comments |
| Texts | `UI\WorldEditStrings.txt`: the tabs (`WESTRING_MAPTAB_*`) and their Reset buttons (`*_RESET`), every label and choice (`WESTRING_MAPFLAG_*`, `WESTRING_MAPOPTIONS_*`, `WESTRING_FOGSTYLE_*`, `WESTRING_GAMEDATASET_*`, `WESTRING_LOADSCREEN_*`, `WESTRING_PROLOGUE_*`, `WESTRING_MODIFYCAMERABOUNDS`, `WESTRING_CAMERABOUNDSADJUST_ADD`/`SUB`) |
| Choices | `UI\WorldEditData.txt`: `[LoadingScreens]` (98 rows `NN=expansion,WESTRING_KEY,sequence,model`; the rows after `//#LINENOBETA` have expansion 1), `[PrologueScreens]` (1 row), `[MapSizes]` (`SizeNN=area,WESTRING_MAPSIZE_*`, 9 rows), `[SoundEnvironment]` (each tileset letter's environment, all `Default`), `[TileSets]` (the light environments), `[WorldEditColors]` `MapSizeDlg_BorderOverlay` and `MapSizeDlg_CameraBounds` (A,R,G,B); `TerrainArt\Weather.slk` (`effectID`, `name`: 21 effects) and `UI\SoundInfo\EnvironmentSounds.slk` (`EnvironmentType`, `DisplayText`), the same in both editions |

The pages:

- **Description**: name, suggested players, description, author (fields), whether The Frozen Throne is required
  (`0x4000`), the map's save count and the editor version that saved it. **TODO:** World Editor's `ExpansionText`
  (why a map needs the expansion) comes from its code.
- **Options**: the five map flags in `WorldEditStrings.txt`'s order: hide the minimap in previews (`0x1`), masked
  areas partially visible (`0x10`), waves on cliff shores (`0x800`) and on rolling shores (`0x1000`), the item
  classification system (`0x8000`). From format 25: terrain fog (`0x2000`) with its style, Z start, Z end, density and
  colour; global weather (a `Weather.slk` effect, `0` none); a custom sound environment (an `EnvironmentType`, empty
  none); a custom light environment (a tileset letter, `0` none); the water tint (`0x10000`) and its colour; the game
  data set (`0` default, `1` custom, `2` melee; `-1` shows the default; the default is Melee for a
  [melee map](melee.md) and Custom for any other). Turning weather on takes the first effect,
  the sound environment `[SoundEnvironment]`'s for the map's tileset, the light environment the map's tileset.
  **TODO:** World Editor's first choices, its data set menu (which also has `*_V0` strings), and the colour buttons
  (Windows' colour dialog; greyed, the colours kept) are not compared.
- **Size and camera bounds**: the terrain scaled into `ImageSize`, the border overlay over the camera margins, the
  camera bounds' outline, and two arrows a side (out, in) that move a margin by one tile while Modify Camera Bounds is
  checked and the camera bounds stay in order; the size name (the first `[MapSizes]` row whose area holds the playable
  area), the playable and full sizes. **TODO:** the minimap under the image, where World Editor puts the margin labels
  (`BorderLabel_Size` only), how it counts the size name; Modify Map Bounds resizes the terrain and is greyed.
- **Loading screen**: the default screen (`background` -1, no model), a campaign screen (`background` is the
  `[LoadingScreens]` row; the game reads it so in both formats, `hud_loading.c`) or, from format 25, an imported model
  (`war3map.imp`'s `.mdx` and `.mdl` files, under `war3mapImported\` for flags 5 and 8); then title, subtitle and text.
  A format-18 map lists only the rows without the expansion. **TODO:** whether World Editor lists models only.
- **Prologue screen**: from format 25 the default or a `[PrologueScreens]` model; then title, subtitle and text.
  **TODO:** no 1.29.2 map has a campaign prologue screen.
- The Preferences page (`[MP_Prefs]`) keeps nothing in `war3map.w3i` and is left out (**TODO**). Reset is greyed
  (**TODO:** World Editor's per-page defaults are its code's).

A text field shows its `war3map.wts` entry when it holds a `TRIGSTR_` reference, with the file's CR LF as one line
break. OK writes a changed text into that entry in place; an empty field given text takes a new entry, numbered one
past the highest, as `TRIGSTR_%03u`, in the file's line ends. A reference the file lacks, or a text longer than the
field's 2,048 bytes, shows read-only and is logged. A map without a `war3map.wts` keeps its texts in `war3map.w3i`.

Read off the 187 maps of the 1.29.2 install (`maptool -props`):

- every map's playable area is its terrain's tiles less the four margins, and its camera bounds lie 512 inside the
  playable area's left and right edges and 256 inside its bottom and top, in the order lower left, upper right, upper
  left, lower right (`W3_CameraBounds`); 80 maps keep World Editor's default margins 6 6 4 8;
- 830 of the ten text fields are `TRIGSTR_` references, none literal, every one resolving; 824 have three digits;
- terrain fog `0x2000` (the 20 maps with it have fog fields off the defaults: 3000, 5000, 0.5 and black otherwise in
  95, 1000, 8000 and 0 in 20), The Frozen Throne required `0x4000` (all 142 of format 25) and the water tint `0x10000`
  (the 7 with tinted water); the item classification bit `0x8000` follows by elimination (**TODO**);
- the longest text is 426 bytes (Blizzard TD's loading screen text);
- 76 of the German install's maps start `war3map.wts` with UTF-8's byte order mark re-encoded through CP1252
  (`C3 AF C2 BB C2 BF`), the Polish ones through CP1250; the `STRING` line after it is an entry the maps refer to, so
  the codec takes either as a byte order mark (`w3_mapfiles.c`).

| File | What it does |
|---|---|
| `games/warcraft-3/common/w3_props.c`, `w3_props.h` | `W3_CameraBounds` and `W3_CameraFits` (the playable area and camera bounds from the margins), `W3_TrigStr`, `W3_TextOf`, `W3_SetText` (a text into its `war3map.wts` entry or a new one), `w3_prop_texts` (the ten text fields), the flags `common/mapinfo.h` does not name (`W3I_*`) |
| `games/warcraft-3/editor/ed_props.c`, `ed_props.h` | The dialog: its pages, the copies, OK's edit (`CMD_PROPS`, `Ed_PropsApply`, `Ed_PropsFree`) |
| `games/warcraft-3/editor/ed_props_data.c` | What World Editor's data gives it (`edp`): the parts with their origins, the strings, screens, sizes, weather, sound environments, colours |
| `ed_ui.c`, `ed_doc.c`, `ed_we.c` | The Scenario menu; the edit's undo and redo; the data read with the strings. `Ed_Grey` also greys checkboxes, radio buttons and drop-downs |
| `tools/maptool_props.inc` | `maptool -props`: the bounds against the margins and the texts' count; `-set FIELD=TEXT` and `-margins L,R,B,T` change them as the dialog does, `-save` writes the map |

```bash
build/bin/maptool -props "Maps/(4)LostTemple.w3m"   # bounds fit, texts: 4 references ...
build/bin/maptool -props Launch-direct.w3m -set "name=Launch props" -margins 3,5,2,4 -save Launch-props.w3m
```

- **TODO**, the editor's font: the layout's widths are for World Editor's MS Sans Serif. A label, checkbox or radio
  button at least fits its text; tabs wider together than `Tabs_Size` share it evenly, their texts cut.
- **TODO**, word wrap: Nuklear's edit box breaks lines only at the text's own line ends, so a long description or
  loading screen text runs on past the box's right edge, where World Editor's edit control wraps it.
- **Checks.** `editor.map_properties_data_follows_the_edition`, `editor.map_properties_edit_the_map_as_one_edit`,
  `editor.map_properties_cancel_and_unchanged_ok_make_no_edit`, `editor.map_properties_arrows_move_the_camera_bounds`
  and `editor.map_properties_texts_and_bounds_follow_world_editor` in `make test-commands` (`test_editor_props.c`).
  The fixture layouts move every number of the dialog's sections off retail's (by 2 in Reign of Chaos, 4 in The Frozen
  Throne, with heights, image and arrows of their own); strings carry `-R` and `-X`; `[LoadingScreens]`,
  `[MapSizes]` (20, 600, 999999), `[SoundEnvironment]`, the two colours, `Weather.slk` and `EnvironmentSounds.slk`
  have rows of their own. By mouse and keyboard in both editions on the pathing maps: the author's `TRIGSTR_002`
  edited in place, a flag, the default loading screen, a new entry 13 for the empty prologue title; OK as one edit,
  Undo back to a save identical to the map, Redo and a save holding it; Cancel and an unchanged OK make no edit; on
  `Launch-direct.w3m` the arrows grey until Modify Camera Bounds, then move the margins with the playable area, the
  size name and the camera bounds after them. `process_map_launch.props_map_plays_like_the_direct_launch` (`make
  test-wc3-map-launch`) plays `Launch-props.w3m`, made by `maptool -props -set -margins -save` at fixture time.
- **The script follows.** OK also rewrites the parts of `war3map.j` World Editor writes from `war3map.w3i` (the
  name, description, camera bounds, fog, weather and environment lines), in the same edit ([the map
  script](scenario.md#the-map-script)).
- **Not yet.** Resizing the map (Modify Map Bounds), the colour choosers, Reset, the Preferences page. The
  Scenario menu's other items are the [Scenario dialog](scenario.md); the Object Editor has [its own
  page](object-editor.md).
