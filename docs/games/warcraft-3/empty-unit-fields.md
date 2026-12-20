# Unit types with an empty or zero field

A map's Object Editor can empty or zero almost every field of a unit type. No stock type leaves most of these open, so
the default behind them only shows in custom maps (#2939). Measured in 1.29.2 on (4)LostTemple.w3m, December 2026, with
one changed field per type. Each reference was recorded twice with the same result.

```sh
python3 tools/parity/probes/empty-unit-fields.py                                             # 57 types, every field
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/empty-weapon-fields.j   # weapons and armor types
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/no-movement-type.j
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/no-movement-wall.j
python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/attack-range-0.j
python3 tools/oww.py parity remove-move
python3 tools/oww.py parity remove-move-morph
```

The runner makes the types a probe's `XX_Type` lines name with `maptool` and hands `oww.py parity` their `war3map.w3u`.

## Fields whose default shows

| Field | 1.29.2 | Was here |
|---|---|---|
| Turn rate 0 (`umvr`) | Turns 0.001 rad per 0.03 s, the floor of the setter (`0x8009d0`). It takes a move or an attack order and hardly moves | Half a radian a tick |
| Movement type none (`umvt`), speed above 0 | Walks at its speed. Terrain of every kind, trees, buildings and units do not hold it, nor it them ([its way](#the-way-without-pathing)) | Refused every move |
| Damage dice 0 (`ua1d`) | No weapon: no `Aatk`, `GetUnitAcquireRange` 0 (the default keeps `uacq`), no "attacks ground" or "melee" unit type. An attack order walks to the target's place | Attacked |
| Attacks enabled none (`uaen`) | No weapon either, but `Aatk` still reads 1 | `Aatk` read 0 |
| Attack type (`ua1t`) | Spells: 70 % on Hero armor, 5 % on Divine, 100 % on the rest | Never attacked |
| Armor type (`udty`) | Normal: 100 % from every attack type | Small |
| Weapon type (`ua1w`) | Swings, `EVENT_UNIT_ATTACKED` fires, nothing is ever hit, melee, instant and missile alike | Hit |
| Targets allowed (`ua1g`) | Ground, air and structures. No ward and no unit without a target type. `IsUnitType` says it attacks neither ground nor flying | Attacked nothing |
| Range 0 (`ua1r`) | Hits a target beside it ([below](#the-least-range)) | Circled its target |
| Missile speed 0 (`ua1z`) | Hits at the damage point, at any distance. Speed 1 crawls | The missile never moved |
| Least height (`umvf`) | `GetUnitFlyHeight` is the larger of `umvh` and `umvf`, and `SetUnitFlyHeight` goes no lower. `GetUnitDefaultFlyHeight` stays `umvh` | Ignored |
| Name (`unam`) | `GetUnitName` is empty | The rawcode |

Attack, weapon and armor type compare words in their exact case. `PIERCE`, `_`, `none` or any unknown word reads as an
empty field does. The target list ignores case: `GROUND` is `ground`, `enemies` alone and `_` read as an empty list,
and `none` is the target type of that name, which hits no Footman. Movement types ignore case too (#2759).

Equal in both engines before the change: `uprw`, `uori`, `umas`, `umis`, `uacq`, `usid`, `utyp`, `urac`, `usca`, `ussc`,
`ua1c`, `udp1`, `ubs1`, `ua1s`, `ua1b`, `urb1`, `ulev`, `umpm`, `umpi`, `upra` and a Hero's `ustr`, `uagi` and `uint`.

Maximum life 0 (`uhpm`) stays different: the unit has 0 of 0 life in 1.29.2 and its parent's in ours. The World
Editor's own minimum is 1.

## The least range

A weapon of range 0 to 30 hits from the same distance. Two rules fit all 24 measured pairs, whichever reaches farther:

- the collision edges are 32 or less apart: two Footmen (collision 31 each) at 91 between centres, a Footman and a Guard
  Tower at 131
- the two units' [squares of pathing cells](unit-placement-cells.md) touch: a Rifleman (32) at 107 from a Footman or a
  Peasant, two Peasants (16) at 80

`attack_pressed_on` (`games/warcraft-3/game/skills/s_attack.c`) asks both for a range below 64, where either can matter.

## The way without pathing

A unit without a movement type and one after `SetUnitPathing(u, false)` take the same way. Nothing stops either, and in
1.29.2 both still plan a way around what is large or far off (`tools/parity/probes/no-pathing-route.j`, one run):

| Between the unit and its goal | Goal 320 away | Goal 1300 away |
|---|---|---|
| Nothing | | 4 off the straight line |
| A closed ring or a wall of 5 trees, 290 long | Straight through | 153 off |
| 1 tree, 3 towers | | 51, 176 off |
| A wall of 8 trees, 960 long | 401 off | 406 off |
| 29 unwalkable or unflyable cells, 7 towers | | 550, 459, 431 off |

Ours walks straight in every case. The rule behind the choice is open (#3081).

## Move is an ability

| | 1.29.2 |
|---|---|
| `GetUnitAbilityLevel(u, 'Amov')` | 1 for every type with a base speed, a rooted Ancient's too. 0 for towers and wards |
| `UnitRemoveAbility(u, 'Amov')` | True once. The unit stops where it is with no current order. Level 0 and speed 0, also after `SetUnitMoveSpeed` |
| Orders after it | Move, smart, patrol, follow, attack-move and Hold Position are refused. An attack on a unit in reach is taken and hits without turning |
| `UnitAddAbility(u, 'Amov')` | Always false, for a tower or a ward as well |
| What gives it back | A morph (Metamorphosis, Bear Form). An uprooted Ancient stays without it |

Hold Position is also refused by towers, wards and rooted Ancients, and a smart at the unit itself by every unit that can
walk (a rooted Ancient's sets its rally point).

## In the engine

- `games/warcraft-3/game/skills/s_move_ability.c` owns Move: the removal, the uprooting and the walkers no movement type
  holds. Those get `UNIT_FLAG_NO_PATHING`, what `SetUnitPathing(u, false)` sets, and lose it with a morph.
- `AI_IMMOBILE` means types without a base speed, rooted Ancients and units without Move. A building with a speed
  [walks](moving-buildings.md). `overrides.removed` keeps the reason
  and is in the save, so the save layout is unchanged.
- `unit_attack_type`, `G_UnitDefenseType` and `unit_turn_rate` (`units/g_monster.c`) read the fields at spawn. A slot
  without dice has `ATK_NONE`, which every weapon check already skips.
- The test archive has rows without these cells, which no retail sheet has. Such a row keeps its old reading: it turns at
  once, has no attack type and hits without a weapon type.

Tests: `games/warcraft-3/game/tests/t_empty_unit_fields.c` and `t_no_movement_type.c`.

## Not measured

- What an empty target list does to trees, walls and debris.
- Whether a splash list that names only sides reaches wards. It still does here.
