# Doodad Paint mode

Part of the [map editor](../editor.md) and of
[issue #550](https://github.com/saschb2b/open-work-work/issues/550) (melee maps). World Editor 1.29.2 places one
doodad per click, so a forest edge takes hundreds of clicks. [ed_scatter](ai-scatter.md) strews doodads for a script.
Paint Mode puts the same brush in the map maker's hand.

## What a map maker does

| Input | What it does |
|---|---|
| Doodad palette, **Paint Mode** (under Random Scale) | Turns the mode on or off. It starts off, so a click places one doodad as before |
| **Brush Size** (World Editor's `WESTRING_BRUSHSIZE`), 1 to 8 | The brush's radius in tiles; a circle on the ground under the pointer shows it while the mode is on and a doodad is chosen |
| **Density**, 1 to 8 | How many doodads each step of a stroke tries to place |
| Left press on the map | The first step: up to Density doodads of the chosen type, at random points inside the circle |
| Moving with the button held | Another step each time the pointer has moved half the radius from the last one, so the circles overlap |
| Letting go | The stroke becomes **one edit**, named World Editor's `WESTRING_UNDO_ADD_DOODAD`; one Undo takes it back whole |

- **Where a doodad goes.** The rules are `ed_scatter`'s (`ed_scatter.h`). A point is skipped on a cliff's edge, on
  the map's boundary, on water for an object that stands on the ground (on dry ground for one that floats, such as
  lily pads), and within 96 world units of another doodad (`ED_SCATTER_SPACING`). Each step tries up to 12 points per
  doodad (`ED_PAINT_TRIES`), then gives up on that doodad, so a full circle stops filling instead of piling up.
- **How a doodad is placed.** Each one is placed as a click would place it (`Ed_PlaceAt`): the palette's Random
  Variation and Random Scale options, a facing drawn from the row, and a creation number of its own. Points and draws
  come from the palette's generator (`edd.rng`).
- **A stroke that places nothing** (over a pond, in a full forest) makes no edit.
- **No single-placement preview while it is on.** The model, outline and placement ghost under the pointer
  (`Ed_Placing`) are hidden, as is the ghost's "Hold Shift" hint, which does not apply to a stroke; the circle takes
  their place.

## Design decisions

Retail has no such brush, so these were decided with the game-design skill (`interface/menus-and-screens.md`, respect
the player's time; `interface/guidance-and-feedback.md`, feedforward):

- **Off by default, in the palette.** Paint Mode is a switch next to the options it shares (variation, scale), not a
  new tool. A maker who never turns it on keeps World Editor's one-click placement.
- **The circle is the feedforward.** It shows where the next step can land before the button is pressed.
- **Steps by distance, not time.** A held, motionless button does not keep piling doodads, and the same drag strews
  the same way at any frame rate (the tests rely on this).

## Code and tests

- `games/warcraft-3/editor/ed_paint.c` (`ed_paint.h`): the options (`edpaint`), the palette rows, the stroke
  (`DRAG_PAINT`, `Ed_PaintEvent`, `Ed_PaintEnd`) and the circle. `Ed_Place` ends any drag under way, so a step sets
  the stroke's drag aside while it places.
- `ed_doodad.c`: the rows under the variation rows. The object list gives up the room the dock lacks (down to four
  lines) so the rows below it stay on screen.
- Texts: `OWWSTRING_DOODADPAINT` and `OWWSTRING_DOODADPAINT_DENSITY` in
  `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt`.
- `games/warcraft-3/tests/test_editor_paint.c` (`tools/oww.py test commands 'editor_paint*'`), on the pathing maps of
  both editions: a press and two moves (one too short to step), each post placed by the rules, one edit and one Undo,
  a stroke over the pond that makes no edit, and a plain click once the mode is off.
