# Attack reach

Where a unit stands when its swing or shot starts, and where the hit lands, against a unit and against a
building, measured in 1.29.2 and in Open Work Work. The range buffer of a pending melee hit and the chase during the
cooldown are in [attack damage](attack-damage.md#chase-range-and-attack-timing).

## Reach on a building

An attack on a building reaches the building's collision circle (`ucol` in `UnitBalance.slk`), not its pathing
footprint: the attacker is in range when its collision edge is within weapon range of that circle
(`attack_target_distance`, `s_attack.c`). The circle is read from the building's own rows
(`G_UnitRowsCollision(target->data.UnitBalance, target->data.UnitData)`), not from `edict_t.collision`: a spawned
building's edict collision is half its pathing core (`get_unit_collision`, `g_monster.c`: a Barracks' 8x8 cells 128,
a Town Hall's 12x12 192, a Farm's 64), which routing and separation use. Until this was fixed the attack measured to
that core circle, so a Tauren swung at a Barracks' diagonal from 256 instead of 284 and a Footman at its axis from
240 instead of 260 (`t_structure_reach_ucol.c`). Where a footprint corner stands out past the circle's reach, as a Town
Hall's 12x12-cell core does (corner 271 from its centre, circle 176), an attacker whose square of pathing cells
(`CM_FootprintCells`) is pressed against the footprint is in range too: its larger axis gap to the footprint
(`CM_SquareGapToPathingFootprint`) is at most half that square plus 16 (`ATTACK_STRUCTURE_CONTACT_SLACK`).
Destructables (gates, trees) are still reached at their footprint. Until this fix every building was reached at its
footprint, so a melee unit swung at a Town Hall from up to 50 farther than retail and at a Barracks' diagonal
from farther, while on a Barracks' axis it walked closer than retail did.

Measured in 1.29.2 (2026-12-14, `tools/parity/probes/melee-reach-building.j` on Lost Temple): a Player 1 building
at (-2496, -2880), the attacker 600 west of it or 430 west and 430 south, ordered to attack; the centre distance at
the first `EVENT_UNIT_ATTACKED`.

| Attacker (collision, range) | Barracks (144) axis / diagonal | Town Hall (176) axis / diagonal | Farm (72) axis / diagonal |
|---|---:|---:|---:|
| Footman (31, 90) | 260 / 260 | 293 / 308 | 188 / 187 |
| Tauren (48, 100) | 285 / 284 | 317 / 349 | 220 / 219 |
| Abomination (48, 128) | 317 / 317 | | 244 / 244 |
| Peasant (16, 90) | | 281 / 306 | |
| Grunt (32, 100) | | / 349 | |
| Rifleman (32, 400) | 576 / 576 | / 600 | |

Every axis case and the Barracks' and Farm's diagonals stop at circle + collision + range less a step (1 to 10).
At the Town Hall's diagonal the circle is out of reach behind the corner, and each attacker swung where its pathing
square met the corner: the Peasant and Footman at (-216, -216) from the centre, the Grunt and Tauren at (-247, -247),
24 to 55 off the corner on each axis. The Rifleman fired from exactly the circle's reach, so a ranged weapon measures
the same way. `t_structure_reach.c` covers it.

Open Work Work's own run of the probe (2026-12-14, after the `ucol` fix), centre distance at the first swing:

| Attacker | Barracks axis / diagonal | Town Hall axis / diagonal | Farm axis / diagonal |
|---|---:|---:|---:|
| Footman | 260 / 246 | 298 / 290 | 182 / 181 |
| Tauren | 291 / 279 | 346 / 305 | 218 / 213 |
| Abomination | 320 / 303 | | 235 / 238 |
| Peasant | | 303 / 268 | |
| Grunt | | / 305 | |
| Rifleman | 575 / 559 | / 585 | |

