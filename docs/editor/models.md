# Models in the viewport

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

The viewport draws every placement as its model, as World Editor 1.29.2 does: a doodad or destructable of
`war3map.doo` with its variation, facing and scale, a unit or item of `war3mapUnits.doo` at its table's scale in its
owner's or its own team colour and tint. The renderer is the game's (`re.LoadModel`, `re.SetEntityAnimFrame` in
the stand sequence, `re.RenderFrame` with the view's entities), so a placement looks as the game spawns it.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_models.c`, `w3_models.h` | The data-only half of the game's model rules, shared by the game (`g_spawn.c`, `g_monster.c`, `g_teamcolor.c`, `g_model.c`), the editor and `maptool`: the four tables' model columns (DDX schemas), a row's file for a variation (`W3_RowModel`, `W3_ObjectModel`, `W3_UnitModel`), a map's custom object (`W3_MapModelRow`), the selection radius (`W3_SelectionRadius`), a unit's colour (`W3_UnitColor`) and owner (`W3_SlotPlayer`) |
| `games/warcraft-3/editor/ed_models.c`, `ed_models.h` | Each placed type's model, loaded the first time the open map shows it and released when it closes; World Editor's own models (`[WorldEditArt]`); the frame's entities; picking by the models |
| `ed_view.c` | The entities before `re.RenderFrame`; a marker only for a placement without a model; picking tries the models first |
| `ed_doodad.c`, `ed_unit.c` | `Ed_Placing`, `Ed_UnitPlacing`: the chosen object where a click would place it, drawn as its model |
| `ed_path.c` | `Ed_ShadeRedraw`: the baked shadows to the renderer after each edit ([shadows](shadows.md)) |
| `games/warcraft-3/renderer/w3m/r_war3map.c` | `war3map.shd` through `re.UpdateMapFile` (`R_W3UpdateShadows`) |
| `tools/maptool_models.inc` | `maptool -models`: what a map's placements resolve to |

- **A placement's model.** Its row in `Doodads\Doodads.slk` or `Units\DestructableData.slk` (a doodad's id is looked
  up in both, as the game does), or `Units\UnitUI.slk` or `Units\ItemData.slk` for `war3mapUnits.doo`. A doodad's or
  destructable's model is `dir\file\file` or the whole path in `file`, followed by the variation when `numVar` is over
  1; a doodad whose variation file is missing takes the model without the number, as the game spawns it. A unit's or
  item's is `file` with `.mdx`; a unit's is its edition's own file where its row and the data have one
  ([model versions](../games/warcraft-3/unit-model-versions.md)). A map's own object data (`war3map.w3d`, `w3b`, `w3u`, `w3t`) is read for the model:
  a custom object takes its base id's row, and the first level's `dfil`, `bfil`, `umdl` or `ifil` replaces the file
  and `uver` the versions.
- **Scale, radius and colour.** A doodad or destructable at `war3map.doo`'s x scale; a unit at `UnitUI.slk`'s
  `modelScale`, an item at `ItemData.slk`'s `scale`. The selection circle, which the selected placement shows, is the
  game's: a unit's `scale` times 72 halved, an item's 72 halved whatever its `selSize`
  ([measured](../games/warcraft-3/widget-selection.md)), a destructable's `selcircsize` halved, else its `radius`,
  else 50 (`W3_SEL_DEFAULT`, also for a doodad). A destructable's `texFile` (`_`: none) replaces its
  model's replaceable texture. A unit's team colour is the placement's colour when its row has `customTeamColor`, else
  the row's `teamColor` when set, else its owner's; its owner is `war3mapUnits.doo`'s slot, a neutral one counted from
  `W3_NeutralSlot`'s 12 or 24 ([units and items](units-and-items.md)). `red`, `green` and `blue` tint it. Doodads are neutral passive's.
