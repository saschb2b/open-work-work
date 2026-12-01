# Coordinates, model transforms, and camera angles

## Engine pose contract

The Warcraft III backend exposes **Z-up world coordinates**. World positions, camera targets, collision,
picking, lighting and culling agree before projection. OpenGL eye space looks down -Z with +Y screen-up;
that is a view convention, not a reason to swap world Y/Z.

`R_GetEntityMatrix` in `renderer/r_ents.c` is the shared model-to-world boundary:

```text
interpolated entity -> mandatory game R_EntityPose -> modelPose_t + model basis
modelToWorld = translation * orientation * scale * modelBasis
native skinned vertex -> modelToWorld -> view/projection
```

WC3 implements the mandatory `R_EntityPose`. There is no optional override or implicit fallback.
The hook decodes game-owned placement conventions and returns the basis declared in the game's coordinate header.
The engine applies the basis once in the composition. Skinning stays in native model space. Drawing, bounds,
model-space picking, model cameras and attachments use the resulting transform. A global view rotation cannot
repair sideways walking because it rotates the mesh and its movement vector together.

`modelPose_t.angles` uses `orientation_t`: **yaw, pitch, roll in radians**. Its canonical frame is +X forward,
+Y left, +Z up. Positive yaw turns left, positive pitch raises the nose, and positive roll rotates about forward.
Composition is `Rz(yaw) * Ry(-pitch) * Rx(roll)`, implemented once by `Quaternion_fromOrientation`.
The names describe the pose rather than the asset's native axes; the game's basis aligns native model axes.

The existing `entityState_t.angle`/`renderEntity_t.angle` is canonical heading in radians. The game adapter
decodes source-format placement into the named pose. Network layouts, field widths, entity flags and save formats are unchanged; protocol version 9
corrects heading quantization to unsigned 16-bit turns in radians. The renderer's
`modelPose_t` and attachment pose are derived presentation state, not snapshot additions.

| Game | Native unit-model forward / up | Mandatory model basis | Coordinate owner |
|---|---|---|---|
| WC3 MDX | +X / +Z | Identity | `games/warcraft-3/common/wc3_coords.h` |

The identity entry applies to model-to-actor orientation, not every on-disk placement format.
Matrices remain derived values. Dynamic calls may
re-evaluate the same pure builder; that is not double conversion. No mutable per-frame matrix cache was added,
so picking between frames and nested UI render views do not depend on cache preparation order.

## Transform regression coverage

- `make openwarcraft3-tests`, then `build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_coordinates.*'`:
  mandatory WC3 identity conversion preserves translated, rotated and scaled MDX placement.
- `make test`: includes shared named-angle math, engine suites, routing, snapshot and existing gameplay coverage.

The regression fixtures exercise production movement, matrix, picking and camera entry points without a GL window.
They do not constitute a framebuffer comparison of every authored asset.

## Reference implementations

- **3ds Max:** [Object Transformation Matrix](https://help.autodesk.com/cloudhelp/2019/ENU/Max-Developer-Help/developer/3ds_max_sdk_features/modeling/transformation_and_rotation/object_transformation_matrix.html)
  separates node placement from an object offset. `GetObjectTM()` gives the combined geometry-to-world matrix.
  Max writes `ObjectOffsetTM * NodeWorldTM` using its
  [row-vector convention](https://help.autodesk.com/cloudhelp/2023/ENU/Max-Developer-Help/3ds_max_sdk_features/modeling/transformation_and_rotation/matrix_representations_of_3d_tra/matrix_fundamentals.html);
  do not copy that multiplication order into this engine's column-vector math.
- **FBX SDK:** [FbxAxisSystem](https://help.autodesk.com/cloudhelp/2020/ENU/FBX-API-Reference/cpp_ref/class_fbx_axis_system.html)
  describes up, signed front, and handedness. `ConvertScene` rotates root nodes and lets descendants inherit;
  `DeepConvertScene` also rewrites transforms/geometry/animation and supports handedness changes. This is scene
  basis conversion, distinct from aligning a unit mesh with its gameplay forward vector.
- **FBX renderer example:** [ViewScene/DrawScene.cxx](https://help.autodesk.com/cloudhelp/2020/ENU/FBX-API-Reference/cpp_ref/_view_scene_2_draw_scene_8cxx-example.html)
  composes `globalPosition * geometryOffset` for drawing. The geometry offset is not inherited by child scene
  nodes. Our native model skeleton and sockets remain inside the asset coordinate space, so their evaluated
  positions must use the asset's final model-to-world matrix.
- **Quake 2:** `data/Quake-2-master/ref_gl/gl_rmain.c` separates `R_RotateForEntity` from the fixed world-to-eye
  basis in `R_SetupGL`. This is the closest engine precedent: entity placement and the camera basis have
  different owners and purposes.

## Camera wire contract

`playerState.viewangles` and `viewCamera_t.viewangles` are three **view rotation Euler components in degrees**.
They are not world positions, nor three interchangeable gameplay yaw/pitch/roll values. `ROTATE_ZYX` builds
`Rx(x) * Ry(y) * Rz(z)`. The shared client converts these samples to quaternions, slerps them, and builds
`T(0,0,-distance) * R * T(-target)`.

Identity therefore looks straight down world -Z. X is orbit tilt from that direction, Z is the world-to-view yaw
rotation, and Y is the middle Euler rotation (not an independent roll about the final sight line). Existing comments
calling the tuple `{pitch, roll, yaw}` are historical shorthand. Rename/retype only with a full consumer and serializer
audit; a named struct alone cannot reconcile different reference directions or rotation orders.

| Producer | Native angles | Conversion to the existing view Euler tuple |
|---|---|---|
| WC3 | Existing JASS orbit values | Existing WC3 conversion, unchanged |

Native angles convert at the game boundary in both directions: manual view input returns through the inverse
conversion before updating native game camera state. Camera height remains a target-height value, never an angle.
Do not add game conditionals or a second orientation representation to the shared client or wire protocol.

## Verification

```sh
make -j8 openwarcraft3 install-share
make test-client-camera
build/bin/openwarcraft3 -data 'data/Warcraft III' +vid_hidden 1 +map Maps/Campaign/Human02.w3m +screenshot 10 +com_frame_limit 40
```

Use `com_maxfps` for bounded render captures: an uncapped hidden client can exhaust even 1000 iterations before the
server's first post-load snapshot. Do not use fast-forward for rendering. Temporary logs at `Matrix4_fromViewQuat`
can recover the eye from the inverse view matrix; remove them after diagnosis.

Tests check cardinal camera headings through the actual Euler/quaternion matrices, upright screen projection, and
terrain-relative camera interpolation. Compare engine screenshots with the reference as well.
The game Makefile explicitly depends on common headers: inline adapter edits must rebuild the game library,
renderer and client together. Without that dependency, unit tests could pass while the live game still used old angles.

See also: [client camera samples](docs/architecture/client.md) and [shared input](docs/architecture/shared-input.md).