Most rows stop within a 0.1 s tick's walk (27 at speed 270) short of retail's. The Town Hall rows differ for another
reason: the chase follows the flow field (issue #1865), which from the axis runs to the hall's south-west corner and
from the diagonal to its south face, where 1.29.2's attacker walks straight at the building. From the axis it then
meets the circle late (Tauren 346, retail 317); from the diagonal it reaches the circle on the face (Tauren 305) where
retail's was stopped by the corner (349). Before the fix the 192 core circle hid the second case (Footman 312, retail
308). Fixing #1865 will not finish the corner rows either: a unit's pathing square here (`CM_FootprintCells`: 2
cells for collision 16 and 31, 3 for 32, 4 for 48) is wider than retail's, whose Peasant and Footman stopped 24 to 26
off the corner and whose Grunt and Tauren 55, so with `ATTACK_STRUCTURE_CONTACT_SLACK` a Footman would swing 48 off
it and a Tauren 80 (issue #1940).

## Reach of a melee swing

Measured in 1.29.2 (2026-12-14, `tools/parity/probes/melee-reach.j` on Lost Temple): an attacker 400 west of a paused
target, ordered to attack; centre distance at the swing start, and at the hit in a flee case, where the target was
unpaused at the swing start, given a move speed and ordered 3000 east.

| Attacker > target (collisions) | Range | 1.29.2 swing start | Open Work Work |
|---|---:|---:|---:|
| Footman > Peasant (31, 16) | 90 | 134 | 130 |
| Footman > Footman (31, 31) | 90 | 150 | 130 |
| Footman > Tauren (31, 48) | 90 | 166 | 157 |
| Grunt > Peasant / Tauren (32) | 100 | 142 / 174 | 130 / 157 |
| Knight > Peasant / Tauren (32) | 100 | 139 / 170 | 120 / 155 |
| Tauren > Peasant / Footman / Tauren (48) | 100 | 158 / 174 / 190 | 157 / 157 / 184 |
| Abomination > Peasant / Tauren (48) | 128 | 190 / 222 | 184 / 211 |
| Tauren Chieftain > Peasant / Tauren (32) | 128 | 175 / 201 | 168 / 197 |
| Paladin > Footman (32, 31) | 100 | 157 | 139 |

A swing on a standing target starts within collision + collision + range in both engines. 1.29.2's attacker stops
within a 0.03 s movement step of that reach (1 to 10 short); Open Work Work's checks it at the 0.1 s tick, so it
stops up to a tick's walk (27 at speed 270) short.

In the flee cases the hit landed where the target had walked during the damage point (Footman on a Peasant at speed
350: 255 between centres; Knight, RngBuff 300, on one at 400: 341), within range plus `rangeBuffer`. A Footman whose
Peasant walked off at 190 stood out its backswing, chased and swung again from 205 between centres, 158 past their
edges, beyond its range of 90; Open Work Work's chases into range first.

**Second swing against a fleeing Peasant (#1867).** In a local copy of `melee-reach.j`, replace the
`Reach_Add` list with Footman against Peasant at speeds 100, 130, 150, 160, 170, 180, 190, 200, 210
and 220 in order, then Footman against Footman, Knight against Peasant and Grunt against Peasant
at 190. Run `python3 tools/oww.py parity build/chase-speed.j --record --timeout 135`. Both 1.29.2
runs agreed. The first three Peasants all travelled at 150. The time column is the last 0.05 s sample
before the second attacked event, relative to the first. A dash means no second event in four seconds.

| Peasant speed | Retail time (s) | Retail centre distance | Engine centre distance |
|---:|---:|---:|---:|
| 150 | 1.70 | 188 | 136 |
| 160 | 1.75 | 197 | 131 |
| 170 | 1.80 | 211 | 131 |
| 180 | 1.85 | 222 | 128 |
| 190 | 2.30 | 205 | 134 |
| 200 | 2.35 | 222 | — |
| 210 | 2.80 | 217 | — |
| 220 | 3.30 | 227 | — |

At 190 the other three pairs swung from 221, 218 and 224 respectively. The Footman's distance
drops between 180 and 190 as its chase lengthens by nearly half a second. A fixed extra reach
would miss that change. To test whether the chase uses an earlier position, turn the target across
the attacker's path while keeping its speed constant and log both positions at the second event.
