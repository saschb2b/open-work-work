# Building ground textures

A building stands on a picture of its own: stones, roots, bones. `UnitUI.uberSplat` names a row of
`Splats\UberSplatData.slk`, which has the picture, half its width (`Scale`) and the times it comes and goes in. How 1.29.2
uses them, and how ours does since #3209 and #2975. The same table's pictures left by a model's `UBR` event, such as a
crater, are in [MDX event objects](mdx-event-objects.md#ubr-data-flow).

## Measured in 1.29.2

`tools/parity/probes/input-ground-fade.j`, `input-ground-fade-2.j` and `input-ground-fade-3.j` film buildings of vertex
alpha 0 from straight above on the flat map of `shadow-strength.py --plain`: the alpha leaves the ground texture whole. The
opacity was read by projecting each picture on one with the whole texture and one without.

| What happens | The ground texture |
|---|---|
| A building is made during the game | comes from nothing to whole in `BirthTime`, evenly |
| A construction site begins | the same, from its first moment on |
| It was made as the map started | whole at once |
| The player first sees it, out of the fog | whole at once |
| It is removed, or its site is cancelled | goes evenly in `Decay`, also one of the map's start |
| It goes while the texture still comes | goes from the opacity it has, over the whole `Decay`. A Town Hall's at 0.5 stood at 0.45 after 0.26 s and at 0.27 after 0.9 s |
| It dies | the same. The crater of its model comes on top of it |
| `SetUnitAnimation(u, "death")` on a living one | stays whole under the crater |
| An Ancient begins to uproot | goes in `Decay` from the order on, whether the Ancient is 2 s or as old as the map |
| An Ancient begins to root, at its place | comes in `BirthTime` |
| An Ancient off the screen begins to uproot | gone at once: the camera came back in the same second |

Stock rows have a `BirthTime` of 1 s and a `Decay` of 2 s, but for the Farm (`HSMA`, `Decay` 10), the Castle (`HCAS`,
`BirthTime` 0.2) and the Ancients (`ESMA` and `EMDA`, `BirthTime` 5). Their alpha goes 0, 255, 0. An event's picture lies on
every building's ground texture, also on that of a building made after it.

## In the engine

- The game says in each snapshot what a building stands on (`games/warcraft-3/game/skills/s_building_ground.c`): no
  picture for a dead building and for an Ancient from the order to uproot until it begins to root, otherwise the picture.
  `RF_UBERSPLAT_COMES` marks it for the first second of a building made during the game and while an Ancient roots.
- The renderer times it (`games/warcraft-3/renderer/r_ubersplat.c`). It keeps a list of the ground textures in the order
  they came. One that is new to the scene comes in `BirthTime` when it is marked and is whole otherwise. One whose building
  is gone, or has none now, goes in `Decay` from the opacity it has, or at once out of the camera's sight. When a picture
  of the building [as it was last seen](last-seen-buildings.md) takes its place, the texture passes to that and stays. What
  the player finds changed as the fog lifts changes at once.
- The mark lasts a second and not one snapshot, as a client that loads the building's model in that moment draws no
  picture for several snapshots. With the mark in the first snapshot alone a Farm stood on its whole ground at once.
- They are drawn with the ground, before the pictures of the models' events and the Classic shadows
  ([model shader](../../architecture/model-shader.md)). Before, they were drawn with the entities, over the craters, for as
  long as the entity was a finished building: a dead Necropolis kept its stones on top of its crater, a site had none, and
  an Ancient's changed as the morph ended.

Tests: `t_building_ground.c`, `wc3_root_order.its_ground_texture_changes_as_the_morph_begins` and
`tests/test_renderer_building_grounds.inc`.

## Not the same

- While a worker walks to its site, 1.29.2's see-through building already stands on its ground texture, tinted like the
  building. Ours has none there.
- A building first seen in the first second of its life: ours lets its ground texture come then. Not measured.
- What `ShowUnit` does to it, and an upgrade whose type has another one (Keep to Castle), is not measured. Ours lets the
  old one go and the new one come.
