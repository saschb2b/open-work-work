# How long an attack's missile flies

**A ranged attack's missile leaves its launch point at the damage point and flies the 3D distance to the target at
`Missilespeed`; a target within about a tenth of a second's flight of the launch point is hit at the damage point.**
The launch point is `launchY` ahead of the unit, `launchX` beside it and `launchZ` up (`UnitWeapons.slk`, TFT; ROC
keeps them in `UnitData.slk`), and the missile aims at the target's centre at its own `impactZ`.

## Measured in 1.29.2

Four probes, December 2026, `tools/oww.py parity tools/parity/probes/<probe>.j --record`. Each shooter of player 0
faces east at a paused Neutral Hostile Footman (`hfoo`, `impactZ` 60) made straight ahead at the order. Swing start is
`EVENT_PLAYER_UNIT_ATTACKED`, hit is `EVENT_UNIT_DAMAGED`. Flight is swing to hit less the damage point, and a hero's
damage point is shortened by its agility attack speed, as its cooldown is (2% per point: Dark Ranger 21, Firelord 20,
Priestess 19).

| Probe | Shooter (speed, launch X,Y,Z) | Distance | Flight | Distance from launch point / speed |
| --- | --- | --- | --- | --- |
| `missile-flight.j` | Dark Ranger `Nbrn` (900, 0,0,60) | 150, 450 | 0.17, 0.50 | 0.17, 0.50 |
| | Priestess of the Moon `Emoo` (900, 0,0,100) | 150, 450 | 0.17, 0.50 | 0.17, 0.50 |
| | Firelord `Nfir` (1200, -12,100,130) | 150, 450 | 0.00, 0.29 | 0.04, 0.29 |
| | Archer `earc` (900, 11,62,71) | 150, 450 | 0.00, 0.43 | 0.10, 0.43 |
| `missile-flight-near.j` | Archer | 100, 125, 175, 200, 250 | 0, 0, 0.13, 0.15, 0.21 | 0.04, 0.07, 0.13, 0.15, 0.21 |
| | Firelord | 175, 200, 250 | 0, 0, 0.13 | 0.06, 0.08, 0.13 |
| `missile-flight-speed.j` | Satyr Soulstealer `nsts` (1500, 0,0,60) | 130, 145, 170, 200 | 0.00, 0.11, 0.12, 0.14 | 0.09, 0.10, 0.11, 0.13 |
| | Necromancer `unec` (900, 0,0,60) | 80, 95, 110, 130 | 0.11, 0.12, 0.14, 0.16 | 0.09, 0.11, 0.12, 0.14 |
| `missile-flight-turn.j` | Firelord, Archer turning 90 or 180 degrees first | 450 | as facing it | |

- **launchY is ahead.** The Firelord's and the Archer's flights are short by `launchY / speed`. Which side `launchX`
  is was not measured; it changes a flight only by its square.
- **A near target is hit at the damage point.** The Archer's targets 88 or less from its launch point and the
  Firelord's 100 or less were hit with no flight, the Archer's at 113 and the Firelord's at 150 flew. The border is
  about a tenth of a second of flight. **Not explained:** the Satyr hit at 130 (0.09 s) at once but flew 0.11 s at
  145 (0.097 s), and the Necromancer flew 0.11 s at 80 (0.089 s), about 0.02 s more than its distance at every range.
- **After a turn** the first shot flies as long as the later ones: the launch point is where the unit faces by the
  damage point.
- Retail lands its hits up to a few hundredths of a second after the distance alone, nothing like the target's
  collision size.

## In Open Work Work

- `G_UnitLaunchOrigin` (`games/warcraft-3/game/units/g_monster.c`) stores the launch point in model space: `launchY` on +X
  (ahead), `launchX` on -Y (right). `M_GetEntityMatrix` (`skills/s_attack.c`) translates to `entity->origin` and rotates
  by `entity->angle` without scaling by `entity->scale`, matching 1.29.2's unscaled launch offsets.
- `G_UnitProjectileScale` (`core/g_phys.c`) reads `UnitUI.scaleProjectiles` (`scaleBull` / `uscb`): when enabled,
  attack projectiles (`fire_rocket`) and unit-launched spell missiles (`S_SpawnUnitTargetSpellMissile` and siblings)
  inherit the caster's live `s.scale`; when disabled, they render at `1.0`.
