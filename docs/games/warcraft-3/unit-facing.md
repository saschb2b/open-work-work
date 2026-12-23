# Unit facing: the gameplay facing and the drawn one

A unit has two headings, as 1.29.2's mover does (#1493):

| Angle | Engine | 1.29.2 (`Warcraft III.exe`) | Who reads it |
|---|---|---|---|
| Gameplay facing | `edict_t.facing` | mover + 0x8c | movement (turns at `turnRate`), the prop window, the 0.2 rad swing gate, spells' cast facing |
| Drawn facing | `entityState_t.angle` (`s.angle`) | mover + 0xc8 | the model, `GetUnitFacing`, the camera that follows a unit |

Game code turns and tests `facing`. `M_RunFacings()` (`games/warcraft-3/game/m_facing.c`), run by `G_RunFrame` after
`G_RunEntities`, turns each `s.angle` toward its `facing` once for each 0.03 s movement update of the tick
(`move_turn_updates()`). The client only draws `s.angle`; it does no smoothing of its own. Anything that is not a unit
(no `UnitData` row) shows its facing as it is.

## The curve

Decoded statically from `Warcraft III.exe` 1.29.2 (image base 0x400000, `objdump -d -M intel`):

- The UnitData row's `orientInterp` (row + 0x1e8, getter 0x698b40) goes, at unit creation (0xb89de0, CUnit vtable
  0xe9c504 + 0xc8, then 0x66e3b0, 0x8006f0, 0x8b12e0), into bits 8 to 11 of the mover's flags (mover + 0xd8; the mover
  is unit + 0x26c).
- 0x8b0900 runs once per movement update. `diff` is the signed angle from the drawn facing (+0xc8) to the facing
  (+0x8c). Under 0.001 rad (0x1162d00, set at 0x4109d0) it snaps. Otherwise the speed (+0xcc) gains `accel` toward the
  goal, is held to `min(vmax, |diff|)`, times `(|diff| / slow)^power` when `|diff| < slow`, and the drawn facing
  moves by it.
- `GetUnitFacing` (0x497650) returns the drawn facing in degrees.
- The levels come from string literals that the static initializer 0x4109f0 writes to 0x1162c00, 16 bytes a level.
  They are in no data file, so `m_facing.c` keeps them as a named table. Levels 9 to 15 copy level 0.

| orientInterp | accel | vmax | slow | power |
|---|---|---|---|---|
| 0 | 0.07 | 0.2 | 0.2 | 0.25 |
| 1 | 0.03 | 0.1 | 0.2 | 0.25 |
| 2 | 0.015 | 0.4 | 0.8 | 0.25 |
| 3 | 0.005 | 0.1 | 1.2 | 0.5 |
| 4 | 0.04 | 0.15 | 1.2 | 0.6 |
| 5 | 0.05 | 0.18 | 1.2 | 0.6 |
| 6 | 0.1 | 0.3 | 0.8 | 0.4 |
| 7 | 0.003 | 0.08 | 1.2 | 0.5 |
| 8 | 0.001 | 0.05 | 1.4 | 0.5 |

Angles are radians, speeds radians per 0.03 s update.

## Measured

`tools/parity/probes/unit-facing.j` orders 15 units (Peasant, Meat Wagon, Sorceress, Shade, Sentry, Grunt, Ghoul,
Mortar Team, Gyrocopter, Knight, Dryad, Gryphon Rider, Faerie Dragon) from facing east to a point due west and logs
`GetUnitFacing` every 0.01 s. Pack it as a whole script onto a flat map and run it with `tools/oww.py retail`.

- With the gameplay facing turned at `turnRate` first in each update and then the curve above, the model matches
  retail within 0.5 degrees over the whole turn for 13 of the 15 units. The Shade and the Dryad sit a constant 9 to 10
  degrees off because their path heading was not exactly 180 degrees, not because the curve is wrong.
- The drawn turn depends on `orientInterp` alone, not on `turnRate`: units with the same level and different
  `turnRate` trail alike.
- The earlier reading, "about turnRate per 0.1 s", only fitted the units measured first. It is superseded by the
  table.

### SetUnitFacing

