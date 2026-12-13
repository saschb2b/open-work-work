# Attacking a gate that closes a room

A unit ordered onto a gate walks to the gate's outer face and hits it, as in 1.29.2. Until issue
[#629](https://github.com/saschb2b/open-work-work/issues/629) Archers and Riflemen ordered onto NightElfX01's north
prison gate (`DTg1` at (-3520, 5888)) from more than a few hundred units away stood where they were for good, while
Footmen walked up and broke it.

## Why they stood

- The attack chase (`ai_attack_walk` in `games/warcraft-3/game/skills/s_attack.c`) steers through a flow field rooted
  at its target. The target's own cell is blocked (a gate stands on its pathing footprint), so
  `resolve_heatmap_request` (`server/sv_routing.c`) roots the field at the stand cell nearest the target's centre
  that fits the mover, on either side of the gate.
- `DTg1`'s footprint (`Gate1Path.tga`) is 20 by 4 cells. An even height puts the centre cell in the third row, two
  rows from the inside of the prison and three from the outside.
- A mover's footprint is 1 cell under collision 16, 2 by 2 from 16 to 31, 3 by 3 from 32 to 47
  ([pathing footprint](pathing-footprint.md)). For collision 32 (Archer, Rifleman) the nearest cell was
  inside the prison, a room no way leads into, so the field was unreachable from everywhere outside. For collision
  31 (Footman) the two sides tied and the scan took the outside one, so Footmen walked.
- On an unreachable field the chase sets `flow_unreachable` and returns without a step. Only walls took the steering
  (`unit_changeangle`) that then walks to the reachable point nearest the target; `DTg1` is debris, not a wall.

## The rule

- Every destructable target takes the wall's steering: when the field is unreachable, the mover walks to
  `CM_ClosestReachablePointForRadiusFlags`'s point, the rule of [moving to an unreachable point](move-unreachable-goal.md),
  which for a gate seen from outside is its outer face, and the attack's range check takes over from there.
- A unit target is unchanged: a mover that cannot reach it (across water) waits on its side
  (`group_smart_attack_keeps_unreachable_member_on_its_side_of_water` in `games/warcraft-3/game/tests/t_movement.c`).

## Open

- A structure target still takes the old path. A building whose nearest stand cell lies in a closed pocket would
  stall a chase the same way; rooting the field at every outer cell of the target's footprint would fix both at the
  source. Not seen in a map yet and not measured in 1.29.2.

## Running it

- `tools/oww.py test wc3-engine 'wc3_attack_enclosed_gate*'` (`games/warcraft-3/game/tests/t_attack_enclosed_gate.c`):
  a room closed by a four-deep debris gate; a collision-32 attacker reaches the gate's outer face, and so does a
  collision-31 one.
- `tools/wc3_campaign_complete.py --binary build/bin/openwarcraft3 --mpqtool build/bin/mpqtool --map NightElfX01.w3x
  --output-dir build/campaign-629`: the plan's `destroy` step sends one army unit to each gate; its log's
  `ROSTER ... DTg1` lines stop once the gate is broken. Before the fix the Archer sent to `DTg1` stood at
  (-4518, -3731) until the step's 240 s ran out and the mission took 7.7 simulated minutes; now the gate is broken
  by 168 s and the mission takes 4.3.