- `fire_rocket` ends with `G_LaunchMissile` (`g_phys.c`) for every attack projectile, including homing missiles,
  non-homing Missile Splash, `WPN_ARTILLERY`, `WPN_ALINE`, and Attack Ground. The first `SV_Physics_Toss` step runs
  at the damage point. That step hits a target within one frame's flight (`Missilespeed` x 0.1 s) at once, and
  otherwise moves it one frame. `G_RunEntity` skips the missile on that frame (`G_MissileLaunchedNow`), so it steps
  once a frame from then on. Flight is therefore whole frames, hit on the frame its remaining distance is under one step.
- To keep visual flight smooth without changing simulation impact timing, `G_StartProjectilePresentation` and
  `G_CustomizeProjectileSnapshot` (`core/g_phys.c`, invoked from `G_CustomizeEntity`) seed newly spawned modeled
  projectiles at their launch point with `RF_HIDDEN` on the spawn tick and publish one-tick-behind positions (plus a
  two-tick arrival glide on impact for lagged flights). The client therefore interpolates continuously from the launch
  point all the way to the target instead of freezing one tick downrange on spawn. `V_RenderView` (`client/cl_view.c`)
  scales elapsed real time within each tick onto `[0, FRAMETIME]` so Normal (`125 ms`) and Slow (`167 ms`) ticks never
  rewind `viewDef.time` backwards or reset ribbon trails (`R_TrailAdvance`).
- Fixed-target attack projectiles (`AI_PROJECTILE_FIXED_TARGET` with `artillery_t`: `WPN_ARTILLERY`, `WPN_ALINE`,
  Attack Ground, and non-homing `WPN_MSPLASH`) advance by 2D planar distance (`hypotf(dir.x, dir.y)`) and interpolate
  height over the same map distance, matching 1.29.2's `2D_distance / Missilespeed` flight independent of `launchZ`
  or `Missilearc`.

