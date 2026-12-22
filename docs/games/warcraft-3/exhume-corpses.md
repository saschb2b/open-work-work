# Exhume Corpses

## Contract

`Aexh` is TFT-only `CAbilityExhume` (parent `AAsm`). OpenWarcraft3 names the
procedure `CAbilityExhumeCorpses`. There are no `code=` aliases.

ROC `AbilityData.slk` has no `Aexh` row (`AbilityData: not found`).

The Meat Wagon carries the passive `Aexh` before the research is complete, but
its producer is gated by the player's `Ruex` Exhume Corpses research. The
command card shows its disabled passive indicator while that research is
available; the producer starts only after the research is completed. Every
`Dur` seconds the wagon generates one corpse of
the authored `UnitID` type, up to `DataA` corpses owned by that wagon. Stock TFT
ubertip: "Generates a corpse within the Meat Wagon every \<Aexh,Dur1\> seconds."

## Authoritative Fields

| Field | Stock Aexh L1 | Runtime meaning |
| --- | ---: | --- |
| `Dur` | `15` | seconds between corpse spawns (`S_SpellDuration`) |
| `DataA` | `5` | max corpses this wagon may keep (same shape as `Agyd`) |
| `UnitID` | `ugho` | corpse unit rawcode (`S_SpellUnitId`); Ghoul, not Crypt Fiend |
| `HeroDur` / `Cost` / `Cool` / `Rng` / `BuffID` | empty/0 | unused |

Wiki text that says "Crypt Fiend" is wrong for stock `AbilityData`; Neoseeker and
the SLK agree on Ghoul (`ugho`). AbilityMetaData / ubertip / brief beat wiki.

`Agyd` (Graveyard Create Corpse) shares DataA=5 + UnitID=ugho and uses `Cool=15`
as its interval; `DataB`/`Gyd2` supplies the gravestone/spawn radius while `DataC`/`Gyd3`
supplies the nearby-corpse count radius. Open Work Work implements that producer through the
shared corpse lifecycle. Exhume stores its interval in `Dur` instead.

## Meat Wagon cargo

Retail places exhumed corpses inside Meat Wagon cargo (`Amel` / `Amed` / `Amtc`).
They belong to Neutral Passive, whoever owns the wagon ([load events](load-events.md#load-events)).
Open Work Work now stores the actual dead edict in the authored eight-slot `Sch2` cargo
hold, suspending its decay state. `Amtc` is corpse-only storage: it contributes corpse capacity
but does not qualify the Meat Wagon for ordinary living-unit Load or Smart/right-click boarding.
`Amel` Get Corpse and `Amed` Drop All Corpses are casts ([below](#the-wagons-orders)). Because stock `Amel` does not
author a friend/player ownership token, eligible enemy corpses are not rejected by a hard-coded owner check. The
`DataA=5` Exhume limit remains independent of
the eight-slot transport capacity, so Exhume stops at the authored five matching
corpses. Stored corpse identity remains on the hidden edict, while its effective gameplay
position follows the current Wagon position for corpse-consuming abilities. Raise Dead and
Cannibalize consume the stored edict directly; `Amed` unloads it through the shared cargo
placement path. A corpse already in its bone/remains phase restarts `BoneDecayTime` when
unloaded rather than resuming the frozen remainder. See [Corpse Lifecycle, Cannibalize,
and Raise Dead](corpse-mechanics.md).

## The Wagons Orders

1.29.2's wagon casts both, with its cast point (0.5 s) and backswing (0.51 s), their
[spell events](spell-cast-phases.md#trigger-events) and an order that lasts as long. Ours refused `loadcorpse`, did
nothing on `unloadallcorpses`, and its buttons loaded and dropped at once without an event
([#3215](https://github.com/saschb2b/open-work-work/issues/3215)). Measured with `corpse-orders.j`,
`corpse-orders-late.j`, `corpse-orders-reach.j` and `input-corpse-buttons.j` in `tools/parity/probes/`.

| Order | What 1.29.2 does |
| --- | --- |
| `loadcorpse` (852050) at a corpse | target event, then Amel's cast. It walks until the edges are 100 apart (`Rng1`). The corpse is aboard at EFFECT, its [loaded event](load-events.md#load-events) inside |
| `loadcorpseinstant` (852053) at a corpse | the same under its own id |
| `loadcorpseinstant` without a target, and the Get Corpse button | an event without a target, then the cast at the nearest corpse. No cursor opens |
| 852051, 852052, and a right click on the Get Corpse button | the autocast on or off, with an event under that id |
| the autocast | orders itself `loadcorpse` at the nearest corpse, one after the other. Only an idle wagon does: on an ordered attack it left one 280 away alone |
| `unloadallcorpses` (852054), and the Drop All Corpses button | event without a target, then Amed's cast. The first corpse is out at EFFECT, one more every 0.5 s (the hold's `Dur`). An empty wagon casts it too |
| `unload` (852047) at a corpse aboard | target event, no spell. That corpse is out on the next step |

- The button and the autocast look as far as the wagon's acquisition range (1150) between the edges, and only at what
  its player sees. 1100 and 1200 between the centres were in reach, 1260 and 1300 were not.
- Amel's events name the corpse. Only `loadcorpse` from a script or player names its place too. Amed's name nobody, unlike
  other spells without a target.
- An order during Amed's cast ends the unloading, with ENDCAST alone. Afterwards a `stop` does, but a wagon told to `move`
  still lets the rest out on its way. Killing the wagon lets them all out.
- A second `unloadallcorpses` during the cast answers true, raises nothing and changes nothing.
- Refused, without an event: `loadcorpse` without a target, at a point, at a living unit, on a full wagon, and at a
  Footman dead for 2 s, whose [death time](corpse-mechanics.md#decay-timing) is 3 s. One dead for 3.5 s was taken.
- `smart` at a corpse is refused, and a right click on one walks there.
- The card shows Drop All Corpses only while a corpse is aboard.

`skills/s_corpse_orders.c` has the two procedures on the shared cast path (`s_spell.c`), the search
(`corpse_nearest`) and the thinker that lets the corpses out (`corpse_drop_think`, saved since version 314). The hold
stays in `s_cargo.c`.

Still different: a cast's ENDCAST after a cutting order comes a frame late, as for
[every spell](spell-cast-phases.md#not-yet-modelled), and 1.29.2 sets each corpse down on a side of its own, 70 to 90
from the wagon's centre, where ours always takes the same one.

```sh
python3 tools/oww.py test wc3-engine 'wc3_corpse_orders.*'
python3 tools/oww.py parity corpse-orders
python3 tools/oww.py parity corpse-orders-late
python3 tools/oww.py parity corpse-orders-reach
```

## Runtime Ownership

```text
AbilityData.slk (Aexh)
  -> Dur, DataA, UnitID
CAbilityExhumeCorpses (AB_PASSIVE | AB_UPDATE)
  -> A_UPDATE arms a classless thinker on units that have Aexh and researched Ruex
exhume_think / G_RunEntities
  -> if under DataA cap: SP_SpawnAtLocationNoBirth(UnitID), mark dead, load into Sch2
  -> next pulse after Dur seconds
```

## Diagnostic Workflow

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw Aexh
```

## Verification

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.exhume*'
```
