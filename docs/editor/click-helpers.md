# Click helpers

Part of the [map editor](../editor.md): the [models in the viewport](models.md).

Some placements cannot be clicked by their own model: a flock of birds circles high above its spot, a patch of
flowers is a few pixels, a circle of power is flat. World Editor 1.29.2 stands a small translucent box on each, its
click helper, and so does this editor. A click on the box selects the placement.

![Twisted Meadows: two translucent checkered boxes on the flower flocks beside the crates, the View menu open with Click Helpers ticked](../images/editor-click-helpers.jpg)

| What | Where it comes from |
|---|---|
| Which types get one | `useClickHelper` of `Doodads\Doodads.slk`, `Units\DestructableData.slk` and `Units\UnitUI.slk` (the Object Editor's `duch`, `buch`, `uuch`) |
| The model | `[WorldEditArt] ClickHelper` of `UI\WorldEditData.txt` (`Objects\InvalidObject\InvalidObject.mdl` in 1.29.2) |
| Its size | `[WorldEditMisc] ClickHelperScale` (0.4), whatever the placement's scale |
| Its colour | `[WorldEditColors] ClickHelperColor`, "A,R,G,B" (96,255,255,255: untinted, about a third opaque) |

- **1.29.2 flags 46 types**, the same in Reign of Chaos and The Frozen Throne: 24 doodads (`AObd` birds, `LOfl`
  flowers, `NWwh` the whale, `YOf*` fires and force fields, ...), 15 destructables (`DTsp`, `Dofw`, `YT*`, `OT*`) and
  7 units (`ncop`, `ncp2`, `ncp3` circles of power, `nmys`, `nnrs`, `nsbs`, `nzin`). Twisted Meadows places 17 of
  them (14 `AObd`, 2 `LOfl`, 1 `NWwh`).
- **Drawing and picking** (`Ed_ClickHelper`, called from `Ed_DrawModels`). The helper is one more entity after its
  placement's, on the same position and facing, with a number of its own that picks the same placement. It follows
  its layer's View switch with the placement. A placement with no model at all (a marker) gets none.
- **The model** loads when the open map first shows a helper and is released when the map closes.
- **A missing key** (`ClickHelper`, `ClickHelperScale`, `ClickHelperColor`) or a model that does not load is logged,
  and no helper is drawn.
- **View > Click Helpers** switches them all off and on; they show when the editor starts. **This switch is not World
  Editor's**, which always shows them and whose data has no text for it: the text is
  `OWWSTRING_MENU_CLICKHELPERS` of the editor's own `UI\OpenWorkWorkEditStrings.txt`, in English in every install. The
  switch is not kept between runs.
- **TODO:**
    - a map's object data (`war3map.w3d`, `w3b`, `w3u`) that changes `duch`, `buch` or `uuch` is not read: the
      table's value holds, as for the other fields `W3_MapModelRow` leaves to the row;
    - World Editor's helper was not compared by shot (the install's World Editor stops at its licence dialog), so its
      height above the ground and its facing are taken as the placement's;
    - the Doodad and Unit palettes' preview has no helper.

## Owner colours

A unit already stands in its owner's colour, or its own where its type or its placement names one
([models](models.md), `W3_UnitColor`); nothing was added for that here.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_clickhelp.c`, `ed_clickhelp.h` | The three keys, the helper's entity, the View menu's row |
| `games/warcraft-3/editor/ed_models.c` | `edModel_t.helper`, the call in `Ed_DrawModels`, the shared pick |
| `games/warcraft-3/common/w3_models.c` | `useClickHelper` in the three tables' schemas (`w3ModelRow_t.helper`) |
| `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt` | The switch's text |

- **Checks.** `editor.click_helpers_stand_on_the_types_that_ask_for_one` (`test_editor_clickhelp.c`,
  `make test-commands`), on the pathing map of each edition. The fixtures flag `XRoc` in Reign of Chaos and `XTft` in
  The Frozen Throne, with a model, a scale and a colour of their own per edition that no retail file has. Covered: a
  type without the flag gets no helper; a flagged one gets one more entity, the helper's model on its position at
  the helper's scale and colour; a click there picks the placement; the View menu's switch takes it away and brings
  it back. Destructables and units read the same column through the same code; the fixtures flag none of theirs.
