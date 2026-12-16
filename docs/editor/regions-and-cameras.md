# Regions and cameras

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

The Layer menu's Regions (`WESTRING_MENU_REGIONS`, R) and Cameras (`WESTRING_MENU_CAMERAS`, C) show World Editor's
Region palette (`WESTRING_PALETTE_REGIONS`) and Camera palette (`WESTRING_PALETTE_CAMERAS`) in the terrain palette's
place. Each lists the map's regions or cameras by name. Every change is one undoable edit on `war3map.w3r` or
`war3map.w3c`, named by the Edit menu after World Editor (`WESTRING_UNDO_ADD_REGION`, `_DELETE_`, `_MODIFY_`, and
the same for cameras).

![The Region palette and RegionPropsDialog over Azeroth Grand Prix in a German install: StartPoint3 selected in white among the start regions in their colour, its dialog with the edges, Edit Color and the colour, weather and ambient sound, OK and Cancel; the palette's Add button and the map's regions by name at the right](../images/editor-m3-regions.jpg)

The picture is a hidden-window run on `FrozenThrone\Scenario\(8)AzerothGrandPrix.w3x` at 1920 by 1080 (shown at 1280), with a local
patch (not committed) that opens the palette and the dialog on region 21 at frame 30. GameEndCamera's line is the
cyan one at the top.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_regions.c`, `w3_regions.h` | What World Editor 1.29.2 gives a new region and camera, measured on the retail maps (below): the 32-unit grid (`W3_RegionSnap`, `W3_RegionRect`), a new region (`W3_NewRegion`) and camera (`W3_NewCamera`), names "word NNN" (`W3_NameNumber`), the rules a map's keep (`W3_RegionCheck`, `W3_CameraCheck`), and the [field of view](../games/warcraft-3/environmental-fog.md#measured-in-1292) the game's `api_camera.h` shares (`W3_CameraVerticalFov`, `W3_CameraAuthoredFov`) |
| `games/warcraft-3/editor/ed_region.c`, `ed_region.h` | The Region palette, the mouse on the map while it is shown (`Ed_ObjectEvent`, `Ed_ObjectEnd`), `RegionPropsDialog`, `ColorDialog`; the lists, their context menu and the rename dialog both palettes share (`Ed_ObjectList`); the strings, parts and numbers both read (`Ed_LoadRegions`: DDX tables over `WorldEditStrings.txt` and `WorldEditLayout.txt`) |
| `games/warcraft-3/editor/ed_camera.c` | The Camera palette (Create Camera, View Selected Camera, Set Camera to Current View), a camera's target dragged, the cameras' lines, `CameraPropsDialog` with its preview |
| `ed_doc.c` | `Ed_Modify` (`CMD_MODIFY`): a record of the list replaced, self-inverse, as one edit (the properties dialogs use it too); `ed_places` gains the two files |
| `ed_view.c` | `Ed_ViewCamera`, `Ed_SetView`: a camera from the view and back; the selected region white; the cameras' markers; `Ed_PickMarker` by layer |
| `ed_ground.c` | Clips ground rectangles to the camera frustum before projecting them for drawing. Picking uses the original four corners. |
| `ed_ui.c`, `ed_we.c` | The Layer menu's two items, the palettes as a table (`ed_palettes`), the undo names; `[RegionBrushes]` and `RegionIcon` read with the other palettes |
| `games/warcraft-3/common/w3_mapfiles.c` | `W3_ReleaseRecord` for regions and cameras, as the history frees them |
| `tools/maptool_regions.inc` | `maptool -regions`, `-cameras`: a map's against the rules; `-add` adds one of each as the palettes do |

- **World Editor's data.** `[RegionBrushes]` (retail: `0=WESTRING_ADD,ReplaceableTextures\WorldEditUI\LocationBrush00`)
  makes the Region palette's one button; `[WorldEditArt]`'s `RegionIcon` is the dialog's icon. `WorldEditLayout.txt`'s
  `[RegionPropsDialog]` (retail 214 by 275), `[CameraPropsDialog]` (244 by 325: a row per value, `CamValRowStart`,
  `CamValRowHeight` 22 apart, the preview checkbox `SnapCheck_Pos` below them) and `[ColorDialog]` place every
  label, field and button; a field the layout gives only a width (`MinXEditWidth`, `CamValEdit_Size`, `ColorEditWidth`)
  takes `[StandardEditBox]`'s height. A key the layout lacks is logged and stays 0. The weather effects are
  `TerrainArt\Weather.slk`'s, named as Map Properties names them; the ambient sounds are the map's `war3map.w3s`.
- **Clipping.** Nuklear stores polygon coordinates in signed shorts. A corner just in front of the eye can
  project far enough to wrap across the window. `Ed_GroundPolygon` clips before the perspective divide, with
  a margin outside the window so clipped outlines stay offscreen. The name stays at the north-west corner.
  Pathing, placement, terrain selection and agent review share the same clipping.
- **Regions.** With Add chosen, a drag draws a region over the 32-unit grid cells it touched, at least one cell, and
  places it; Add stays chosen until it is clicked again or Escape. Without it, a press inside a region selects it and
  drags it by grid steps; a press within `ED_EDGE_GRAB` (5) pixels of the selected region's side resizes it by that
  side (or two at a corner), its edges kept on the grid and at least a step apart. Delete removes it. A double click
  inside a region on the map or on a list row, the Edit menu's Edit Properties (`WESTRING_MENU_EDITPROPS`) with one
  selected, or the context menu's Edit Region Properties (`WESTRING_REGION_CM_EDITPROPS`), opens
  `RegionPropsDialog`: the name, the four edges (a typed edge goes to the nearest grid line, left kept left of right),
  Edit Color (`ColorDialog`: red, green and blue fields over the colour), the weather checkbox with its effect and the
  ambient sound checkbox with its sound. OK is one edit, none when nothing changed; a name of spaces only or one
  another region has keeps the dialog up with World Editor's warning on the status bar.
- **The list's context menu**: Edit, View (`_CM_VIEW`: the view centred on the region, or turned to the camera),
  Rename (a name dialog with the same two warnings, `WESTRING_REGIONSPACES` and `WESTRING_REGIONEXISTS`) and Delete,
  for cameras their `WESTRING_CAMERA_CM_*` texts. It opens leftward when it would run off the window, as Windows does.
- **Cameras.** Create Camera makes a camera of the view: its target, rotation (90 minus the view's yaw), angle of
  attack (270 minus its pitch), distance, roll and authored field of view; far clipping the editor's 5000. A press
  on a camera's target marker selects it and drags its target. View Selected Camera turns the view to it; Set Camera
  to Current View gives it the view's values, its name and near clipping kept. A double click on a camera's marker or its list row, or Edit Properties with it
  selected, opens `CameraPropsDialog`, which edits the name and
  the nine values; with the preview checked the view is the camera the fields make. Each camera shows as a marker on
  its target and a line towards its eye.
- **A new one's name and values** (`W3_NewRegion`, `W3_NewCamera`). A region takes the index one past the highest the
  file holds, the name `WESTRING_REGION` and that index in three digits ("Region 006"; "Gebiet 006" in German), red
  128, green 128, blue 255 with end byte 255, no weather and no sound. A camera takes `WESTRING_CAMERA` and one past
  the highest number its word already has, from 001, near clipping 100, no roll and no z offset.
- **The game's script.** World Editor writes a `gg_rct_<name>` global for each region and a `gg_cam_<name>` for each
  camera into `war3map.j` when it saves, and so does the editor ([the generated script](map-script.md)): in a script
  of World Editor's form, the globals and the Regions and Cameras sections follow the map at every save. A script in
  another form is left as it is, and a region or camera added here has no global in it; the game plays such a map as
  it played it before (`process_map_launch.regions_map_plays_like_the_direct_launch`).
- **How close.** `maptool -regions` and `-cameras` over the 284 maps the 1.29.2 install plays: the 187 below its
  `Maps` folder, the 44 Reign of Chaos and 53 Frozen Throne campaign maps of `War3Local.mpq` and `War3x.mpq`
  (`War3xLocal.mpq`'s 53, which replace those of `War3x.mpq`, hold the same regions and cameras and are counted once).
  - 13,712 regions in 126 maps, and every one keeps every rule: edges on the 32-unit grid from world zero, at least
    32 wide and high, end byte 255, an index of its own, a weather effect `Weather.slk` lists or none, a sound the
    map's `war3map.w3s` holds or none. 108 are still named "Region NNN", all with NNN their index; 92 have World
    Editor's colour (the other 16, all of `(6)UpperKingdom.w3x`, are white); 20 are one cell.
  - 2,360 cameras in 107 maps, all with near clipping 100. 197 in 49 maps carry a z offset and 6 in 4 maps a roll,
    which the maker set in the dialog. 92 hold the game's default view (rotation 90, angle of attack 304, distance
    1650, field of view 70, far clipping 5000).
- **A double click on the map** (`Ed_RegionEvent`, `Ed_CameraEvent`) opens the dialog and starts no drag: the
  dialog is up when the button goes up, and `Ed_Event` hands a dialog's frames no map events, so a drag begun by
  that press would never end. `Ed_HasObjectProps` and `Ed_CmdObjectProps` (`ed_objprops.c`) take the two layers, so
  the Edit menu's item is no longer grey for a region or a camera. From memory of World Editor, not measured in
  1.29.2 (`editor.a_double_click_on_a_region_or_camera_opens_its_properties`, `test_editor_regionprops.c`).
- **TODO**, not settled by the maps or not in World Editor's data:
  - whether a drag takes the cells it touched or the nearest grid lines (the maps' edges are all on the grid);
  - whether new indices count on from the highest or from a counter of World Editor's own: 51 of the 126 maps leave
    indices unused;
  - whether new camera numbers count on from the highest, from the count, or fill the lowest free one: the 62
    cameras in 21 maps still named "Camera NNN" do not tell;
  - that a German World Editor names a new region "Gebiet 000" after `WESTRING_REGION`: the maps were all saved by an
    English one;
  - a typed edge off the grid; whether names compare ignoring case;
  - the palettes are World Editor's own dialog resources, not in its data, so their arrangement is not compared; nor
    are how near an edge grabs a region, the look of the camera markers, or the Layer menu's keys (R and C are the
    letters the strings underline);
  - `ColorDialog`'s menu of named colours, the lists' Sort by Name and the cameras' Duplicate are not made; whether
    World Editor's Edit Color opens this dialog or Windows' colour chooser is not compared;
  - a camera from the view has z offset 0 and far clipping 5000 whatever World Editor's view would give.

```bash
build/bin/maptool -regions "Maps/Scenario/(4)WarChasers.w3m" -data War3.mpq -v     # counts per rule, first break
build/bin/maptool -cameras "Maps/FrozenThrone/Scenario/(6)BlizzardTD.w3x" -v
build/bin/maptool -add Maps/Launch-direct.w3m -region -64,-64,64,64 -camera 0,0 -save Maps/Launch-regions.w3m
```

- **Checks.** `editor.new_regions_and_cameras_follow_world_editor`, `editor.regions_and_cameras_read_their_data_and_save`,
  `editor.draws_moves_and_resizes_regions_by_mouse`, `editor.region_properties_and_rename_by_mouse` and
  `editor.creates_moves_and_edits_cameras_by_mouse` in `make test-commands` (`test_editor_regions.c`, 393 assertions),
  each in both editions on the pathing maps, whose `war3map.w3r`, `war3map.w3c` and `war3map.w3s` hold two regions
  (one with a sound, one with weather), two cameras and a sound. The fixture data differs from retail and per
  edition: the strings end in `-R` or `-X`, `[RegionBrushes]` and `RegionIcon` name icons of their own, and the four
  layout sections' numbers are moved off retail's (by 3 more in The Frozen Throne, whose `CameraPropsDialog` is 30
  taller again to hold its rows). Covered by mouse and keyboard through the real event path: R and the Layer menu;
  a drag drawing a region on the grid with its name, index and colour; Escape; select, move by grid steps, resize by
  a side; the Edit menu's undo, Ctrl+Y, Delete; the context menu on a row; `RegionPropsDialog` with a new name, a
  weather effect, the sound unchecked and red from `ColorDialog` as one edit; the rename dialog refusing spaces;
  Create Camera, a camera's target dragged, View Selected Camera, Set Camera to Current View after a pan,
  `CameraPropsDialog` by double click with its rows `CamValRowHeight` apart, a new distance and the preview, OK, undo
  and Delete. After every undo the map saves byte-identical to the archive it was read from; with the edits it saves
  and reads back through the codecs. `process_map_launch.regions_map_plays_like_the_direct_launch`
  (`make test-wc3-map-launch`) plays `Maps\Launch-regions.w3m`, the direct launch map with a region and a camera
  added by `maptool -add`.
