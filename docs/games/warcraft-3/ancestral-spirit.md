# Ancestral Spirit

## Contract

`Aast` is the TFT Spirit Walker ability Ancestral Spirit. The TFT class registry maps it to
`CAbilityAncestralSpirit` with parent `AAcs` (`CAbilityClosestTargetSpell`). Casting is implicit:
the player's command selects the nearest eligible corpse without entering unit-target mode.

An eligible corpse is:

- the original edict for a unit that completed the authoritative death transition (`SVF_DEADMONSTER` plus zero health) with rawcode `otau` (Tauren), `ospm` (ethereal Spirit Walker), or `ospw` (corporeal Spirit Walker);
- an ordinary non-Hero unit;
- owned by the caster's player; and
- within the authored cast range.

The `player` target token means same owner, not any passive ally. An allied player's Tauren corpse
is therefore ineligible even when `ALLIANCE_PASSIVE` is set. A successful cast revives the original
edict, preserving its JASS handle, owner, rawcode, and spawn identity. It clears corpse/death state,
restores food accounting, returns the unit to its stand move, relinks it, and restores
`DataA * maxHealth` hit points and `DataB * maxMana` mana. The revived unit is no longer a corpse and cannot be selected by a
subsequent cast.

On successful revival, `Aast` plays its authored `ReincarnationTarget.mdl`
target art using the Death flare sequence used by the Elder Sage's
Reincarnation return. This is presentation only and does not change the
restored unit state.

