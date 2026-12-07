# The Doodad palette's first category and its tileset list

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

The [Doodad palette](placement.md) used to open on the first row of `[DoodadCategories]`, Props, and listed the
objects of the open map's tileset only. This page is the two rows above its object list.

![A copy of Twisted Meadows, a Lordaeron Summer map, with the Doodad palette open: the first drop-down shows Ashenvale, the second Trees/Destructibles, and the list starts with Ashenvale's canopy tree and tree wall](../images/editor-doodad-tileset.jpg)

The picture is a hidden-window run on a copy of `(4)TwistedMeadows.w3x`: D for the Doodad palette, then Ashenvale
picked in the tileset drop-down.

- **The category shown first** is the one `UI\WorldEditData.txt` names in `[WorldEditMisc]`
  `DefaultDoodadCategory` by its letter: retail's `D`, Trees/Destructibles, the first row of
  `[DestructibleCategories]`. It is set when World Editor's data loads (`Ed_DoodadDefault`, called where
  `ed_we.c` reads the categories); a category chosen afterwards stays while the editor runs, over opening
  another map. A missing key, a value that is no single letter and a letter no category has are logged and leave
  the first category.
- **The tileset drop-down** stands over the category's and holds the rows of `[TileSets]` in file order under
  their names, the open map's tileset chosen. Another row lists that tileset's objects (`Ed_DoodadList`: the
  rows whose `tilesets` name its letter or are `*`, of the map's edition as before) and puts the chosen object
  down; the category stays. Opening a map and Modify Tileset list the map's own tileset again.
- **The map's tileset does not change.** A doodad of another tileset is placed as any other
  ([placement](placement.md)): `war3map.doo` takes its id, the water it floats on is the map's own. Retail maps
  hold such doodads (`FrozenThrone\(4)LostTemple.w3x`, tileset I, holds 4,317 its own palette would not offer).
- **A script's `ed_choose`** ([choosing by id](choose-by-id.md)) still chooses from the listed tileset's objects
  only.

## What is and is not World Editor's

- `DefaultDoodadCategory` and `[TileSets]` are World Editor 1.29.2's data. That its palette has a tileset list
  over the category is from memory of World Editor, not measured: the palette is a dialog resource of its
  executable and not in its data, so the row's place, its order and whether it marks the map's own tileset are
  not compared.
- TODO: a letter both `[DoodadCategories]` and `[DestructibleCategories]` use is taken as the doodads'. Retail's
  `D` is in the destructables' section only, so World Editor's choice between the two cannot be told from its data.
- TODO: a map whose tileset `[TileSets]` lacks shows no name in the drop-down until a row is picked.

## Tests

`games/warcraft-3/tests/test_editor_doodadset.c`, in both editions. The fixture's `DefaultDoodadCategory` is `K`
in Reign of Chaos (the second category) and `T` in The Frozen Throne (the third), neither retail's `D`, and its
`XRoc` is of the tilesets A and N.

- `editor.doodad_palette_opens_on_the_default_category_and_lists_another_tileset`: by mouse, the Layer menu brings
  the palette on the default category with Lordaeron Summer named over it; the drop-down's Northrend lists
  `XRoc`, `XNon` and `XBrg` (and `XTft` in The Frozen Throne) with the category kept; `XRoc` is placed and the
  map's tileset stays L; the map opened again lists its own tileset.
- `editor.doodad_default_category_missing_or_unknown_is_logged`: no key, the letter `D` no fixture category
  has and the value `TK` leave the first category and are logged; `T` is taken without a line.
