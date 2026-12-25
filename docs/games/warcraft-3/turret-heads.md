# Turret heads

A tower, ward or rooted Ancient turns its head to what it attacks while the building stands still (#2900), and a script
can turn a part of any unit ([below](#turned-by-a-script)). Read from 1.29.2's `Warcraft III.exe` and seen in a 30 fps
recording of `tools/parity/probes/turret-look.j`.

## What 1.29.2 does

| Rule | Where |
|---|---|
| The attack's start aims one model node at the target, found by its whole name `bone_turret` in any case | `0xb19010`, `0x967570` |
| Only a unit without a working Move ability aims: towers, wards, rooted Ancients. One that can move turns its body | `0xb19010` |
| A type has a Move ability when its base speed (`spd`) is above 0. Its turn rate and movement type do not matter. One without refuses moves and never turns its body | `no-move-units.j` |
| An attacker that cannot move keeps a target that left its range until its weapon is ready, then the attack ends: a Serpent Ward (cooldown 1.5) 1.6 s after the order, a Guard Tower (0.9) after 1.0 s | `no-move-units.j` |
| The node gets a rotation in the world: its forward axis points at the target and stays level, whatever the target's height or the parent bones do. Its animated place and size stay | `0x80aa00`, `0x80b7f0` (axis mode 4 projects the world's vertical out) |
| It follows the target in every drawn frame, also between two shots. The target's place is the unit's plus an offset, 0 for an attack | `0x69ddd0`, `0x6970a0` |
| To the target, and back to the animation when the attack ends, it blends for 150 ms by slerp from the rotation it shows | `0x8104a0` |
| The shot does not wait for the head. The head is only drawn | recording |
| An attack on the ground aims at the point | `0xb19010` |

Stock models with the node: the Human towers, Serpent Wards, Tidal Guardian, Ancient Protector, the Ancients of War,
Lore, Wind and Wonders, the Boulder, Cold, Energy, Flame and Death Towers, and the Forgotten One's tentacle. The
Tinker's `Bone_Turret_Tank` is another name and does not aim. The Siege Engine, Mortar Team and Meat Wagon have none.

## Ours

1. **Server.** `S_CustomizeAttackAim` (`games/warcraft-3/game/skills/s_attack.c`) writes `entityState_t.look_at` into each
   viewer's copy of the state: the target's entity number from the swing's start to the attack's end, or a packed ground
   point (`LookAtPackPoint`, 2 unit steps) for an attack on the ground. It is 0 for a unit that can move and for a
   target the viewer does not see, so a head never gives a hidden unit away. `edict_t.s.look_at` itself stays 0.
2. **Client.** `V_ResolveLookAt` (`client/cl_view.c`) turns the number into the place the target is drawn at this frame,
   so the head follows between two snapshots. A target outside the snapshot is no target.
3. **Renderer.** `games/warcraft-3/renderer/mdx/r_mdx_aim.c` turns the node and what hangs on it, with the blend kept per entity number.
   `MDLX_PushEntityAnimationTime` sets it up for every evaluation of the pose, so drawing, shadow, picking, lights and
   attached effects agree. An aiming entity leaves the shared pose samples; an idle one keeps sharing.

`AI_IMMOBILE` marks who aims. `unit_spawn_base` (`units/g_monster.c`) sets it for buildings and for types without base
speed, and the loss of [the Move ability](empty-unit-fields.md#move-is-an-ability) sets it too. Before, wards took move
orders and turned as a whole, and kept a target out of range for good. `attack_keeps_lost_target` (`skills/s_attack.c`) holds a lost target until the weapon is ready. A
tower with another enemy in reach goes over to that one at the backswing's end, which keeps its measured shot cadence;
when 1.29.2's head turns there was not measured.

A tower that comes into view while it attacks already points at its target, and one whose attack ended out of sight
stands at rest.

The field costs six bytes when it changes (four in network versions 81 and 82). The client cannot work the target out: no
other field names it, a missile shows its direction only after the shot, and the nearest enemy is a guess.

## Turned by a script

`SetUnitLookAt(unit, bone, target, x, y, z)` turns a part of any unit the same way, and `ResetUnitLookAt` gives it back to
the animation (#2935). Both did nothing in ours. From 1.29.2's program and from pictures of
`tools/parity/probes/input-look-at.j`, whose stages are the numbers below:

| Rule | Where |
|---|---|
| The text is words with spaces between them: `bone_chest`, `bone_foot`, `bone_hand`, `bone_head`, `bone_turret`, `alternate`, `left`, `right`, `mount`, `smart`, whole and in any case. Every other word means `bone_head`. A text without a word does nothing, nor does a null target | `0x4ab650`, `0x4ac800`, `0x6db590`, `0x6db020`; 12 |
| The type's `Boneprops` come after them: `alternate` on six morphed forms, whose model has a second head | `0x4ab650` |
| A bone or helper of the file answers whose name has the first word, then as many of the others and as few besides as possible. A name counts up to its first word that is not in the list. Without one (`bone_foot` on a Footman) nothing turns | `0x967570`, `0x984a10`; 9 to 12 |
| The part points right at the target, without a limit: behind the unit, up and down. Its left side stays level | `0x80b7f0`; 1, 2, 8, 10, 11 |
| The place is the target's plus the offset, both in the world and with their height, in every drawn frame | `0x69ddd0`, `0x6970a0` |
| It goes on while the unit walks and dies. After the target's removal the part points where the target was | 3, 4, 13 |
| A unit has one such part. The next call replaces it, and so does a tower's attack, whose end leaves none | `0x69bc90` |

The first units of a type can miss a call made in the frame that created them, as if their model were not loaded yet: the
heads of stage 6 stayed still in one run and turned in the next. Ours always turns them.

`units/look_at.c` keeps the part's words, the target and the offset per unit (`lookAt_t`). `G_CustomizeLookAt` writes
them into each viewer's copy of the state as `look_at`, `look_part`, the number of the part's name, and `look_offset`. A
viewer who does not see the target is told nothing. 1.29.2 goes on pointing there and gives a hidden unit away. No
client is sent a target without a model, so its place goes instead. In the renderer `MDLX_FindBone` finds the node, and
`MDLX_AimObserve` follows every entity of the scene, also those out of the picture.

## Tests

- `wc3_tower_head_aim.*` and `wc3_look_at.*` (engine): who points where, who is told, and for how long.
- `renderer_model.aim_*` and `look_part_*`: the direction, what turns along, the 150 ms, the bone's name, poses of two
  towers apart.
- `client_entities.look_at_*` and `net.entity_delta_carries_*`: the place between two snapshots, the bytes.
- By eye, beside 1.29.2 (`--side both` with a flat map as `--stock`):
  `python3 tools/parity/probes/input-probe.py tools/parity/probes/input-look-at.j tools/parity/probes/input-look-at.txt`.
- `tools/parity/probes/no-move-units.j` against 1.29.2, with one value changed per unit type:

  ```sh
  D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
  build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -save build/flat.w3x
  build/bin/maptool -objects build/flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -obj hfoo.umvs=0 -obj hrif.umvr=0 \
      -obj hsor.umvt= -obj osp1.umvr=0.5 -obj opeo.umvs=0 -obj opeo.umvr=0 -save build/nomove.w3x
  build/bin/mpqtool -mpq build/nomove.w3x cat war3map.w3u > build/nomove.w3u
  python3 tools/oww.py parity no-move-units --import war3map.w3u=build/nomove.w3u
  ```

  The order's end comes one 0.1 s step later than in 1.29.2 (the head lets go in time). The types with speed but no turn
  rate or movement type are in [empty unit fields](empty-unit-fields.md).
- By eye: `tools/parity/probes/turret-look.j` as a map's script, recorded with `python3 tools/oww.py retail MAP --video FILE`.
  A Knight circles four towers for 12 seconds, jumps to the other side and is removed.