In 1.29.2 the AI measures to the edge of the corpse (#581). At 350 range a Walker with collision
32 ordered and raised a Tauren with collision 48 at 398 centre distance, but did nothing at 399.
Swapping the two collision sizes moved the cutoff to 382 and 383. The immediate command searches by
centre distance. For a scripted target order, the approach accounts for both collision radii.

The AI checks every two seconds from spawn or unpause, including during an attack windup.
With four food spare, a Walker that started attacking at 1.870 s issued immediate order 852490
at 2.000 and started a new swing at 2.260. The next attempts came at 4.000 and 6.000.
With enough food it issued both the immediate and corpse orders at 2.000. The effect followed
at 2.680 facing the corpse and at 2.800 after turning away from the enemy. The AI passes the
corpse to the cast thinker so the turn and cast point run against the ordered target.

## Orders

1.29.2's data names no `Order` for `Aast` (`OrcAbilityFunc.txt` has none), and its stock orders are
`ancestralspirit` (852490, immediate) and `ancestralspirittarget` (852491, at a corpse). OWW binds
`ancestralspirit` to `Aast` in the order table (`units/g_orders.c`) and leaves `ancestralspirittarget`
unbound: the procedure takes it itself in `A_ISSUED_TARGET_ORDER` and casts at the corpse through
`S_IssueAimedSpell`. A unit-target `ancestralspirit` therefore stays refused, as in 1.29.2.

`ancestralspirittarget` is 21 bytes, one more than the old `UNIT_ORDER_NAME_SIZE` of 20, so every
target order by that name was refused before the order code looked at it. The name buffer is 24 bytes
since save version 259.

What 1.29.2 did (`tools/parity/probes/ancestral-spirit-orders.j`, (4)LostTemple, a Walker beside a
Tauren killed at 0.5 s):

| Order | 1.29.2 | OWW |
|---|---|---|
| Immediate `ancestralspirit`, corpse 200 away | issued order 852490, then target order 852490 on the corpse | both events before channel, one cast |
| Target `ancestralspirit` at the corpse | refused | refused |
| Target `ancestralspirittarget`, corpse 200 away | taken, Tauren alive 0.9 s later | the same |
| Target `ancestralspirittarget`, corpse 700 away | walks 275, raises at 1.8 s | walks 275, raises at 1.8 s |
| Any of them with food 15 of 0 | refused | refused |
| `ancestralspirittarget` at (592, -816), where the map pushed both units apart | refused in fog | refused in fog |

Run `python3 tools/oww.py parity tools/parity/probes/spirit-edge.j --record` on Lost Temple.
At 4.1 s the Walker at (336, -720) cannot see the ground under its own dead Tauren (#2251).
Both engines refuse the order and accept it at 5.5 s after a fog modifier reveals the same position.
The usual entity check grants owners visibility, so the aimed order checks `G_FowPointIsVisible`
before dispatch. The immediate order and AI selection use separate paths.

The east-facing controls isolate the approach from turning (#2249). At 430 centre distance neither
engine walked. At 450 and 700, 1.29.2 walked 24.297 and 275.354, consistent with 3 and 34 movement
updates at 270 units/s and 30 ms per update. OWW walked 27 and 270 in 100 ms steps. In scene 3 of
`ancestral-spirit-orders.j`, the north-facing Walker's initial turn left it just short after ten
steps, so it took an eleventh and walked 296. `S_SpellCorpseReach` reads the pending spell's range
and both radii. Move counts the movement updates in each frame and caps travel at the first update
that can reach the corpse. The cast thinker still checks the actual distance after steering.

The two straight approaches now travel 24.300 and 275.400. Scene 3 raises at 5.9 s after the 4.1 s
order in both engines. Intermediate positions still differ during turns. On the two displaced
diagonal controls the X advances are 40.473 and 94.955 versus retail's 45.143 and 93.333.

Food: a raise needs the Tauren's `foodUsed` free under the cap, unless its `nofood` is set
(`S_AncestralSpiritFits`, used by the order, the cast and the AI). Without it every order is refused
and no mana is spent.

## Authoritative Data

`War3x.mpq:Units/AbilityData.slk` contains the active `Aast` row. `War3.mpq` has no `Aast` row, so the
ability is TFT-only even though some installed ROC-local string tables also contain its text.

| Field | TFT value | Runtime meaning |
| --- | ---: | --- |
| `targs1` | `ground,player,dead` | dead ground unit owned by the caster |
| `Rng1` | `350` | closest-corpse search radius |
| `Cost1` | `250` | mana committed only after a corpse validates |
| `Cool1` | `30` | cooldown committed only after validation |
| `DataA1` | `1` | fraction of maximum health restored |
| `DataB1` | `0.25` | fraction of maximum mana restored to the revived unit |

`Units/AbilityStrings/War3x/OrcAbilityStrings.txt` confirms the visible rule: “Raises a fallen
non-Hero Tauren from the dead” and restores `<Aast,DataA1,%>%` of its hit points.

The raw archive row can be inspected without extracting the MPQ:

```sh
build/bin/mpqtool -mpq 'data/Warcraft III/War3x.mpq' cat 'Units/AbilityData.slk' \
  | awk -F';' 'BEGIN{y=0} {for(i=1;i<=NF;i++) if($i ~ /^Y[0-9]+$/) y=substr($i,2)} y==1 || y==166 {print}'
```

## Runtime Ownership

`CAbilityAncestralSpirit` in `skills/s_orc_abilities.c` owns target eligibility and closest-target
selection. It delegates shared command, mana, cooldown, and spell-event behavior to
`CAbilitySimpleSpell` through the validated-spell procedure contract.

`G_ReviveCorpse` in `m_unit.c` owns the reusable ordinary-corpse state transition. Resurrection uses
the same mechanism at full health. Hero revival remains separate: Hero corpses proceed through the
Altar lifecycle and are never eligible for either ordinary corpse path.

## Verification

The in-engine `wc3_spell.ancestral_spirit_revives_nearest_owned_nonhero_tauren` test drives
`S_CastNoTargetSpell` with a synthetic `Aast` SLK row whose nontrivial `DataA=0.4` proves the health
fraction is data-driven and `DataB` mana restoration is verified. It covers nearest selection, same-edict and owner preservation, food reactivation,
reuse prevention, and rejection of health-only pseudo-corpses, living, Hero, non-Tauren, allied, and
out-of-range units in both ROC and TFT fixture runs. It also verifies the
Reincarnation return model and Death sequence on the revived Tauren:

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.ancestral_spirit_revives_nearest_owned_nonhero_tauren'
```

The script orders, the food refusal and the saved 21-byte order name are covered by
`games/warcraft-3/game/tests/t_ancestral_spirit_order.c`:

```sh
python3 tools/oww.py test wc3-engine 'wc3_ancestral_spirit_order.*'
```
