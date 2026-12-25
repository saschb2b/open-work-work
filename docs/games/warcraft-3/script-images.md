# Images And Ubersplats A Script Makes

What 1.29.2 draws for `CreateImage` and `CreateUbersplat`, and [how ours draws it](#in-open-work-work)
([#3164](https://github.com/saschb2b/open-work-work/issues/3164)). The ubersplats a model leaves are in
[MDX event objects](mdx-event-objects.md#splats-in-1292), those of buildings in
[building ground textures](building-ground-textures.md).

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

## In Open Work Work

- The game keeps the pictures in `level.script_images` in the order they were made (`world/g_ground_images.c`). A handle
  names its picture by an id, so one whose handles are gone stays, and a [save](save-load.md) has both.
- The game decides who sees a picture, where it lies and when an ubersplat is over. At the end of each frame it tells the
  machines of those who see one what came, changed or went: `svc_ground_image`, 33 bytes, 9 for one that went. The other
  machines hear nothing ([fog leaks](../../architecture/fog-leaks.md#filtered)).
- A value that a script sets for one player alone ([local players](jass-local-player.md)) splits a picture into parts
  with the same id. `ShowImage` and `SetImageRenderAlways` split nothing, as each player has a bit for them.
- The client keeps what it was told (`client/cl_ground_images.c`). A picture that a script moves glides with the units of
  the same snapshot.
- Each layer is a pass of its own: type 4 with the ground under buildings (`r_ubersplat.c`), types 2 and 3 behind the
  shadows of units and type 1 behind the water (`renderer/r_ground_images.c`). What lies on the surface is in
  `w3m/r_war3map_surface.c`.

All stages of `input-images.j` look the same in both games but for two differences:

- Where 1.29.2 goes by age, a type 4 image and an ubersplat lie over the ground of every building here, and a type 1
  image under every selection ring (stage s13).
- 1.29.2 shades a type 4 image on a slope as the ground there. Ours lights it as level ground (stage s5).

Tests: `wc3_script_images.*`, `client_ground_images.*`, `renderer_ground_images.*` and
`renderer_terrain.picture_on_the_surface_covers_water_and_shore`.
