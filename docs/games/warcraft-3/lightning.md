# Lightning bolts

What 1.29.2 draws between two points for a spell, an attack and a script's `AddLightning`, and how Open Work Work
draws it (#3165). The game module decides which bolt, its ends, its colour and its life
(`games/warcraft-3/game/world/lightning.h` and `g_lightning.c`); the renderer gives it a shape
(`games/warcraft-3/renderer/r_lightning.c`, `R_DrawRibbon` in `renderer/r_particles.c`). Who is sent a bolt is in
[fog leaks](../../architecture/fog-leaks.md).

## Shape

Measured on rows whose texture is a ruler or a set of bands, 119 600 pixels of them for the joints
(`tools/parity/probes/lightning-bolts.py` makes the map, `input-lightning-bolts.j` is the scene).

| Column of `Splats\LightningData.slk` | 1.29.2 |
|---|---|
| `AvgSegLen` | A bolt has `floor(length / AvgSegLen) + 2` segments of one length: 110 and 160 units of 100 made 3, 240 and 260 made 4, 390 made 5, 700 made 9 |
| `Width` | World units from the line to **each** edge, the same at every joint. The first and the last segment taper to a point |
| `NoiseScale` | Every joint between the ends moves by its own random amount on all three axes, as far near the ends as in the middle. The spread is 0.22 * `NoiseScale` * length an axis and the most seen 0.66 of it, as the sum of three even throws of 0.22 gives. Every frame throws again, also while the menu pauses the game |
| `TexCoordScale` | Seconds in which the texture runs one bolt length from the source to the target: 0.5 twice a second, -0.8 (the drains) the other way, 0 (the leash) not at all. It starts with the bolt's creation; moving the bolt does not restart it |
| `R`, `G`, `B`, `A` | Multiply the texture and `SetLightningColor`. An alpha of 128 halves the light |
| `Duration`, `version` | No effect. Every stock row looked alike with 2 and 4 |

- The texture lies on the bolt **once**, however long it is, with its middle on both tips and its top on the left as
  seen from the source.
- The strip is joined: at a joint its edge is square to the sum of the directions of the two segments that meet there,
  and it turns to the camera at each joint.
- It adds its light (texture alpha times light), and it is drawn over units and buildings in front of it.

## Ends

A spell's bolt leaves the caster at its **launch point** (`UnitWeapons` `launchX`, `launchY`, `launchZ`, turned with the
unit, `G_UnitLaunchPoint`) and reaches the target at its **impact point** (`impactZ` above its origin,
`G_UnitImpactPoint`). It follows both. A jump (Chain Lightning, Healing Wave) and a Spirit Link bolt run between impact
points; the units of the scene have their launch and impact points at one height, so 1.29.2 may take the first unit's
launch point there.

`AddLightning` and `MoveLightning` put both ends on the ground (`GetLocationZ`): on ground at 126 and at -90 an
`AddLightningEx` bolt at that height covered them (`input-lightning-ground.j`).

## Lives

Read off recordings of 60 frames a second of `input-lightning-spells.j` and `input-lightning-ground.j` on rows that
draw one white line. The brightness steps every tenth of a second, so the game module authors it: `fade_ms` in
`gLightning_t` becomes the alpha of the bolt each client is sent (`G_LightningPresented`). The message is unchanged.

| Bolt | Lasts | Brightness |
|---|---|---|
| Chain Lightning, both rows | 1 s | falls evenly from its first tick to 0 |
| Healing Wave, both rows | 2 s | falls evenly to 0 |
| Mana Burn | `DataC` (1 s) | falls evenly to 0 |
| Forked Lightning, all from the caster | `Dur` (0.7 s) | falls as for 1 s and is cut off |
| Spirit Link, each linked unit to the next | 1 s | falls evenly to 0 |
| Mana Flare, dragon to caster, the row of `Bmfl` | 1 s | falls evenly to 0 |
| Finger of Death | `DataB` (1 s) | full |
| Life Drain, Siphon Mana, Aerial Shackles | the channel | full |
| Lightning Attack (`Alit`) | `DataB` (0.25 s) | falls as for 1 s and is cut off |
| A script's | until `DestroyLightning` | `SetLightningColor` |

