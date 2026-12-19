# MDX material composition

`games/warcraft-3/renderer/mdx/r_mdx_geoset.c` owns MDX material submission.
A material draws in one pass, and its first layer decides which: opaque or alpha key in the solid pass, blended after
world water in the alpha pass. A model below full alpha draws wholly in the alpha pass.

The alpha pass of a view has one list for all its models (`r_mdx_scene.c`). Their blended materials, ribbons and
particles draw by priority plane, then [far to near](#the-world-view), as in 1.29.2. The filter mode never counts.
Only `RDF_UI_SPRITE` views (interface models without a camera of their own) still sort a plane by filter mode.

## HumanX03Secret portal (#643)

The TFT archive contains `Doodads/Cinematic/ShimmeringPortal/ShimmeringPortal.mdx`.
HumanX03Secret's portal is the custom `h000` unit at `(1.0, -1971.8)`.
The stock model has eight geosets, nine materials, twelve textures and no TXAN chunk.
These relevant geosets all have material priority zero:

| Geoset | Material | Filter | Texture |
|---|---|---|---|
| 3 | 3 | 2 / Blend | `Textures/ShockwaveWater1Black.blp` |
| 4 | 4 | 4 / AddAlpha | `Textures/GenericGlow5.blp` |
| 6 | 7 | 3 / Additive | `Textures/firering4.blp` |
| 7 | 8 | 2 / Blend | `Doodads/Cinematic/ShimmeringPortal/white32.blp` |

Geoset 7 has static alpha 1 and static RGB `(0.482353, 0.317647, 0.560784)`.
Its texture is an opaque white JPEG BLP1. This flat base is intentional artwork;
drawing it last covers the earlier textured additive planes and cylinder, producing
the reported purple disk. Missing texture animation is not the explanation.
The old comparator sorted priority then file order only. Filter 2 before
filters 3 and 4 restored the authored overlay composition without modifying assets,
colors, alpha or blend factors. In a world view that order now only decides between
geosets [as far as each other](#the-world-view).

## Filter modes and alpha

Measured in 1.29.2 with `tools/parity/probes/alpha-cuts.py` (#3162): particles, geoset layers and ribbons whose texture
is a ramp of alpha. The rule is the same for all three. `A` is the texture's alpha times the vertex's, the layer's, the
geoset's and, for a faded effect or unit, its own.

| Filter mode | Drawn where | Result |
|---|---|---|
| None | everywhere | the colour, whatever the layer's or geoset's alpha. At 0 the layer is left out |
| Transparent, a particle's AlphaKey | `A` is at least 192 of 255 | `colour * A + ground * (1 - A)`: what is kept is still blended |
| Blend | `A` is at least 4 of 255 | `colour * A + ground * (1 - A)` |
| Additive, AddAlpha | `A` is at least 4 of 255 | `ground + colour * A`, the two are one |
| Modulate | `A` is at least 4 of 255 | `ground * colour`, `A` only cuts |
| Modulate2x | `A` is at least 4 of 255 | `ground * colour * 2`, `A` only cuts |

A model that a script or a spell fades draws its None and Transparent layers as Blend, with the same cut at 4.

`R_AlphaCutoff` gives a mode's cut-off, `MDLX_SetLayerBlend` and `R_DrawParticleBatch` its blend. A layer's alpha goes
only into the alpha, in the single draw (`u_geosetColor.w`) and in the instanced one (the record's). With MSAA alpha key
turns into sample coverage instead and its kept texels are solid.

Ours cut alpha key at 128 and drew the rest solid, cut no other mode, added Additive layers without their alpha and faded
the colour of None and modulating layers. 33 of the 590 textures of stock Transparent layers have more than 5% of their
kept texels between 128 and 192, mostly grass, ropes, bones and vines, which looked thicker than they are.

Until #959 Blend and AddAlpha squared the layer alpha. `buildings\other\CircleOfPower\CircleOfPower.mdx` shows it:
geoset 3 is an AddAlpha layer on `Textures\AuraRune8.blp` (white rune lines, alpha following them) whose `KMTA` runs on
global sequence 2 (5000 ms), Bezier from 0.45 down to 0.13 and back. 1.29.2 shows the rune star plainly at every phase
(probe cop1, `ncop` and `ncp2` on qm1's dirt, 800x600, eight shots 0.7 s apart); ours added 0.13 squared of it and showed
a faint haze in six of eight shots. Pillow hands the bands of a JPEG BLP over inverted: subtract them from 255 before
blaming a texture.

Two more things came out of the ribbon column. A ribbon took the texture matrix of the layer drawn before it, so its
picture slid along it, and one of more than 48 live edges was cut short. The longest stock ones, the Naga birth's, have
120.

## Particle lighting (#1162)

The Shade's `BlizParticle01` is a shaded PRE2 emitter. Its first two colour segments are
neutral grey. In 1.29.2 the smoke changes from grey at noon to dark blue at midnight.
Freeze the clock with `SuspendTimeOfDay` and compare the two arguments of `SetDayNightModels`
separately. Keeping only the Lordaeron unit model preserves the blue on black ground.
Keeping only the terrain model gives black smoke on lit ground. The effect survives
without a group, with the Shade idle, and before encoding the capture as a GIF.

Classic lighting tints the three RGB keys at emission with the unit light. The cine filter
uses the corresponding terrain light. The particle alpha keys, unshaded emitters, UI views
and Enhanced's shader lighting stay independent. The long black flashes across the ground
were a separate ribbon camera problem (#1161).

To separate brightness from order (#1184), pair shaded and unshaded stationary Blend emitters
using `White_mask`, opaque alpha, constant grey keys of 0.25, 0.5 and 1, scale 46, life 1 s and
six births per second. Sample the centres above water with Lordaeron day/night models at midnight.
At 1024×768 the shaded RGBs were (21,37,55), (43,74,111), (87,149,223) in TFT 1.29.2 and
(22,37,56), (45,75,113), (87,149,224) in native JPEGs. Both unshaded rows read 63, 127 and 255.
This does not support darkening the shared lighting calculation for overlapping smoke.

The same comparison in an isolated portrait (#2034) gives a different result. Use four squares
at X and Z ±70, scale 48, camera at (0,−600,0) looking at the origin, FoV 0.95 radians.
At 1024×768 the unshaded squares span 26 pixels in retail and 29 here. Their centres read
grey 102 and 204 in both. The shaded pair at midnight reads (35,59,89) and (70,119,179) in
retail, while the native no-world view leaves them grey. The stock Wisp portrait's only
PRE2 has flags `0x19000` including Unshaded, so this lighting difference cannot account for
its cyan dust. Keep framing and overlapping layers separate from that measurement.

## Particle priority planes (#940)

A `PRE2` emitter's `PriorityPlane` is a signed draw order: lower draws first, behind. BloodElfBall names it with
`BlizParticleFireBack` (-10) and `BlizParticleFireFront` (100). In 1.29.2 an emitter of a negative plane draws before
its model's blended layers of plane 0. The Wisp (`units\nightelf\Wisp\Wisp.mdx`) shows why it matters:

| Emitter or layer | Filter | Plane | Stand |
|---|---|---|---|
| `BlizParticle01`, team glow (`ReplaceableId` 2), tail | Additive | 0 | the red star's rays |
| `BlizParticleBlack`, black `CloudSingleFlat`, tail, alpha 0/215/0 | Blend | -100 | a dark halo on the ground |
| three geoset layers (`star2_32`, `Shockwave10`, team glow) | Additive | 0 | the bright core |

Both emitters' `KP2V` tracks have no key inside `stand` (33 to 700), so both show there, as retail's picture confirms
(a dark halo round a bright core). Open Work Work drew every particle after every model, so the black cloud covered
the core layers. Now:

- `cparticle_t.priority` carries the emitter's plane; `R_AgeParticles` keeps the list ordered by it, stably.
- A view that draws particles opens its pass (`R_OpenParticlePass`, `renderer/r_main.c` and `renderer/r_view.c`).
- The draw list of the alpha pass calls `R_DrawParticlesUnder` before each of its entries. That draws the particles
  still left of a lower plane, or of this plane and as far or farther.
- `R_DrawParticles` draws the rest afterwards and closes the pass. The list ages once per view.

### Plane 0 under the blended layers

Issue #2218, fixed then by drawing all of plane 0 under every layer. The distance decides it now: in the file the glow's
pivot lies 45 under the ground, farther from the camera than the robe's middle. The stand lifts it past the robe, but
[the animation does not count](#the-animation-does-not-move-a-part-in-the-order).

The Banshee (`units\undead\Banshee\Banshee.mdx`, and the creep Ghost's `BansheeGhost.mdx`) glows from
`BlizParticle03Stand`: Additive, `Textures\Dust5A.blp`, plane 0, 30 a second for 0.7 s at speed 80 in every direction
(latitude 180), colours (0.61, 0.44, 0.87) to (0.33, 0.17, 0.73), alpha 185/255/0. Its robe is two Blend layers at
alpha 0.66, also plane 0. In 1.29.2 the robe covers the glow: a pink haze shows round the body and dimly through the
robe. Drawn after the robe, ours lit the whole body lavender to white.

Measured on `ghost-units.j` (#2177) frames at T 3 to 14, the mean change from the ground of the pixels within 18 px of
the unit's centre (the ring 30 to 50 px out stayed alike):

| Core, R G B | Banshee | Ghost |
|---|---|---|
| Ours, glow over the robe | -43, -1, +82 | +3, +39, +114 |
| Ours, glow under the robe | -90, -32, +25 | -55, -4, +67 |
| Retail 1.29.2 | -130, -54, +11 | -61, +18, +106 |

That Banshee was 1.29.2's [Medium model](../../retail-measurement.md#medium-models-in-runs-before-2026-12-19). At High
the robe covers the glow in the same way.

Two other readings were ruled out on the same frames. Segment colours are RGB: read as BGR, the Phoenix's fire
(1.0, 0.87, 0.0) would be cyan, and it is orange in both. Blend layers writing depth moved the cores only part of the way (Banshee -46, -11, +75; Ghost -21, +10, +86).
The emitter is the only one visible in Stand (`KP2V` hides `BlizParticle03Walk` and `BlizParticle02death`).

The pictures come from `tools/parity/probes/wisp-shot.j` (two Wisps and a Footman at night), packed onto a flat map
with `maptool -script FLAT.w3x ... -j wisp-shot.j -save wisp-shot.w3x`. Ours: `tools/oww.py shot Maps/wisp-shot.w3x
--home HOME` with the map in `HOME/warcraft-3/Maps`. Retail: `STEP_SHOTS=DIR STEP_READY=wisp-ready.txt STEP_COUNT=2
tools/oww.py retail wisp-shot.w3x --result wisp-done.txt --driver "python3 tools/parity/probes/step-shots-driver.py"`.

### Portraits and menu scenes draw a plane far to near

Issue #2034. The Wisp's portrait (`Units\NightElf\Wisp\Wisp_portrait.mdx`) has its dust (`BlizParticle03`, Blend), its
team glow (Additive, the eyes and the dot that orbits them) and two small layers on plane 0, and its face on plane 1.
With plane 0's particles under every layer, the glow lay on the dust: pale, with eyes in the team's colour.

`tools/parity/probes/portrait-layers.py` builds models of unshaded squares and still emitters on plane 0, seen by a
portrait camera at x 100. It reads the draw order back from the colour where they overlap. 1.29.2:

| Case | Drawn first to last |
|---|---|
| Blend layer, Blend or Additive particles 20 nearer | layer, particles |
| Blend layer, Blend or Additive particles 20 farther | particles, layer |
| Additive layer, Blend particles 20 nearer / 20 farther | layer, particles / particles, layer |
| Layer and particles as far | particles, layer |
| Two layers, one 1 or 40 nearer, any filter modes | the farther, the nearer |
| Two layers or two emitters as far, any filter modes | the second of the file, the first |
| Two layers of one material, any filter modes | in their order |

So the plane comes first, then the distance from the eye, and the filter mode never counts. What the distance is
taken to:

- A layer's is the middle of its geoset's own extents. The extents per sequence and the bone's pivot do not count.
- An emitter's is its pivot, for all its particles: spread 40 to either side of it, they stay on its side of a layer.
- It is the distance, not the depth. An emitter 5 nearer along the view but 60 aside draws under the layer.

`MDLX_CompareSceneEntries` orders the layers, and `MDLX_OrderEmitter` keeps `cparticle_t.pivot` of an emitter's living
particles at where its model has its pivot now. All 28 cases match except three layers as far as each other (second,
third, first in 1.29.2; third, second, first here).

Medians of four shots of `wisp-portrait.j` at 1024x768, inner area (282,653)–(364,718) and eye band
(306,669)–(352,686):

| | Red Wisp, R G B | Blue Wisp, R G B |
|---|---|---|
| Plane 0's particles under every layer | (85,153,165) / (144,205,200) | (33,164,193) / (60,222,230) |
| Far to near | (50,139,151) / (75,188,182) | (34,143,167) / (63,190,192) |
| Retail 1.29.2 | (50,131,145) / (74,179,178) | (29,131,163) / (56,175,194) |

**A faded portrait sorts its solid layers too** ([#2943](https://github.com/saschb2b/open-work-work/issues/2943)).
Below full alpha, or drawn additive, every layer takes its place by distance. 1.29.2
shows an invisible Shade's backdrop and smoke through its head. Here the solid layers were drawn first and hid both. `portrait-fade.j` has both cases, the Shade and a white square before a green wall: 125, 190, 125 in 1.29.2,
128, 193, 129 here.

```sh
python3 tools/parity/probes/portrait-frame.py build DIR
python3 tools/parity/probes/portrait-layers.py build ties DIR    # or modes, keys, layers
python3 tools/parity/probes/portrait-layers.py measure ties step-0[0-6].png
```

The map is the one of [portrait framing](unit-portraits.md#portrait-framing), with the textures `red` and `blue` too.

### The world view

Issue [#2942](https://github.com/saschb2b/open-work-work/issues/2942). `tools/parity/probes/world-layers.py` lays the
portrait's cases flat above black ground, seen from above, and adds places with two models, faded units, ribbons and
blended layers on a solid base. 1.29.2 has one order for the whole view:

- **All models share it.** One model's particles draw between two layers of another when their distances say so.
- The plane comes first, then far to near, and the filter mode never counts. Planes are signed: -1 draws before 0,
  however near it is. The distances are the portrait's: the middle of a geoset's own extents, an emitter's pivot.
- **Faded solid layers** take their place by distance too.
- **The first layer decides for its material.** A blended layer on a solid or alpha-key base draws with the base, in the
  solid pass, so every particle lies over it. 702 of the 3246 stock models have one, 525 of the 741 unit models: the
  team colour and gloss of most skins.
- **A ribbon** sorts by its emitter's distance on plane 0, also among other models. Its material's plane does not count.
- **Weather** (`SNhs`, `SNOW` in the script) draws over everything, a layer of plane 1 included.
- Parts exactly as far as each other (places 6, 12, 17, 19 and 28) change their order from run to run. There ours draws
  a model's Blend bases before its additive overlays, then keeps the file's order.

Open Work Work drew model after model in the order of the entities, with all particles of plane 0 and below under them
and the rest over them. 25 of the first 50 places differed. Now all 60 match except the ties.

How it works:

- `R_DrawAlphaSurfaces` walks the models. Each adds its layers, instanced draws and ribbons to the list in
  `r_mdx_scene.c`, with the shader state and the bones they need. `MDLX_SceneFlush` sorts the list and draws it.
- `R_PlaceParticles` tells the particles of an emitter where its pivot is in this view. `renderer/r_particles.c` groups
  them by emitter, uploads them once and draws them in runs between the list's entries. A particle whose emitter is
  gone keeps the pivot it had.
- Weather draws on the plane `WEATHER_PRIORITY`, above all others.

Not measured: where the trail of a model that is gone sorts. Ours takes the distance of the strip's middle.

```sh
python3 tools/parity/probes/world-layers.py build build/parity/world-layers.w3x
python3 tools/oww.py shot "Maps/world-layers.w3x" --home HOME --frame 900 --size 1024x768
python3 tools/parity/probes/world-layers.py measure SHOT
```

`world-overlap.j` shows the rule on Banshees, Shades, Wisps and Water Elementals, for a picture. A probe texture needs
all its smaller mip levels: 1.29.2 draws nothing of a minified one without them.

The cost, paired release builds at 1280x720 without a frame limit, medians of the least disturbed quarter:

| Scene | Frames a second before, after |
|---|---|
| Night Elf mission 7 | 532, 508 |
| 600 units | 733, 662 |
| Lost Temple | 1072, 970 |
| 2,000 units of Footman Frenzy | 239, 236 |
| 200 see-through units on the screen | 401, 392 |

That is 0.04 to 0.15 ms a frame, and in the last scene up to 0.4 ms.

#### The animation does not move a part in the order

`tools/parity/probes/world-pivots.py` puts red particles or a ribbon 50 nearer to 50 farther than a green square. Then
a track lifts one of them by -40 to 40: the emitter's node, the bone it hangs from, the square's bone or the ribbon's
node. In 1.29.2 none of the lifts counts. A part lies where its file and its model's matrix put it, in all 222 places
of the four maps that show both. So a part that the animation carries past another keeps its turn.

Ours took the emitter's posed pivot (`MDLX_OrderPivot` has the file's now), so a Banshee's glow covered her robe in
part of the stand.

```sh
python3 tools/parity/probes/world-pivots.py build own build/parity/world-pivots.w3x    # or parent, square, ribbon
python3 tools/parity/probes/world-pivots.py measure own SHOT
```

## Particle age order (#1184)

Within one priority plane 1.29.2 draws the newest particle on top. A probe model with five Blend `PRE2` patches, each
a white square that fades to black over a second (colour keys 1.0, 0.5, 0.0, mid 0.5) emitted at 2, 4, 8, 12 and 20
per second, shows it. At 2 per second the patch's brightness is a sawtooth with a 0.5 s period: the newest square
covers the older ones. From 4 per second up the age on top varies, and a square sometimes stays on top for 0.25 s or
more, so retail's order there is not strictly by age.

Open Work Work linked each spawn at the list's head and drew the list in order, so the oldest, most faded puff
covered the fresh ones. A Shade's Blend smoke trail read brighter than retail's at night. Now the list holds the
reverse of the draw order: the highest plane first and newest first within one. `R_DrawParticleRun` walks it
backwards, from the lowest plane up and oldest first.

| Smoke at night, blue mean | Patch 1 | Patch 2 | Patch 3 | One Shade, bluish pixels |
|---|---|---|---|---|
| Before | 81.9 | 93.8 | 140.0 | (34.9, 52.7, 78.9), 679 per frame |
| After | 64.7 | 54.6 | 93.0 | (33.1, 50.0, 71.1), 480 per frame |
| Retail 1.29.2 | 69.8 | 68.8 | 100.3 | (32.4, 50.0, 72.3), 351 per frame |

The patches are a second probe model of `Clouds8x8` smoke at 20 per second, with the Shade's smoke colours, at
midnight with time of day suspended. The Shade column is one Shade standing at midnight. It gives the mean of the
pixels within 140 units of the Shade whose blue exceeds red by 25, over the last 8 s. The remaining gap is retail
mixing ages at the higher rates.

### Retail's order follows storage, not age

A third probe measured the order frame by frame. It used five unshaded, unfogged Blend `PRE2` emitters, 192 apart,
each at a point with speed 0. Each emitter emits an opaque `White_mask` square of scale 40 whose colour falls from 1
to 0. At 1.29.2's 40 frames a second, the brightness at a patch's centre reads the top square's age. The capture is
800×600 with a top-down camera, from 10 s to 40 s.

| Rate | Newest on top, life 1.0 s | Longest hold, life 1.0 s | Newest on top, life 1.13 s | Longest hold, life 1.13 s |
|---|---|---|---|---|
| 2/s | 90% | 0.55 s | 89% | 0.60 s |
| 4/s | 65% | 0.25 s | 42% | 1.07 s |
| 8/s | 15% | 0.95 s | 37% | 0.78 s |
| 12/s | 56% | alternates each frame | 35% | 0.70 s |
| 20/s | 57% | alternates each frame | 33% | 0.40 s |

"Newest on top" is the share of frames whose top square is younger than one emission period. A hold is how long one
square stays on top.

- **A square can stay on top for its whole life.** At 8/s with a 1.0 s life, the top square fades from white to black
  while seven younger ones are drawn under it. The newest shows through for one frame at a time.
- **At 12/s and 20/s the top alternates frame by frame.** One frame shows the newest square; the next shows one
  particular old square, which fades frame after frame until it dies.
- **Changing only the lifespan from 1.0 to 1.13 s changes the pattern at each rate.** The order depends on when
  deaths fall relative to births, which a sort by age would not. Every square is at the same point, so a depth sort
  sees equal keys. An unstable sort of the previous frame's order could still give the frame-by-frame alternation.

Two simple models of a particle array drawn in index order don't fit. In the first, a new particle is appended and a
dead one's slot is filled by the last particle. That predicts the newest on top for 0.13 s and then an old square for
0.12 s at 4/s with a 1.13 s life. Retail shows the newest for nine frames, an old square for one frame just before the
next birth, and holds of over 1 s. In the second, a new particle takes the lowest free slot; that gives the holds but
not the runs of newest on top.

The container 1.29.2's emitter uses is not known. Reading it from `Game.dll` (a frida trace of the emitter's update,
as `tools/frida/` does for sound) is the next step. Until then the age mix at higher rates stays open.

## Tail texture direction (#1943)

A `PRE2` tail (`HeadOrTail` 1 or 2) is a quad from the particle back along `velocity * TailLength`. 1.29.2 runs the
texture's U along it: U0 at the particle (the head end), U1 at the tail's far end. V runs across the streak. Two
textures show it:

- `Forcewall.mdx` streaks with `Textures\ForceField.blp`: blue at U0, orange, white at U1, faded at both V edges. Its
  tail emitter (`BlizParticle01`, Additive, speed 40, `TailLength` 10) rises from a pivot 383 high, so each tail
  reaches down to the ground. Retail draws each streak white at the ground and blue, fading, at the top. Streaks
  stand apart, with soft sides.
- `ReplaceableTextures\Weather\rainTail.blp` (32x16) is a horizontal streak, brightest at low U, so a raindrop is
  brightest at its head.

Open Work Work ran U across the tail and V along it, so every Forcewall streak was blue on one side and white on the
other, the whole height. Fifty of them added up to one white sheet. `R_DrawParticleRun` now maps a tail's U along it
(test `mdx_ui.a_tail_maps_u_along_the_streak_from_its_head_and_v_across`). A head (a billboard), an XY quad and a
ribbon keep their mapping.

The probe is `tools/parity/probes/forcewall-streaks.j`: two `Forcewall.mdl` effects on flat ground, with a Footman
beside each, seen nearly side-on. In Footman heights, a streak is 4.8 tall in retail and 4.5 in ours. In Pudge Wars
1.25 the two `YOtf` walls (placed at z −128 in a river) drew taller here than in retail. The controlled #1943
replay isolated an origin difference by comparing [fixed and unfixed doodads at the same authored heights](doodad-animation.md#map-placement-height).
Some submerged streaks still reach farther down in retail even when the origins are matched. The placement
probe did not retest the original map.

## Flat particles

A `PRE2` head whose node has flag `0x100000` (XY quad) does not face the camera. 124 of the 3246 stock models have such
emitters: shore foam, Flame Strike's rings, Crushing Wave, the wakes of naga, Cloud of Fog. Measured for #2945:

- **The square lies flat on the world's ground plane**, not mirrored, with its texture's top edge toward where the
  particle flies, seen from above. It is turned particle by particle, so latitude fans the squares out, and a negative
  speed turns them round. Neither the node's roll nor its pitch tilts them.
- **A particle that goes nowhere across the ground has no square.** At speed 0, or straight up with latitude 0, 1.29.2
  draws nothing. One degree of latitude is enough to draw it at full size.
- **A tail ignores the flag** and stays the streak described above.
- **In model space** (flag `0x80000`) the same holds in the node's own plane: an upright node gives a flat square, a
  tipped one a tipped square.

Open Work Work spread the square along the node's own x and y axes. That is right only for an upright node. Emitters
tipped by 90 degrees to blow along the ground, such as the shore's and Flame Strike's, drew their squares on edge.
`mdx_xy_quad_axes` holds the rule now.

The probe is `tools/parity/probes/xy-quads.py`: 24 emitters whose texture is an arrow, each on a Footman. Film it from
no farther than 1500. With its OpenGL renderer 1.29.2 loses the flat squares, even 20 above the ground, from about
2000 away. The shore's foam over water stays, so this looks like that renderer's depth offset, and we do not copy it.
One difference is open: the tails that fly level at latitude 0 (cases 11, 12 and 16) show no streak there but do here.
Tests: `renderer_model.mdx_xy_quad_lies_flat_with_its_top_along_the_flight`,
`mdx_xy_quad_without_a_way_along_the_ground_is_not_drawn`, `mdx_xy_quad_in_model_space_lies_in_its_nodes_plane`.

## Line emitters

A `PRE2` node with flag `0x20000` (line emitter) throws its particles out in one plane only: the node's own y and z.
The angle from its z axis is even between minus and plus the latitude. Without the flag they fill a cone. 271 emitters
of 158 of the 3246 stock models have the flag, such as the spray round a Water Elemental's feet: its node is tipped by
90 degrees, so the spray runs out flat over the ground. Open Work Work read the flag and did not use it, so that spray
was a ball.

`tools/parity/probes/emitter-spread.py` shows it with 18 emitters of small dots, over rotation, latitude, area and the
flag. All 18 match now. The rule is `mdx_particle_direction` in `r_mdx_particles.c`, the test
`renderer_model.mdx_line_emitter_fans_out_in_its_nodes_plane`.

```sh
python3 tools/parity/probes/emitter-spread.py build build/parity/emitter-spread.w3x
python3 tools/parity/probes/emitter-spread.py measure SHOT...    # ten or so; a still shot has few dots
```

## World ribbon lifetime (#1161)

A ribbon gets its current timestamp when its owner draws in the alpha pass. Checking for missing
owners on entry to `R_RenderModel` caught live trails with the previous frame's stamp. The first
solid model then drew those copies with the preceding view's projection, which could be a HUD
camera. A Shade has two modulating ribbons. As 35 of them gathered on the flat map the extra
draws darkened the whole ground. Reading one pixel after each pass showed a steady ground and decal
value of 62 green dropping to 9 in the entity pass. Turning off shadows or instancing did not help.

`R_DrawAlphaSurfaces` now checks once after the last world model, including attached effects.
Portraits and UI cameras never run the check. A missing owner's edges pass to the fading trail
once and that draw binds the world view even when no model drew this frame.
`test_renderer_ribbon_views.inc` covers the first solid draw, an intervening camera, the frame
without an owner and the frames after expiry.

To repeat the capture, use [the crowd probe](unit-placement-cells.md#running-it) with only scene D.
Translate the start to (-2560,0), the destination and camera to (0,0) and keep the two-second
start delay. Compare every frame through idle. The mean grayscale over x=100..199 and y=150..299
in a fixed-step 800×600 run fell below 20 on 25 of 270 frames before and none after. The group
crosses that box, so also check x=600..699 at the same height. Its largest frame-to-frame change
fell from 39.61 to 0.04. A single Shade kept its trail without darkening the ground.

## Particle emission timing and UV flipbooks (#2799)

Multiple world instances of one MDX model (such as a grid of burning towers, `TorchHumanOmni`, or `brazierOmni`) share
one parsed `mdxModel_t` and therefore one `mdxParticleEmitter_t` / `mdxModelParticleEmitter_t` struct. Storing the
fractional spawn `accumulator` directly on the shared emitter pooled `N × rate × dt` across all `N` instances each
frame: whenever `N × rate × dt ≈ 1`, one instance phase-locked to `N×` emission while siblings starved and burst-jumped
across instances on small `dt` jitter.

- `MDLX_EmitterAccum` (`games/warcraft-3/renderer/mdx/r_mdx_particles.c`, shared by `r_mdx_prem.c`) keeps per-instance
  fractional emission accumulators in a 2048-slot table keyed by `(emitter, number, generation, instance_id)` with
  distinct `instance_id` values for attachment children and building-fire overlays, stale-entry expiry, and cleanup on
  `MDLX_Release`. `RDF_UI_SPRITE` keeps using the sprite's cloned emitter struct directly.
- `MDLX_InterpolatedFrame` interpolates looping MDX sequences forward across the sequence wrap (`[interval[0],
  interval[1])`) instead of linearly sweeping backwards through mid-sequence keys when `frame < oldframe`, keeping
  `Visibility` and `KP2*` / `PREM` keytracks steady across loop boundaries.
- `PRE2` emitters populate `cparticle_t`'s two-phase UV flipbook curves (`LifeSpanUVAnim` / `DecayUVAnim` on head
  quads and `TailUVAnim` / `TailDecayUVAnim` on tail quads, with repeat counts and forward/reverse cell ranges) in
  `FX_ParticleFrameIndex` (`renderer/r_particles.c`), apply fractional `Variation` speed jitter `speed * (1 ± varia)`,
  and scale `ParticleScaling` and `Gravity` by the emitter's world matrix scale.

Covered by `tests/test_renderer_tower_vfx_lights.inc`, `tests/test_renderer_prem.c`, and `tests/test_mdx_ui.c`.

## Light on scaled and bent bones

1.29.2 lights a shaded vertex with a normal it does not normalise (#3105). A vertex hangs on the bones of its matrix
group; their matrices are averaged to M. What happens to the normal n depends on how many matrix groups the mesh (geoset)
has:

| Mesh | Normal | A bone at half its size | A bone at four times its size |
|---|---|---|---|
| one matrix group | inverse transpose of M, times n | 2 × the sunlight | 1/4 |
| two or more | M times n | 1/2 | 4 × |

- Only the sunlight scales. The ambient part stays, and the sum ends at 1 as always.
- The scale counts along the normal: (1, 1, 4) quarters or quadruples the light of an upward normal, (4, 4, 1) leaves it.
- Parent bones count, and so does the length of the normal in the file.
- The model's own scale does not: `BlzSetSpecialEffectScale` with 0.5 and 4 left the colour as it was.
- Two bones turned by 60 degrees to both sides halve M: a mesh of several groups gets half the sunlight there, one of one
  group twice as much. So bent joints of units are darker than their limbs.
- Two bones of scales 1 and 4: 2.5 times the sunlight with several groups, 0.4 times with one.
- Billboarded bones (0x8) follow the same rule. Filter modes make no difference: shaded Additive layers are lit too.

5,382 of the 8,738 stock meshes have one group. The Restoration effect (`AIreTarget.mdx`) shows the difference: its stars
hang on 25 bones that grow to 33 times their size, so the night's blue light reaches full white and the stars keep the
pink of their texture. Ours normalised every normal and drew them blue.

`bone_normal` and `world_normal` in `sd_model` (`renderer/r_shader.c`) do this for single and instanced draws.
`u_manyGroups` says which rule a mesh takes (`MDLX_DrawLayer`, `MDLX_InstanceDraw`). Enhanced lighting normalises the
result for each pixel and keeps only its direction.

A mesh with a single group of several bones also moved with the first of them alone, because `mdx_pack_vertices` took it for
a mesh without bones. In the stock data that is the Goblin Tinker and the Mage Tower.

**More bones than a vertex has slots.** 1.29.2 moves a vertex by the mean of all bones of its group. Squares on 4, 5, 6, 7
and 8 bones, one of them three times as large, measured 1.50, 1.40, 1.33, 1.29 and 1.25 times their size (#3144). Our vertex
holds four (`MAX_SKIN_BONES`), and the rest were left out. 139 stock models have larger groups, with 2,169 of 977,800
vertices: Knight, Centaur, Mammoth, Ancient Protector, most troll portraits. Such a group now takes one palette place, the
mean of its nodes (`mdxPaletteEntry_t`, `MDLX_PaletteMatrix`), which picking uses too.

**More matrices than a draw holds.** A draw takes 128 (`BZ_BONE_PALETTE_MAX`). Every matrix past them was the first one's.
`MDX_SplitGeosets` cuts such a mesh into several in the file's order at load, each with its own palette, so no shader needs
more room. Stock ones: `Tranquility.mdx` (144), `NightElfCampaign3D.mdx` (213), `NightElf_Exp.mdx` (213 and 144) and
`Undead3D_Exp.mdx` (133). Tests: `tests/test_renderer_bone_groups.inc`. Scene: `tools/parity/probes/input-bone-limits.j` on
the map of `shadow-strength.py --plain`.

**Measured** at noon, midnight and 6 o'clock with squares of known colours on bones of known scales: every filter mode with
normals in five directions, eight scales with one to 25 groups, pairs of turned and scaled bones, scaled parents and effects.
All squares agree within 7 of 255 after the gamma of 1.29.2 (it shows 136 for 128). One cell of stage s8 (row 3, column 9)
stays unread: 1.29.2 draws a stray square over it.

```sh
python3 tools/parity/probes/layer-light.py build/layer-light     # writes layer-light.w3x
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-layer-light.j \
  tools/parity/probes/input-layer-light.txt --stock "$PWD/build/layer-light/layer-light.w3x" --size 1024x768 --side both
```

Tests: `renderer_shadow_pixels.bones_scale_the_light_on_a_model` (pixels of the real shader),
`mdx_geoset.the_shader_learns_whether_a_mesh_has_several_matrix_groups` and
`renderer_model.mdx_geoset_with_one_group_shares_its_vertices_between_the_groups_bones`.

## Verification

`renderer_shadow_pixels.layers_draw_the_alpha_their_mode_takes` and `particles_draw_*` draw every filter mode on a real
driver and compare with the values of 1.29.2. To see both games side by side:

```sh
python3 tools/parity/probes/alpha-cuts.py build build/cuts
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-alpha-cuts.j \
    tools/parity/probes/input-alpha-cuts.txt --stock "$PWD/build/cuts/alpha-cuts.w3x" --side both
```

`make test-mdx-geoset` runs the production material submission path with only GPU
calls captured. `mdx_geoset.portal_base_blends_before_additive_texture_at_same_priority`
failed before the fix and checks the portal filter sequence, priority precedence,
stable ties, mixed materials and solid/alpha ownership. The fixture is synthetic and
does not require installed archives. Run `make test` for the complete suite.

Asset inspection and bounded framebuffer verification require local retail data:

```sh
build/bin/mdxtool -mpq 'data/Warcraft III/Frozen Throne/War3x.mpq' \
  -model Doodads/Cinematic/ShimmeringPortal/ShimmeringPortal.mdx --info
build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +vid_hidden 1 \
  +set sv_cheats 1 +map Maps/FrozenThrone/Campaign/HumanX03Secret.w3x \
  +screenshot 100 +com_frame_limit 120
```

The first map frames show the authored introduction. After initialization, use
`cinematic stop` (the map's skip event), then `camera edge 0` and
`camera move 0 -1972`, and schedule a
screenshot with a bounded frame limit. Camera diagnostics accept integer coordinates;
disable edge scrolling so an unseen pointer cannot move the hidden camera. Headless draw-order assertions establish the
submission contract; framebuffer inspection establishes visible texture composition.

Network and save formats are unchanged. See [main-menu rendering](main-menu-rendering.md)
for camera-scene alpha passes and [MDX events](mdx-event-objects.md) for event children.

A bounded local TFT capture (`screenshots/shot0004.jpg` during #643 investigation)
confirmed the restored ripples, cylinder strands and rim after the comparator fix.
Animation phases differ from the report's retail image. Baseline/final `make test`,
debug/release `openwarcraft3`, and renderer suites with/without `USE_SHADOWMAPS` passed.