`tools/parity/probes/set-unit-facing.j` (#1542): `SetUnitFacing` sets the gameplay facing at once in 1.29.2 too. Only
the drawn facing trails.

- A Naga Sea Witch and a Priestess of the Moon facing east were given `SetUnitFacing 180` and, in the same call, an
  arrow at a Footman due west. Both fired CHANNEL in the order call while `GetUnitFacing` still read 0. An arrow fires
  in the call only within 0.2 rad of its target ([attack swing rate](attack-swing-rate.md)), so the gameplay facing
  was already 180.
- After `SetUnitFacing 180`, the Knight's and the Priestess's drawn facings (`orientInterp` 4, `turnRate` 0.5 and
  0.4) turned alike: a gameplay facing turning at `turnRate` would have split them. The engine gave the same angles
  at the 0.1 s tick boundaries (Footman 23, 104 and 138 degrees at 0.1, 0.3 and 0.4 s; Knight 14, 74 and 100).

### SetUnitFacingTimed

`tools/parity/probes/set-unit-facing-timed.j` (#1568): 63 Footmen facing east got `SetUnitFacingTimed` to 90, 180 or
270 over 0.25 to 3.0 s, at three phases of the 0.03 s update; `GetUnitFacing` 1.5 s after the duration:

| Goal | 0.25 s | 0.5 s | 0.75 s | 1.0 s | 1.5 s | 2.0 s | 3.0 s |
|---|---|---|---|---|---|---|---|
| 90 | 86.4 | 81.0 | 79.2 | 81.0 | 79.2 | 79.65 | 79.2 |
| 180 | 172.8 | 172.8 | 172.8 | 172.8 | 169.2 | 170.1 | 169.2 |
| 270 | 273.6 | 279.0 | 280.8 | 279.0 | 280.8 | 280.35 | 280.8 |

- The gameplay facing turns the short way by |angle| × 0.03 / duration on each update after the call, and stops on
  the first update that leaves it within 0.2 rad (11.46 degrees) of the goal: every value above, at every phase. So
  it ends 0 to 11.46 degrees short, more when the step is small. A duration of 0 sets the goal at once.
- An arrow ordered at a target at 180 during a 1.0 s turn to 180 fired in the call from 1.05 s on, within the
  0.2 rad gate ([attack swing rate](attack-swing-rate.md)), which the 32nd update reaches at 0.96 s.
- The engine keeps the turn in `edict_t.facegoal`, `facestep` and `facefrom`, set by the native (`api_unit.h`) and
  run by `M_TurnTimed` (`m_facing.c`) on each update of a tick after the call (`move_turn_count`), before the drawn
  facing follows. The unit's own turn (`unit_turn_toward`) and `SetUnitFacing` end it. Before, the native set the goal
  at once and ignored the duration.
- Not measured: whether a move order or another turn ends a timed turn in 1.29.2, and a step longer than the angle
  left (the engine stops at the goal).

### A rooted Ancient

An Ancient that is made rooted turns to `RootAngle` (250, `Units\MiscGame.txt`) from the angle it was given, whoever owns
it ([#3250](https://github.com/saschb2b/open-work-work/issues/3250)). `tools/parity/probes/ancient-facing.j` reads
`GetUnitFacing` after `CreateUnit`: an Ancient Protector made at 0 is at 316.2 after 0.5 s, at 254.2 after 1 s and at 250
from 3 s on, one made at 180 is there after 2 s. A Tree of Life and an Ancient of War do the same, a Hunter's Hall, a
Farm and a Town Hall keep their angle. A Wisp's building site starts at 270 and turns at once, before it is built
(`ancient-built.j`). So a Night Elf start's Tree of Life does not stand at the 270 its script asks for.

`CAbilityRoot` sets the gameplay facing as the unit is made (`A_UNIT_INIT`), and the curve above draws the turn. The test
is `games/warcraft-3/game/tests/t_ancient_facing.c`. Still different: an Ancient told to root where it stands ends at 239
in 1.29.2.

## Tests

`games/warcraft-3/game/tests/t_unit_facing.c`: `GetUnitFacing` trails `SetUnitFacing` by the curve through
`G_RunFrame` for two levels, worked by hand. `CreateUnit`, `RestoreUnit` and `BlzSetUnitFacingEx` set both angles. A
save in the middle of a turn keeps it (save 227). `t_set_unit_facing_now.c`: `SetUnitFacing` sets the gameplay facing
in the call, before any tick, and leaves the drawn one where it was. `t_set_unit_facing_timed.c`: the timed turn's finals and its linear
turn from the call, a zero duration, `SetUnitFacing` ending it and a save in the middle of it (save 236).