**Lightning Attack** takes the missile's place. An Archer given it, a Thunder Lizard and a Chimaera (on a Knight and on
a Farm) shot no missile: the bolt and the target art appeared at the damage point, and the damage fell 0.25 to 0.30 s
later, `DataA`, over 130 units as over 460. A Footman given it drew the bolt with the hit. Ours sends the shot as a
missile without a model that takes `DataA` (`throw_missile`).

In the first tick of a spell's bolt 1.29.2 shows the target's end on the ground. That is not copied.

## When the bolt lands

Measured with `input-lightning-spells.j`, seconds after the spell's EFFECT event (#3185):

| Spell | 1.29.2 |
|---|---|
| Healing Wave, three targets | bolts at 0, 0.25 and 0.5; heals at 0.25, 0.5 and 0.75 |
| Mana Burn | bolt at 0; mana and damage at `DataB` ("Emb2", 0.25) |
| Chain Lightning | damage 0.25 after EFFECT and 0.25 between strikes (#1791) |

Ours healed and burned as the spell was cast. Healing Wave's thinker (`s_healing_wave.c`) now heals its target when
the bolt lands and sends the next bolt on at that moment, chosen then; Mana Burn's (`mana_burn_think`) burns after
`DataB`. Both keep the bolt's thinker in the [save](save-load.md) since version 311. Test: `wc3_bolt_landing.*`.

When something happens to a unit while a bolt is on its way (`tools/parity/probes/bolt-cut.j`):

| | 1.29.2 |
|---|---|
| The caster dies | every bolt still comes |
| The caster is removed | the bolt on its way lands and is the last. Mana Burn does nothing then |
| The bolt's target dies | it gets nothing, and the spell goes on from it at its usual time and with its usual loss |
| The bolt's target is removed | the spell ends there |
| The bolt's target turns invulnerable | Healing Wave heals and Mana Burn burns it. Chain Lightning does nothing to it and goes on |
| Healing Wave's next target is hidden | it is healed all the same |

Ours ended both spells with a dead target, and with a removed caster at once.

## Where the next bolt goes

Measured on flat ground with `chain-jumps.j`, `chain-reach.j` and `chain-sight.j` (`tools/parity/probes/`, #3185), all
within the spell's area around the unit just hit:

- Healing Wave goes to the friend that misses most life, not to the one with the least or to the nearest: a Knight at 500
  of 835, then a Footman at 320 of 420, then a Peasant at 150 of 220. Ours took the nearest wounded one.
- Chain Lightning goes to the nearest enemy that the caster's player sees at that moment. By night a lone Far Seer sees
  800 far, and its chain did not reach a Knight 860 away. By day it did 1090 away, by night with a Peasant near. Ours
  jumped into the fog. An invisible unit is passed unless it is detected, here too. A killed caster [sees
  on](fog-and-cinematics.md#sight-of-the-dying) for as long as its chain needs.

Among friends that miss the same 1.29.2 goes by its own order of units on the map. Ours takes the nearest.

## Checks

- `wc3_lightning_bolts.*` (lives, fades, ends, Lightning Attack, script heights), `wc3_bolt_landing.*`, `wc3_lightning_fog.*`,
  `mdx_ui.a_bolt*` (shape, texture), `renderer_shadow_pixels.a_ribbon_is_a_joined_strip_with_one_pass_of_its_texture`
  (a real driver).
- `python3 tools/parity/probes/lightning-bolts.py DIR`, then `python3 tools/parity/probes/input-probe.py
  tools/parity/probes/input-lightning-bolts.j tools/parity/probes/input-lightning-bolts.txt --stock
  DIR/lightning-bolts.w3x`; the spells take the same map, `input-lightning-ground.j` the stock one.
- `python3 tools/oww.py parity bolt-cut --stock "$PWD/build/gen.w3x"`, likewise `chain-jumps`, `chain-reach` and
  `chain-sight`, on the [empty map](creep-opening-spells.md#which-enemies-each-spell-wants): Lost Temple's ground hides
  some of the units.

## Open

- Whether an arrow ability (Searing Arrows, Black Arrow) or Lightning Attack wins on a unit that has both.
