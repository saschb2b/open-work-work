# Object Editor: raw data, Find and ed_state

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md);
the window itself is the [Object Editor](object-editor.md)'s page.

A map's script and an agent's script name objects and fields by their ids (`h001`, `unam`); the Object Editor shows
names. Three things close that gap: World Editor 1.29.2's raw data view, its Find, and the Object Editor's keys in
`ed_state`. A map's custom unit or item also shows as itself outside the window: the Unit palette names it and draws
its icon through the Object Editor's own lookup.

| Part | Where it comes from |
|---|---|
| View menu | `WESTRING_MENU_VIEW` with `WESTRING_MENU_OE_TOGGLERAWDATA` (`WESTRING_WECOMMAND_OE_TOGGLERAWDATA` reads "View - ..."), a check item |
| Edit menu | `WESTRING_MENU_OE_FIND`, `_FINDNEXT`, `_FINDPREV`, after Paste and before Modify Field, the order of `World Editor.exe`'s menu strings |
| Find dialog | `[FindDialog]` in `UI\WorldEditLayout.txt`: `Dlg_Size`, `TextLabel_Pos`/`_Size`, `TextEdit_Pos`/`_Size`, `CaseSensCheck_Pos` (no size in the data: the box runs to the text field's right edge); `WESTRING_FINDDLG_TITLE`, `_FIND`, `_CASESENS` |
| Key texts | `WESTRING_HOTKEY_MOD_CTRL`, `WESTRING_HOTKEY_MOD_SHIFT` before the key's letter |

- **Raw data** (View > Display Values As Raw Data, Ctrl+D). The tree and the new object dialog show a standard
  object as `hfoo (Footman)` and a custom one as `h001:hfoo (Guard)` (its id, its base's, its name); the field list
  shows a field as `unam (Text - Name)`, the id its modification has in the object file, and a value as the file or
  the tables hold it: a choice's data instead of its string, `0` or `1` for a bool, a `WESTRING_` key as the key (a
  `TRIGSTR_` reference still shows its `war3map.wts` text). The view holds for every tab until switched back.
  **TODO:** World Editor puts these texts together in its code; the forms are not compared with it running.
- **Find** (Edit > Find, Ctrl+Shift+F; Ctrl+F is the field list's filter). The dialog asks for a text and has the case box. OK or Enter chooses the first
  object of the tab, in the tree's order from its top, whose row holds the text, opens the nodes above it and scrolls
  the tree to it; with none the choice stays. The row is the text the tree shows, so in raw data an id finds its
  object (`h001`). Find Next (Ctrl+G) and Find Previous (Ctrl+Shift+G) go on from the chosen object and wrap around;
  they are grey until a text was searched. **TODO:** only ASCII letters lose their case.
- **The field list's filter** is the editor's own: 1.29.2's data has one `[FindDialog]` and one set of Find strings,
  all of them the object tree's. Ctrl+F and the filter are on [their own page](object-filter.md).
- **The keys.** World Editor's accelerators are in `World Editor.exe`, not in its data files. Its main window's menu,
  read from the running program with `GetMenuString`, gives the Module menu's: Terrain Editor F3, Trigger Editor F4,
  Sound Editor F5, Object Editor F6, Campaign Editor F7, AI Editor F8, Object Manager F11, Import Manager F12. So F3
  is taken and cannot be Find Next. The Object Editor's own menu was not read (the install's World Editor stops at
  its licence dialog, which is the owner's to accept), so **TODO:** Ctrl+D, Ctrl+F, Ctrl+Shift+F, Ctrl+G and
  Ctrl+Shift+G are this editor's choice, not compared.
- **`ed_state`.** While the window is open the line ends with the Object Editor's keys
  ([scripted control](scripted-control.md)): `oe=` the tab (`units`, `items`, `destructables`, `doodads`,
  `abilities`, `buffs`, `upgrades`), `oe_raw=` 0 or 1, `oe_object=` the chosen object's id or `none`, `oe_field=` the chosen field's id or
  `none`, `oe_level=` the field's level or variation when it has one, `oe_value="..."` the field's value as stored
  (a control character as a space). A script chooses by Find and reads what it chose instead of counting rows.
- **Custom objects in the Unit palette.** `Ed_UnitCustoms` runs after every object edit and map open. A custom unit
  or item gets its name through `Ed_ObjName` (`unam`, the suffix) and its icon through `Ed_ObjColumn(kind, object,
  "Art")`, the same chain the Object Editor's field list reads (the map's modification, the base's, the tables); a
  standard unit the map renames or re-icons shows the change too. **TODO:** a custom unit stays under its base's
  race, group and class; the new object dialog lists the bases (with ids in raw data) rather than showing palettes.

| File | What it does |
|---|---|
| `games/warcraft-3/editor/ed_object_find.c`, `ed_object_find.h` | The raw texts (`Ed_ObjRowText`, `Ed_ObjFieldText`, `Ed_ObjValueText`), Find and its dialog, `Ed_ObjState` |
| `games/warcraft-3/editor/ed_object.c` | `Ed_ObjColumn`: an object's value of a table column, for every place the editor shows a unit or an item |
| `games/warcraft-3/editor/ed_object_ui.c` | The Edit and View menus as tables of item, key and command; the tree scrolled to a found object (`Ed_ObjReveal`) |
| `games/warcraft-3/editor/ed_unit.c` | `Ed_UnitLook`: a palette button's name and icon from the map's object data |
| `games/warcraft-3/editor/ed_control.c` | `Ed_StateLine` appends `Ed_ObjState`; the line holds 2304 bytes |

- **Checks.** `test_editor_object_find.c` in `make test-commands`, each in both editions on the pathing maps, whose
  `war3map.w3u` gives the custom `h001` a name (`Wache-R`, `Wache-X`) and an icon (`uico`) no table has:
  `editor.object_editor_shows_raw_data_and_ed_state_names_object_and_field` (the View menu's item and Ctrl+D switch
  the tree and the fields to ids and back; `ed_state` names tab, object, field and value, and nothing with the window
  closed), `editor.object_editor_find_chooses_the_objects_whose_names_match` (Ctrl+Shift+F, the dialog from `[FindDialog]`,
  the first match, Find Next and Previous around the tab, the case box, an id found in raw data),
  `editor.unit_palette_shows_a_custom_unit_by_its_own_name_and_icon`.
