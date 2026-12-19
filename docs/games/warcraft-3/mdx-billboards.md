# Model bones that turn to the camera

A bone or helper of an MDX model can turn to the camera, wholly or about one of its axes (the flags of its node,
[file format](file-formats/mdx.md)). `R_GetNodeGlobalMatrix` (`games/warcraft-3/renderer/mdx/r_mdx_anim.c`) turns them.

## What 1.29.2 does

Measured in ten pictures of crosses of six coloured cubes on 65 kinds of bones (#3145). *Front* is the direction
against the camera's view. It is the same for the whole picture: a bone at the edge doesn't turn to the camera's place.

| Flag | What stays | What turns | Stock models |
|---|---|---|---|
| 0x8 | nothing | +X to the front, +Y to the right, +Z up in the picture; then the bone's own turn | about 590 |
| 0x10, lock X | the bone's X axis | +Y to the front; the bone is mirrored (Z = Y × X) | 7: arrow, guard tower arrow, Naga arrow, Furion, Malfurion, Shadow Hunter |
| 0x20, lock Y | the bone's Y axis | +X to the front, Z = X × Y | 27: cold, poison, flaming, searing and black arrows, other missiles, Blademaster, Stasis Totem |
| 0x40, lock Z | nothing: Z points up in the world | +X to the front, Y = Z × X | 79: Tranquility, Flame Strike, Devotion Aura, flags, thorns, lily pads, seaweed |

- For X and Y the axis stands where the turns of the bone, its parents and the model put it. The front is the part of the
  camera's direction across that axis.
- With Z locked no turn counts, neither of the bone, its parents nor an effect that a script tips over.
- The place of the bone's pivot and the scales of the bone and its parents stay.
- Nodes below such a bone turn with it.
- Seen from straight above, a bone with Z locked has its +X to the bottom of the picture.

No stock node combines two of these flags, and only bones and helpers have them.

## The camera's direction

The game's picture has its centre above the middle of the screen (`R_FillScissor` in `renderer/r_view.c` shifts the
projection). The projection's row for the screen's height then leans by 4.3 degrees from the camera's own up. Bones turned by that row leaned as much; those of
1.29.2 don't. `MDLX_CameraBasis` takes the front from the row of depth. The particle shader still uses the height row, which
changes the height of a particle by less than half a percent.

## Reproduce

```sh
python3 tools/parity/probes/billboard-axes.py build/bill-map        # writes billboard-axes.w3x
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-billboard-axes.j \
  tools/parity/probes/input-billboard-axes.txt --stock "$PWD/build/bill-map/billboard-axes.w3x" --size 1024x768 --side both
cd build/parity/input-billboard-axes                                # then, for each of the ten pictures:
python3 ../../../tools/parity/probes/billboard-axes.py shots-retail/s01.png shots-native/s01.jpg
```

The last command needs Pillow and compares the cubes of both pictures. It reads the player's name in the chat as red cubes.
`input-billboard-stock.j` with its script shows arrows, flags, auras and thorns on the same map.

Tests: `renderer_model.mdx_bones_locked_to_an_axis_turn_to_the_camera_about_it`,
`renderer_model.mdx_billboards_face_the_camera_squarely_under_an_off_centre_picture`,
`renderer_model.mdx_billboard_faces_actual_camera_and_preserves_pivot`. Menu scenes: [main menu](main-menu-rendering.md).