- A homing missile whose target [its player can no longer see](invisibility.md#the-fade-before-wind-walk-hides) as it
  arrives shows its impact and does nothing.

## Launch offset transform and `scaleProjectiles` (measured in 1.29.2)

Measured in retail 1.29.2 (December 2026, flat `maptool -newmap` numeric and 30 FPS video probes with custom `hgtw`,
`hctw`, `earc`, and `Hmkg` objects; [#2763](https://github.com/saschabecker/open-work-work/issues/2763)):

| Case | Unit / overrides | Result in 1.29.2 |
| --- | --- | --- |
| Cardinal `launchY=200` on tower | `hgtw` copy (`BuildingAngle` 270°, speed 400, target at 400) | S `0.505 s` (200 u), E/W `1.120 s` (447 u), N `1.505 s` (600 u) — rotates by `270°`, not target bearing |
| Cardinal `launchX=+200` on tower | `hgtw` copy (`BuildingAngle` 270°, speed 400, target at 400) | W `0.505 s` (200 u), N/S `1.120 s` (447 u), E `1.505 s` (600 u) — `+launchX` is to the unit's right |
| Scaled `launchY=100` on towers & archers | `usca` `2.0` vs `0.5`, `uscb` `1` vs `0`, dynamic `SetUnitScale` (`0.5`, `3.0`) | Identical `1.005 s` flight (`(500-100)/400`) in every case — `(launchX, launchY)` never scales with `s.scale` |
| Scaled `launchZ=160` visual origin | `hctw` copies (`usca=2.0`, `0.4`, `SetUnitScale(2.0)`) | Cannonballs spawn at the same unscaled height (`z=160`) on 2.0x and 0.4x towers — `launchZ` never scales |
| `scaleProjectiles` (`uscb`) on attacks | `hctw` & `earc` (`usca=2.0`, `0.4`, `SetUnitScale(2.0)`) | `uscb=1` scales projectiles to live `s.scale` (`2.0x`, `0.4x`, `2.0x`); `uscb=0` keeps `1.0x` |
| `scaleProjectiles` (`uscb`) on spells | `Hmkg` (`usca=2.0`) casting Storm Bolt (`AHtb`) | `uscb=1` scales the Storm Bolt hammer to `2.0x`; `uscb=0` keeps `1.0x` |

## Artillery and Missile Splash aiming (measured in 1.29.2)

Measured in retail 1.29.2 (December 2026, flat `maptool -newmap` probes with `ReactionDelay=0`, paused 0-collision
detectors placed after release via `SetUnitX`/`SetUnitY`, and runners at speed 270 and 350; [#2816](https://github.com/saschb2b/open-work-work/issues/2816)):

| Weapon / unit | `MissileHoming` | Target motion | Aim point in 1.29.2 | Flight time |
| --- | --- | --- | --- | --- |
| `artillery` (`hctw`, `hmtm`, `ocat`, `umtw`) | 0 or 1 | Perp, approaching, receding | Exact release-time position (no lead; dodged target takes 0) | `2D_distance / Missilespeed` |
| `aline` (`ebal`) | 0 or 1 | Perp | Exact release-time position (no lead; dodged target takes 0) | `2D_distance / Missilespeed` |
| `msplash` (custom `hctw` copy) | 0 | Perp (speed 350 vs missile 700) | Quadratic intercept (`+253.5` u ahead; escaped primary takes `Qfact`) | `2D_intercept / Missilespeed` (`0.721 s`) |
| `msplash` (`Edmm`, custom `hctw` copy) | 1 | Perp walking | Follows walking target directly (no lead; `0.900 s` pursuit) | Pursuit |

- **2D planar flight on `hctw` (`launchZ = 160`, `Missilespeed = 700`):** stationary targets at 128, 250, and 500
  landed in `0.186 s`, `0.360 s`, and `0.716 s` after release (exact `d2d / 700`: `0.183`, `0.357`, `0.714`; 3D
  distances would be `0.293`, `0.424`, `0.750`). Setting `Missilearc` to `0.0` vs `0.7` did not change flight time.
- **Why Open Work Work missed running enemies:** before #2816, fixed-target artillery used 3D distance, skipped
  `G_LaunchMissile` (adding 0 or 100 ms depending on edict slot order), and skipped sub-tick `part` interpolation in
  `splash_distance` — landing 150–250 ms late behind a running Footman (`dy = 300`, speed 270), turning a 1.29.2 hit
  into a complete miss.
- **Windup `RngBuff` and tower retargeting:** in 1.29.2, a pending ranged windup survives target movement up to
  `range + RngBuff` on both towers (`hctw`, `hgtw`) and mobile artillery (`hmtm`), and cancels past `range + RngBuff`. A
  target that enters `minRange` is shot at all the same (`min-windup.j`, #3083; this page said the shot is cancelled).
  When an auto-acquired target leaves max range or enters `minRange`, a tower retargets the next in-range enemy on
  its cooldown cadence (`+0.11 s` after cooldown end) rather than waiting for a 500 ms idle scan.

For a non-homing Missile Splash attack, `splash_aim` stores the point reached on the first 5 ms
flight step past the intercept. To measure it in [Wintermaul](tower-defense.md), put paused scouts
one unit apart along the shot and record each damage band. With a speed of 1,800, aims at 396, 398,
400, 402 and 404 all centred on 405 in 1.29.2. Aims at 405, 406 and 407 centred on 414. At 540 the
centre was 549. A scout with zero collision six units from the centre still took full damage in
the five-unit ring. Pausing a moving scout after release left the same bystanders in the blast.

The simulation runs at 100 ms. At impact, `SV_Physics_Toss` passes the fraction of the last step
to `S_ResolveSplashProjectile`. Read each walker's position along its move for that fraction.
Using its end position could put it almost 20 units past the impact and turn a full hit into a
quarter hit. The estimate uses the straight-line heading at release. The probes cover a level
lane and leave precision on slopes and turns unmeasured.

Before [#1538](https://github.com/saschb2b/open-work-work/issues/1538), `launchY` went to the unit's side, and a new
missile was stepped on its launch frame or the next as its edict came after its shooter's or before. The Firelord's
and the Archer's shots flew 0.1 to 0.25 s long, and the same shot varied by a frame. Native swing to hit now, in
hundredths (damage points round up to a tick, see [how often a unit swings](attack-swing-rate.md#whole-ticks)):

| | 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| Firelord at 150, 450 | 36, 65 | 60 to 70, 80 to 90 | 50, 70 |
| Archer at 150, 450 | 72, 115 | 90 to 100, 130 to 140 | 90, 120 |
| Dark Ranger at 150, 450 | 66, 100 | 60 to 70, 100 to 110 | 60, 100 |
| Priestess at 150, 450 | 38, 72 | 40 to 50, 80 to 90 | 40, 80 |

The Archer at 150 is about 89 from its launch point against its 90 step, at the border, and here it takes one step.

Tests: `games/warcraft-3/game/tests/t_missile_launch_point.c` (`tools/oww.py test wc3-engine
'wc3_missile_launch_point*'`), `games/warcraft-3/game/tests/t_artillery_flight.c` (`tools/oww.py test wc3-engine
'wc3_artillery_flight*'`), `games/warcraft-3/game/tests/t_projectile_presentation.c` (`tools/oww.py test wc3-engine
'wc3_projectile_presentation*'`), and `client/cl_projectile_interp_test.inc` (`tools/oww.py test wc3-engine
'client_entities.hidden_seed*'`, `'client_camera.normal_speed*'`).
