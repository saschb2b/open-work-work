# Corpses A Script Makes

`CreateCorpse`, `UnitSuspendDecay`, Blizzard.j's corpse functions and the decay event, as measured in 1.29.2
([#3074](https://github.com/saschb2b/open-work-work/issues/3074)). How a killed unit decays is in
[Corpse mechanics](corpse-mechanics.md).

`CreateCorpse` returned null here, `UnitSuspendDecay` did nothing and `EVENT_PLAYER_UNIT_DECAY` never came.

## Measured in 1.29.2

Probes on Lost Temple, two runs each, with the decay times of `create-corpse-misc.txt` (flesh 4 s, bones 10, buildings
7, Heroes 6):

| Probe in `tools/parity/probes/` | Shows |
|---|---|
| `create-corpse.j` | what each type gives, where the corpse lies, how long it lasts, Blizzard.j's permanent corpses |
| `suspend-decay.j` | suspending and resuming in each phase, `ReviveHero` and Resurrection on such a corpse |
| `corpse-raise.j` | Raise Dead on such a corpse, and which corpses raise the decay event |
| `grave-corpses.j` | the corpses of a Graveyard and of Exhume Corpses |
| `input-corpses.j` | what they look like |

### CreateCorpse

- It answers null for a type without the decay bit in its Death Type (Flying Machine, Skeleton, Wisp) and for an id no
  unit has.
- The corpse belongs to the player, faces the asked way and lies where `CreateUnit` would put the unit: beside a living
  unit or a Farm, on top of another corpse, a building on its grid.
- It has no life, no order and no shadow, uses no food and raises no death event. A region's filter sees it alive, its
  enter action dead.
- A type with the raise bit starts as flesh and lasts `DecayTime` + `BoneDecayTime`. A Demolisher is bones at once, a
  Farm lasts `StructureDecayTime`.
- A Hero's corpse lasts `BoneDecayTime` and is removed. It does not dissipate and no Altar offers it. `ReviveHero` brings
  it back at level 1 with full life.
- A Hero's corpse is drawn standing, with its Stand clips in a loop, and has no Hero button. A killed Hero is hidden once
  he has dissipated and keeps his button.
- Raise Dead and Resurrection take it at once.
- A point outside the map moves to the world's edge: onto the lower bound, or 32 inside the upper one. `CreateUnit` does
  the same.

### UnitSuspendDecay

| Call | Result |
|---|---|
| `true` on a corpse, flesh or bones | it stays until it is told to go on; it can still be raised |
| `false` on any corpse | its bones' time starts anew from that moment, also when it was still flesh or was never suspended |
| either on a living unit, one whose death still plays, or a Hero that dissipates | nothing |

`CreatePermanentCorpseLocBJ` relies on the last row: it waits 8 s (`bj_CORPSE_MAX_DEATH_TIME`) before it suspends.

### The decay event

`EVENT_PLAYER_UNIT_DECAY` and `EVENT_UNIT_DECAY` come when the flesh phase starts: at the end of a killed unit's death
time (3.0 s for a Footman), or inside `CreateCorpse`, before it returns. `GetDecayingUnit` is the trigger unit. A
Demolisher, a Farm, a Hero and a corpse of Exhume Corpses raise none.

### A Graveyard's corpses

A Graveyard's and a Meat Wagon's corpses belong to Neutral Passive. The Graveyard lays its first one when it is finished
and the next every 15 s, up to five, on a ring of 250 from its centre: at 90 degrees, then each 72 further clockwise (the
fourth and fifth of the probe found their spot taken and lie beside it). They do not decay while it stands. When it falls
they all begin as flesh, with the decay event. Ours belong to the building's player, decay from the start and come 15 s
late ([#3076](https://github.com/saschb2b/open-work-work/issues/3076)).

## The engine

`units/corpse_decay.c` owns every phase of a corpse. `G_CreateCorpse` places the unit with `unit_place`, the spawn it
shares with `CreateUnit`, and `G_LayCorpse` turns it into a corpse; a Graveyard and Exhume Corpses use `G_LayCorpse`
too. `AI_CORPSE_SUSPENDED` in `edict_t.aiflags` holds a phase's clock like a consumer's reservation does, and each new
decay clears it. `unit_move_hero_corpse` is the bones' time of a Hero's corpse: it plays the Stand clips where a model without
a Decay clip is otherwise hidden. Both are in the [save](save-load.md) since version 301.

Still different: a corpse laid on a Farm's centre moves to (80, -80) from it here and to (-48, -80) in 1.29.2, the free-spot
search `CreateUnit` uses too. The bones have a dark red fringe here
([#3167](https://github.com/saschb2b/open-work-work/issues/3167)).

Tests: `wc3_create_corpse.*`, `wc3_suspend_decay.*`, `wc3_decay_event.*`.
