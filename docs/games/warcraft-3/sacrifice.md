# Undead Sacrifice

A Sacrificial Pit makes a Shade (`ushd`) of an Acolyte. The order comes from either end:

| Ability | Owner | Order | What it does |
|---|---|---|---|
| `Asac` | Sacrificial Pit | `sacrifice` (852205) at an Acolyte | calls the Acolyte |
| `Alam` | Acolyte | `requestsacrifice` (852201) or `smart` at the Pit | walks in and begins the work |

Neither row names the result: 1.29.2 always makes a Shade. The abilities identify the two ends, not the unit types: a
structure with `Asac` and a unit with `Alam` that is no Hero, both alive and of one player.

## Measured in 1.29.2

`tools/parity/probes/sacrifice-order.j` ([#3075](https://github.com/saschb2b/open-work-work/issues/3075)), an Acolyte
400 away from its Pit:

| When | What happens |
|---|---|
| The order | The Pit's order event, then the Acolyte's `requestsacrifice` at the Pit. The Pit has no order afterwards |
| 1.01 s, the Acolyte's middle over the Pit's pathing texture | The Acolyte's CHANNEL and CAST |
| 1.31 s, its `castpt` later | ENDCAST without a FINISH, no order, then the Pit's TRAIN_START of `ushd`. The Acolyte is hidden |
| 16.31 s, the Shade's build time (15 s) | The Shade enters the world, TRAIN_FINISH, then the Acolyte dies by the Pit |
| 19.32 s | The Acolyte's handle is gone |

- The Pit's own `requestsacrifice`, the Acolyte's `sacrifice` and a script's training of `ushd` are refused, and so is
  everything at a Pit that is busy.
- An Acolyte sent elsewhere on the way stays out. With two on the way the first one there wins, the other stands beside
  the Pit.
- `cancel` (851976) at the Pit raises its order event and TRAIN_CANCEL, and the Acolyte stands there again.
- A killed Pit raises only its own death. The Acolyte stands there again.
- An Acolyte killed or removed while it is inside raises the Pit's TRAIN_CANCEL first, then its own death.

Food: the Acolyte keeps its place until it dies, then the Shade takes it. Nobody pays for both.

The Acolyte's button is dark until its player has a finished Pit, by `[Alam] Requires=usap`
([ability research gates](research-and-upgrades.md#ability-research-gates), `input-held-cards.j`,
[#3368](https://github.com/saschb2b/open-work-work/issues/3368)).

## The engine

`skills/s_sacrifice.c` owns both ends. `spell_cast_begin` hands the Pit's order to `S_SacrificeCall`, which ends it and
issues the Acolyte's. The Acolyte uses the shared approach and cast point: `spell_in_reach` asks `S_SacrificeInReach`
on every step. `sacrifice_execute` ends the cast, then queues the Shade at the Pit.

The Shade is an ordinary item of the training queue, with a `sacrifice_t` component that names the Acolyte and its spawn
time. `s_train.c` counts the time down and sends `A_QUEUE_VALIDATE`, `A_QUEUE_COMPLETE` and `A_QUEUE_CANCEL` to the
ability, which shows the Acolyte again or lets it die (`G_SpendUnit`). `A_MOVE_LEAVE` and `A_UNIT_REMOVE` of the
Acolyte cancel the item at once. The component is saved with the pools, its pointer fixed up.

Before, the Pit cast the spell itself at an Acolyte beside it and refused one further off. The training raised no event,
the Acolyte vanished without a death and a script's order to the Acolyte was refused.

## Still different

- The Acolyte's way in: 1.29.2 walks straight at the Pit's middle, ours goes round its corner and arrives up to 0.2 s
  later.
- An Acolyte's `smart` at a damaged Pit takes the Sacrifice before a repair here. That case is unmeasured.
- When the Pit is killed with the Acolyte still on its way, 1.29.2 raises the Acolyte's target order once more.
- The sound and the look of the work are unmeasured, and so are the messages of a refused click except
  `Targetpit`.

## Tests

```sh
python3 tools/oww.py test wc3-engine 'wc3_sacrifice.*'
python3 tools/oww.py test wc3-engine 'wc3_spell.sacrifice*'
```
