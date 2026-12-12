# Shockwave

Shockwave (`AOsh`; the campaign's `ANsh` and Cairne's `AOs2` share `S_ShockwaveExecute`) sends a wave along the
cast direction that hits each enemy as it passes. `games/warcraft-3/game/skills/s_area_spell.c` owns it; the wave
rides the same `carrionWave_t` record and hit markers as [Carrion Swarm](carrion-wave.md), with a sweep and a think
of its own (`shockwave_sweep`, `shockwave_wave_think`).

## Measured in 1.29.2

Measured with JASS probe maps in the retail 1.29.2 game, as for [pathing footprints](pathing-footprint.md#measured-in-1292):
paused Footmen (collision 31 in `UnitBalance.slk`) in front of Tauren Chieftains casting level 1 Shockwave east
(`AbilityData.slk`: DataA 75, DataB 900, DataC 800, Area 125, DataD 125; `OrcAbilityFunc.txt`: Missilespeed 1050),
`GetWidgetLife` logged every 0.02 s.

| What | 1.29.2 |
| --- | --- |
| Hit timing | Every 0.1 s from the cast tick (`SPELL_EFFECT`); a unit takes its damage on the first tick that reaches it. |
| Reach on the cast tick | Footmen up to 276 ahead were hit, 305 was not. |
| Reach per tick | 105 farther each tick, Missilespeed 1050 over 0.1 s. |
| Reach at the end | Up to 1080 ahead was hit, 1100 was not; the last hits came 0.77 s after the cast, when the wave had travelled 800. |
| Lateral reach | 145 off the line was hit, 160 was not: the 125 area plus the Footman's 31 collision. |
| A unit stepping into the path | A Footman outside the corridor at the cast, walking into it ahead of the wave, was hit as the wave passed. |
| Damage | 75, not reduced by the Footman's armour. |
| The 900 cap | 15 Footmen in a block: 1 hit on the cast tick and 6 on the next took 75 each (525); the 7 of the third tick shared the 375 left, 53.57 each; the last Footman took nothing. |

Read as a model: a circle of radius Area (widening to DataD, 125 both) plus the target's collision, whose centre
starts 124 to 144 ahead of the caster and travels DataC at Missilespeed. The engine starts it one Area ahead (125),
which fits both ends; the data has no other field that says so, so a map's Shockwave with a different Area moves the
start with it.

## How the engine sends it

`S_ShockwaveExecute` spawns the wave at the caster plus Area along the cast direction, fills its `carrionWave_t`
(DataA per target, DataB cap, DataC travel, Area to DataD width, Missilespeed or 1050), launches the missile art
(optional: a wave without art still travels) and sweeps the cast tick at once. `shockwave_wave_think` then sweeps,
each frame, the stretch the wave travelled by time since it set out (`wave->spawn_time`), so the missile mover's own
step does not move the damage. A unit is hit once (hit markers), when its distance to the swept stretch is within the
width plus its collision. When a frame's victims would take more than the cap has left, each takes an equal share
of what is left, rounded down to whole hit points (1.29.2 deals fractions); later victims take nothing.

The wave ends when its caster is gone, as Carrion Swarm's does; 1.29.2 has not been measured there.

Tests: `games/warcraft-3/game/tests/t_shockwave_travel.c` (timing, end reach, cap split, save and load mid-travel),
`wc3_spell.shockwave_target_mask_filters_damage_and_cap`, `wc3_hero_parity.shockwave_full_length_and_clap_stomp_target_filters`.