- **Trees and other destructables.** `DestructableData.slk` supplies `colorR`, `colorG` and `colorB` (255 for a missing
  channel). A placed destructable casts its own classic shadow from `ReplaceableTextures\Shadows\<shadow>.blp` if
  present. It moves with the placement. The [baked shadows](shadows.md) of cliffs and doodads stay in `war3map.shd`.
- **Daylight.** The editor has no running map script or game clock. `Ed_ViewLights` previews noon (phase 0.5) with
  the terrain and unit models that `W3_JassEnv` selects from `UI\WorldEditData.txt` for the map's tileset or TFT
  light environment override. A map without `war3map.w3i` uses the terrain's tileset. Changing the environment,
  undoing the change or closing the map releases the cached pair. The camera target guides the terrain's choice
  of [nearby lights](../architecture/environment-lighting.md#omni-lights) as the view pans.
- **Idle animation.** A building's first sequence can be construction. `R_WorldStand` recognises `stand`, `Stand 1`
  and other numbered variants, then a tagged idle such as `Stand Ready Attack`. A building with its own camera
  can also have a portrait backdrop that would cover the ground if the viewport played the portrait sequence.
- **World Editor's own models.** `UI\WorldEditData.txt` `[WorldEditArt]` names what World Editor shows where a
  placement has no model of its own: `StartLocation` for a start location (`sloc`), `RandomUnitModel` for a random
  unit (`uDNR`) or building (`bDNR`) at `[WorldEditMisc]` `RandomUnitScale` or `RandomBuildingScale`,
  `InvalidObject` for an id no table lists, `InvalidModel` for a row whose model does not load. Each is logged once for
  its type. Where even that model does not load, the placement's marker stands in, logged.
- **Once per type.** A type (layer, id, variation; a unit's variation is 0) resolves the first time a frame shows it,
  into `ED_MODEL_SLOTS` (2048) slots kept at most half full; the renderer's models are counted, so a type shared with
  the terrain's cliffs costs nothing more. Closing the map releases every one. A type past the half is a marker,
  logged once.
- **Picking.** Each entity's number is its placement's index plus one; a click asks the renderer which model is under
  it (`re.TraceEntity`), nearest the camera, then falls back to the markers. Dragging, deleting and the selected
  placement's circle (`RF_SELECTED`) work on models as on markers. Hidden layers draw no models.
- **Placing.** With an object of either palette chosen, its model stands where a click would place it, with the
  variation, facing, scale and owner the click would give it; it has no number, so picking passes it by.
- **How close.** `maptool -models` over the 187 maps below the install's `Maps` folder (`.w3m` with `War3.mpq`'s
  tables, `.w3x` with `War3x.mpq`'s over them):

  | Layer | Own model | Custom object's | Missing | Start locations | Random | No table row |
  |---|---:|---:|---:|---:|---:|---:|
  | `war3map.doo` | 739,377 | 5,060 | 0 | | | 0 |
  | `war3mapUnits.doo` | 27,871 | 792 | 274 | 1,065 | 514 | 0 |

  The 274 missing models are those a map's object data names and its archive lacks (`_V1.mdl`, a blank `.mdl`,
  `war3mapImported\EggBuilding1.mdl`); World Editor shows its `InvalidModel` there too. A map places at most 262 types;
  `(4)TwistedMeadows` places 88 (3,536 doodads, 155 units, 4 start locations).
- **Frame time.** Measured with a local timer around the editor's frame (not committed), a release build at the
  opening camera, 2560 by 1440 on an AMD Radeon RX 7900 XTX, the median of five runs of 600 frames, before and after
  the models: `(4)TwistedMeadows` (3,536 doodads, 159 units) 2.7 to 3.8 ms to build a frame and 3.8 to 5.8 ms with the
  buffer swap; a 256 by 256 map (`Troll And Elves VN V3.0.w3x`, 4,259 doodads of 11 types) 2.6 to 3.7 ms and 6.5 to
  6.3 ms. The editor paces its frames at about 16 ms, so neither shows. Single runs spread from 1.2 to 13 ms on either
  build, so a lone run tells little.
- **TODO**, not settled:
  - the object data's other fields (a custom doodad's scale, a custom unit's `usca`, `uclr`, `uclg`, `uclb`) are not
    applied; only the model is;
  - units' shadows (`UnitUI.slk` `unitShadow`) are not drawn;
  - the preview's look (World Editor may tint or fade it) is not compared; it is drawn as the placement would be;
  - a doodad's selection circle: `Doodads.slk` `selSize` against World Editor's is not compared, so it is 50;
  - a unit owned by a slot no player holds is shown in neutral passive's colour; the game does not spawn it;
  - a row naming `X1.mdl` where only `X1.mdx` exists loads through the renderer's retry (drop the extension and a
    trailing digit, then `.mdx`), which may pick the model without the number;
  - the variation check (`Ed_FileExists`) asks the game data, so a map's imported variation that the data lacks is
    found only through the map's archive when the editor's filesystem holds it;
  - every entity plays its stand sequence from the same time, so all of one type move in step.

