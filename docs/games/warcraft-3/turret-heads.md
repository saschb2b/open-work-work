# Turret heads

A tower, ward or rooted Ancient turns its head to what it attacks while the building stands still (#2900). Read from
1.29.2's `Warcraft III.exe` and seen in a 30 fps recording of `tools/parity/probes/turret-look.j`.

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

The field costs four bytes when it changes (network version 81). The client cannot work the target out: no other field
names it, a missile shows its direction only after the shot, and the nearest enemy is a guess.

`SetUnitLookAt` and `ResetUnitLookAt` use the same mechanism in 1.29.2 with a named bone and an offset. They still do
nothing in ours (#2935).

## Tests

- `wc3_tower_head_aim.*` (engine): who names a target, to whom, and for how long.
- `renderer_model.aim_*`: the direction, what turns along, the 150 ms, the bone's name, poses of two towers apart.
- `client_entities.look_at_follows_the_target_between_snapshots` and `net.entity_delta_carries_what_a_model_part_points_at`.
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
