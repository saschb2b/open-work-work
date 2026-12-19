# Images And Ubersplats A Script Makes

What 1.29.2 draws for `CreateImage` and `CreateUbersplat` ([#3164](https://github.com/saschb2b/open-work-work/issues/3164)).

**Open Work Work draws neither yet.** `games/warcraft-3/game/api/api_misc.h` keeps their values in handles that nothing
sends. Showing them needs a new network message. The proposed message and its cost are in the issue and wait for the
project owner. The ubersplats a model leaves are in [MDX event objects](mdx-event-objects.md#splats-in-1292).

## Reproduce

`tools/parity/probes/script-images.py DIR` makes the map, `input-images.j` is the scene and `input-images.txt` its
script. The stages s1 to s13 are listed at the top of the scene. The art shows which way up it lies.

## What makes one appear

- Only `SetImageRenderAlways(true)` does. `SetImageRender` does nothing, neither with true nor with false.
- A new image counts as shown. `ShowImage(true)` is not needed and `ShowImage(false)` hides it.
- `SetUbersplatRenderAlways`, `SetUbersplatRender` and `ShowUbersplat` do the same for an ubersplat.

## Place and size

- The position less the origin is the lower left corner. Width and height are world units, size Z does nothing. The top
  of the picture is north.
- An image follows the ground. The Z of its position does nothing.
- `SetImageConstantHeight(true, h)` makes it flat at the world height `h`. The ground hides what lies below it.

## Types

Types 0, 5 and 6 draw nothing. The others, from bottom to top:

| Type | Over | Under | Fog of war and light |
|---|---|---|---|
| 4 | The ground. By age among type 4 and ubersplats | Unit shadows | As the ground: white is 245 in sight, 92 in fog, 24 where nobody has been |
| 2 | Unit shadows | Type 3, selection rings, water | None: full colour, also in the black mask |
| 3 | Type 2 | Selection rings, water | None |
| 1 | Water. By age among type 1 and selection rings | Units | None |

`SetImageType` moves an image to the other layer at once. `SetImageColor` multiplies the picture, and its alpha blends.

## Water

- As made, an image lies on the bed. Type 1 is drawn after the water, so the water does not tint it there either.
- `SetImageAboveWater(true, false)` lays it on the surface. The water still tints types 2 to 4.
- With `useWaterAlpha` it also fades with the water: full on dry land, faint in the shallows and stronger in the deep.

## The life of an ubersplat

Read off marks of every age in one picture (stage s10), with 2 s each of `BirthTime`, `PauseTime` and `Decay`. The row of
`UberSplatData.slk` gives picture, size and times. The colour is the one of `CreateUbersplat` for the whole life: the
row's colours and alphas do nothing, so one vanishes without a fade.

| | Gone after |
|---|---|
| As made | 6 s: birth, pause, decay |
| `noBirthTime` | 4 s |
| `forcePaused`, also with `noBirthTime` | never |
| `FinishUbersplat` at 1 s or at 3 s, also of a paused one | 2 s more: the decay starts at once |
| `ResetUbersplat` at 3 s | 7 s: the pause starts again |
