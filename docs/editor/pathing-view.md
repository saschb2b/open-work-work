# The pathing view

Part of the [map editor](../editor.md): the [shell](shell.md)'s View menu and viewport, over the cells
[pathing](pathing.md) builds.

View > Pathing - Ground (`WESTRING_MENU_PATHING`, the toolbar's P) tints `war3map.wpm`'s cells on the ground over
the whole map (`ed_pathview.c`). It used to visit only the cells within 5000 units of the camera's target
(`bj_CAMERA_DEFAULT_FARZ`), so on a melee map the far bases showed no pathing at all while the near ones did.

- **The tints**, first match wins: impassable (`WC3_PATH_UNWALKABLE`) red, unbuildable (`WC3_PATH_UNBUILDABLE`) blue,
  blight (`WC3_PATH_BLIGHTED`) purple. A cell with none of the three is not tinted.
- **The legend.** While the view is on, a chip in the viewport's top-left corner names it (`WESTRING_MENU_PATHING`)
  and each tint beside its swatch, in World Editor's own words: `WESTRING_IMPASSABLE`, `WESTRING_UNBUILDABLE` and
  `WESTRING_BLIGHT` (World Editor's pathing-type and blight strings). It sits top-left because the minimap takes the
  bottom-left corner when the left dock is closed.
- **How it stays cheap.** The map is walked in bands of rows from the south. Each band's step is the coarsest power of
  two (up to 64 cells) that keeps a cell at least 12 pixels wide where the band comes nearest the eye, so near bands
  draw every cell and far ones step over several, taking the tint of each step's first cell; neighbouring steps of
  one tint make one run. The eye is read off the view (the inverse view-projection's third column), so a map camera
  turned or tilted any way is measured the same. A band wholly behind the camera is skipped; a run that straddles
  the camera is halved until each half is in front or a cell wide. At most `ED_MAX_PATH_RUNS` runs are drawn a
  frame, then the frame is crowded and the log says to zoom in.

**TODO, not compared with World Editor 1.29.2:** its pathing view's colours are in its code, not its data, so the
tints here are the editor's own; World Editor's naval pathing view (`WESTRING_MENU_NAVALPATHING`) is not built.

Checks: `editor_pathview.the_pathing_view_covers_the_whole_map_with_a_legend` (`test_editor_pathview.c`), in each
edition on `Maps\Editor\Pathing.w3m` with every cell made impassable: near the map every band is drawn; from a
camera tilted 20 degrees under the horizon 6000 units south of it, past the old reach, it is drawn in fewer, coarser
bands; the legend shows the edition's fixture strings (`WESTRING_IMPASSABLE` and `WESTRING_UNBUILDABLE` in
`resources-src/EditorData/War3Local` and `War3xLocal`) only while the view is on.
