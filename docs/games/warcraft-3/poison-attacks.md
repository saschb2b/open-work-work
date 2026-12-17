# Poison Attacks

The poison triple (`Aven` Envenomed Spears, `Apoi` Poison Sting, `Apo2`
Orb of Venom) shares one shape: single level, self `code=`, `DataA`
poison DPS, `DataD`, and a two-token `BuffID` (`Bpoi,Bpsd`, or
`BIpb,BIpd` for the `Apo2` item orb). ROC omits `BuffID`. All three rows
use `CAbilityPoisonAttack` (passive, mirroring `CAbilitySlowPoison`).

## Slow Poison

Dryad Slow Poison (`Aspo`) shares the poison pulse. The owned alias supplies damage,
duration and the movement and attack-speed reductions. The `Bspo` status owns the slow
and its target art. ROC and TFT both define `Aspo` on the Dryad and the `Bspo` target
art in `NightElfAbilityFunc.txt`.

`Aven` is also the `code=` parent of the already-registered `ACvs`
(Venom Spears, creep) row, so registering it repairs `ACvs` dispatch the
way `Anhe`/`ACtc` repair `Anh1`/`ACt2`.

## Mapping

| Poison | BuffID (TFT; ROC omits) | Behavior |
| --- | --- | --- |
| `Aven` | `Bpoi,Bpsd` | native passive, applies `Bpoi` only, `Dur`/`HeroDur` |
| `Apoi` | `Bpoi,Bpsd` | native passive, `Dur`/`HeroDur` |
| `Aspo` | `Bspo,Bssd` | slow and periodic damage, `Dur`/`HeroDur` |
| `Apo2` | `BIpb,BIpd` | held orb item, `Dur`/`HeroDur` |

Retail 1.29.2 reported only `Bpoi` at 6, 8, 10 and 14 seconds on a Footman
attacked by a Wind Rider (#1756, `unit-misc-abilities.j`). A separate control
with two attackers on the same target also reported `Bpoi` alone at every
sample. Stock `Aven` therefore applies the first token of its stock pair.

`S_PoisonOnHit` in `s_status_spells.c` applies the other authored tokens
with their durations from `S_ResolveAttackHit`, checking native
ownership and held poison-orb items (the same poison from both applies
once).

The [tower benchmark](tower-defense.md#tower-benchmark) found that a passive poison missile
fires a zero-damage event before applying the poison and dealing weapon damage. Normal and
instant weapons skip the zero event. All three start the pulse on the next update. Splash,
bounce, artillery and line attacks skip poison even on the intended target. The held `Apo2`
item keeps its one-second initial delay.

The first authored poison buff token owns a deterministic one-second status
pulse. The pulse reads `DataA` from the applying ability row and
retains the applying source for damage attribution. Reapplication by that same
source preserves the existing pulse deadline while refreshing the authored
status lifetime; replacement by another source starts a fresh pulse phase. The
second token remains presentation/status state so a `Bpoi,Bpsd` or
`BIpb,BIpd` pair does not double the authored DPS. If the stored source entity
is no longer valid, the status keeps its authored lifetime but deals no further
damage rather than guessing a different damage owner.

Current status storage still has one slot per buff rawcode, so exact retail
stacking between different attackers that apply the same poison buff remains a
follow-up rather than being guessed here.

## Verification

`wc3_tower_effects.*` checks the first pulse on direct hits, missile refresh, non-stock
damage and slow, and the exclusion of area weapons.

`wc3_spell.poison_dataa_ticks_through_entity_scheduler_and_preserves_same_source_phase`
uses a deliberately non-stock `DataA=7`, applies poison through
`S_ResolveAttackHit()`, drives `G_RunEntity()` rather than the status drain
directly, proves no early pulse, proves the one-second pulse, refreshes from the
same source between pulses, and verifies expiry stops later damage.

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw Aven
make test-wc3-engine WC3_PATTERN='wc3_spell.poison_*'
```
