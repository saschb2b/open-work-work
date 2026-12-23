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
- An attack on a unit nobody can walk to (in a closed room, across water)
  [ends at the nearest place](attack-target-lost.md#a-target-nobody-can-walk-to).

## A building beside a closed pocket

A building had the same gap (issue [#3139](https://github.com/saschb2b/open-work-work/issues/3139)). On
(4)LostTemple a Farm at (-2112, -512) has rocks round its south side that shut in four by two free cells. The cell
nearest the Farm's middle lies there, so the field reached nobody outside. A Footman ordered to attack it from the east
stopped half way, and one ordered to move to it walked round the rocks to the far side.

1.29.2's walker goes to the free cell beside the building nearest to itself that it can get to
(`tools/parity/probes/chase-pocket.j`, the Farm in the middle of such rocks, a Footman from (560, 40)):

| Order | 1.29.2 | Before | Now |
|---|---|---|---|
| `attack`, `smart` | (180, 47), strikes | (-183, 55), round the rocks | (182, 46), strikes |
| `attack` from (-560, 40) | (-180, 47), strikes | (-183, 55), round the rocks | (-182, 46), strikes |
| `move` | (123, 47) | (-88, 99), round the rocks | (125, 47) |

`move_pocket_approach` (`skills/s_move.c`) picks that cell with the workers' search
(`CM_FindInnerApproachPointToFootprintForRadius`) when the field's root lies in another walkable region than the mover,
and `move_fallback_steer` walks there. Repair, harvest and unsummon pick their own cell and arrived before.

## Open

**Off the building's axis** 1.29.2 aims at a cell beside the building, ours at its middle while the way is clear, so
the two end up to 100 apart along the wall ([#3159](https://github.com/saschb2b/open-work-work/issues/3159)).
`tools/parity/probes/building-rows.j` sends Footmen from 18 cells away and 0 to 14 cells to one side (`building-face.j`
has a few with other orders). Cells count from the building's middle:

| Building, its nearest free cell | 0 | 2 | 4 | 6 | 8 | 10 | 12 | 14 |
|---|---|---|---|---|---|---|---|---|
| Farm, 3 | 0 | 2 | 3 | 3 | 3 | 3 | 3 | 3 |
| Barracks, 5 | 0 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |
| Town Hall, 7, from the west or south | 0 | 2 | 4 | 6 | 7 | 5 | 5 | 3 |
| Town Hall, 7, from the east or north | 0 | 1 | 4 | 6 | 7 | 3 | 3 | 3 |

Each cell lies on a shortest route of straight and diagonal steps to the building's middle. Which of these routes
1.29.2 takes is open: no A* tried (24 orders of the neighbours, nine open lists, eight costs, seven estimates) gave more
than 59 of the 108 cells, and the start's own row, right for the Farm, is four cells off at the Barracks.

## Running it

- `tools/oww.py test wc3-engine 'wc3_attack_enclosed_gate*'` (`games/warcraft-3/game/tests/t_attack_enclosed_gate.c`):
  a room closed by a four-deep debris gate; a collision-32 attacker reaches the gate's outer face, and so does a
  collision-31 one.
- `tools/oww.py test wc3-engine 'wc3_pocket_chase.*'` (`games/warcraft-3/game/tests/t_pocket_chase.c`): attack and move
  at a Farm beside a pocket, from both sides.
- `tools/wc3_campaign_complete.py --binary build/bin/openwarcraft3 --mpqtool build/bin/mpqtool --map NightElfX01.w3x
  --output-dir build/campaign-629`: the plan's `destroy` step sends one army unit to each gate; its log's
  `ROSTER ... DTg1` lines stop once the gate is broken. Before the fix the Archer sent to `DTg1` stood at
  (-4518, -3731) until the step's 240 s ran out and the mission took 7.7 simulated minutes; now the gate is broken
  by 168 s and the mission takes 4.3.
