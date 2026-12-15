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
touches the footprint can use its weapon range against the footprint too. Measure the larger axis gap
(`CM_SquareGapToPathingFootprint`) from the **centre of the occupied cells** (`G_FootprintBox`), up to half
the box width. An even box extends one cell farther west and south. Adding half a cell to the reach in all
directions let units swing early from the southwest and sent them around the northeast corner (#1940).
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

For #1865, `unit_changeangle_for_radius_policy` keeps a building chase straight if the last open cell on the
line to the centre is in unbuffered attack range. `CM_TracePathableLine` uses the ordinary footprint and diagonal
corner checks. An intervening wall outside reach still requires a route, and standing units still get their
usual detour check. Testing the centre alone always failed on the building itself and took the attacker to
the flow field's seed. A Footman starting due west of the Town Hall swung 202 units south of the axis.
It now swings on the axis (retail 13 north). See `t_structure_chase.c`.

Open Work Work's run after the chase and contact fixes, centre distance at the first swing:

| Attacker | Barracks axis / diagonal | Town Hall axis / diagonal | Farm axis / diagonal |
|---|---:|---:|---:|
| Footman | 249 / 257 | 276 / 311 | 168 / 176 |
| Tauren | 276 / 284 | 303 / 338 | 195 / 203 |
| Abomination | 303 / 311 | | 222 / 230 |
| Peasant | | 277 / 304 | |
| Grunt | | / 338 | |
| Rifleman | 573 / 554 | / 581 | |

All 22 distances are within one 0.1 s step of retail. For the directional control, run
`python3 tools/oww.py parity tools/parity/probes/hall-corners.j --record --timeout 150`. Both 1.29.2 runs
agreed. Absolute x and y offsets at the first swing, rounded, with a single number when both match:

| Unit | Southwest | Southeast | Northeast | Northwest |
|---|---:|---:|---:|---:|
| Peasant | 216 | 216 | 249 | 216 |
| Footman | 218 | 218 | 247 | 218 |
| Grunt | 247 | 247 | 247 | 247 |
| Tauren | 247 | 280, 249 | 281 | 249, 280 |

These are the [placement classes](pathing-footprint.md) against a core of half-width 192. A Footman's
southwest box touches at -224 and its northeast box first touches below +256. A Grunt's odd box has the
same reach on both sides. `t_hall_corners.c` checks the measured contacts and points beyond them.
The Tauren still approaches the southeast and northwest along the diagonal here (239 on both axes).
Retail bends on those two approaches. The other 14 cases are within 8 units per axis.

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
edges, beyond its range of 90. Open Work Work used to chase into range first.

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
would miss that change.

**Turning after the first swing.** Keep cases 0–15 of `melee-reach.j`. Replace cases 16–20 with copies
of case 15 (Footman, Peasant, speed 190). In `Reach_Tick` just before the T row, order the Peasant to
move to its current x and current y + 1800 when `reach_tick - reach_end + 80` equals 20, 25, 30, 35
or 40 respectively. Log both units' coordinates at each S row. Two 1.29.2 runs agreed with
`python3 tools/oww.py parity build/turn.j --record --timeout 140`.

| Turn after first swing (0.05 s samples) | Retail second swing | Native second swing | Retail third swing |
|---|---:|---:|---:|
| Straight | 205 | 131 | — |
| 20 | 125 | 125 | 192 |
| 25 | 131 | 107 | 221 |
| 30 | 135 | 132 | 193 |
| 35 | 127 | 133 | 184 |
| 40 | 143 | 134 | — |

These are centre distances at the event, rounded to the nearest unit. A dash means no third swing
within four seconds. At 25 samples the second retail swing went from (-2431, -2865) to (-2342, -2769).
The third went from (-2418, -2663) to (-2492, -2455). The longer reach returns on the new heading.

**The pursuit point (#1867).** Run
`python3 tools/oww.py parity tools/parity/probes/pursuit.j --record --timeout 150`.
The Peasant runs from the order, before any hit. Count 0.03 s updates from the Footman's first
step, excluding its random reaction delay. In case 6 the Footman's heading changed on steps
18, 35 and 52. At step 51 the Peasant stood at (641.48, 17.18) relative to the probe origin.
The Footman stopped at (509.89, 15.47), 132 from that point and 200 from the live Peasant.
Across the nine straight runs at speeds 150, 190 and 220, the stop was within one movement
step of 137 from the last sampled position. The turns in cases 7–9 change the gap at the event.
In case 7 the first swing started 131 away and the next started 193 away on the new heading.
Two retail runs agreed.

`attack_walk` in `skills/s_attack.c` starts a fresh look after reaction or backswing. Melee
pursuit uses the same last position and time fields as Follow (`follow_goal`, `follow_since`).
Resuming Follow samples its own target again. At the engine's 100 ms tick, check the last
step against that point before refreshing at 500 ms. A live target already in range still
qualifies immediately. The live range buffer limits the extra reach and is checked again
during windup. Buildings, destructables and shots keep their own reach checks.

**Arrival during cooldown.** Start the Peasant paused 100 east of the Footman, facing east.
Unpause it and order it east at speed 190 on the first, third, fifth, seventh, ninth or
eleventh 0.03 s sample after damage. In two retail runs the first case reached x +56 on
sample 46, stayed there through 51, then chased again to +121 on 59. The Peasant advanced
from +231 to +305 in that interval. The Footman waits on arrival until cooldown ends,
then checks live reach. In `ai_melee_cooldown`, a look taken after the backswing
deadline identifies that arrival. A look from before the hit still allows the first chase
as soon as backswing ends (#1149). A separate control stopped the Peasant after seven
updates from a starting gap of 220. The Footman swung at a gap of 163 even though the
Peasant's order was already zero. Current movement alone cannot decide reach.

In `melee-reach.j` case 15 the second swing now starts at 212 and hits at 307, against
205 and 300 in retail. The last sample before that swing is 2.00 s after the first swing,
down from 3.00 s, versus 2.25 s in retail. The first hit remains at 172 versus 200. Steering still follows the
live unit, so the trajectories and the timing of turns differ. The short escapes in
`paused-defences.j` (#2188) still give 27, 29 and 23 hits on the free defenders versus
26, 25 and 25. All paused rows stay at 30. See `t_pursuit_reach.c` for the straight,
turn, backswing and buffer controls.