```bash
build/bin/maptool -models "Maps/FrozenThrone/(4)TwistedMeadows.w3x" -data War3.mpq -data War3x.mpq -v
```

- **Lighting checks.** `test_editor_lighting.c` checks both editions' light models, camera target, missing textures,
  tints, environment edits, undo and model release. `test_renderer_world_light.inc` places a torch beside a tree in
  a world without day/night models. `test_mdx_ui_stand.inc` checks world idles and portrait selection separately.
- **Checks.** `editor.draws_placements_as_their_models`, `editor.previews_the_chosen_object_as_its_model`,
  `editor.redraws_the_shadows_after_each_edit`, `editor.model_rules_follow_the_game` and
  `editor.custom_objects_take_their_base_model` in `make test-commands` (`test_editor_models.c`), with
  `test_editor.c`'s stand-in renderer recording the models it loads and releases, the entities each frame hands it,
  their transforms, team colours and tints, and the `war3map.shd` buffers it receives, on the pathing maps in both
  editions. The fixture tables differ from retail and per edition: `UnitUI.slk` (`Hpal` at 1.25 with a custom colour
  and tint 255, 200, 150, 1.4 and team colour 7 in TFT; `hfoo` 0.9 and team colour 4, 1.05 and tint 120, 255, 255;
  `ngol` 0.75 and 0.85; `nfod` with no model in the data; `nmrl` with none at all), `ItemData.slk` (`iXpm` at 1.75
  with `selSize` 40), `DestructableData.slk` (`XBrg`'s
  `texFile` `Plank`, `PlankX`, its `selcircsize` 180, 220), `[WorldEditArt]` (`Objects\Test`'s models; The Frozen
  Throne's `InvalidObject` names one the data lacks, so the unlisted `Zzzz` is a marker there) and `[WorldEditMisc]`
  (`RandomUnitScale` 2.25 and 3.0, `RandomBuildingScale` 4.5 and 6.0); `tools/wc3fixturegen.py pathtex` generates the
  models. Covered: every placement's model, z, facing, scale, radius, team colour and tint, each type loaded once and
  released at close, a click selecting `Hpal` by its model, the preview drawn after the placements, unnumbered, and
  gone when nothing is chosen, the shadows sent after a doodad's move, its undo and redo and a height stroke (none
  after a unit's move), the shared rules (`W3_ObjectModel`, `W3_UnitModel`, `W3_UnitColor`, `W3_SlotPlayer`,
  `W3_SelectionRadius`), a custom unit's `umdl` over its base's row, and the item `iXpm`'s file, scale and radius.
  `renderer_terrain.map_editor_shadow_update_redraws_the_baked_shadows` (`make test-renderer-model`) checks the
  renderer rewrites its shadow texture from new cells and refuses a buffer of the wrong size.
