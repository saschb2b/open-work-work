# Firelord: Lava Spawn, Incinerate and Volcano

The Firelord and Lava Spawn were introduced after the 1.07 TFT baseline; see
[Warcraft III data version history](data-version-history.md).

## Data source and implementation scope

Active TFT `AbilityData.slk` and the 2026-11-01 read-only Firelord research report
are the numerical contract. The checked-in 2026-10-29 Open Work Work source, with the
pending combined changes and subsequent Tinker/Alchemist patches, is the baseline.
All behavior is owned in the Warcraft III game module; no universal client changes.

## Lava Spawn (`ANlm`)

`DataA=1` summons one of `nlv1`/`nlv2`/`nlv3` for `Dur=70` seconds.
`DataB=5` delays a split after `DataC=15` successful attacks. `DataD=.5`
restores up to half maximum HP on split; `DataE=12` extends timed life;
`DataF=3` limits descendant generations. All values are read from the
ability's learned rank, not hardcoded. Stock data differs from modern patches
that lower the attack threshold. A dedicated **idle/event-driven** controller
entity tracks the successful hit counter and generation and only ticks during a
pending split. It validates unit and caster spawn identities, including across
save/load. The original cast uses `S_SummonAbilityAt` and publishes SUMMON.
Split copies use the same ability-owned creation and collision-safe placement
through `S_SummonAbilityQuietAt`. Retail 1.29.2 counted one original Lava
Spawn event and none as the group grew to two and four (`hero-effects-follow.j`,
#1855). BTLF is the single expiry owner. Each child inherits the
parent's remaining BTLF time plus the authored extension. A split in progress
is cancelled if the parent dies before completion; no phantom child is made.
Attack orders are suspended while splitting; the authoritative hit counter
continues only after the morph timer completes.

The Object Editor establishes the fields, but whether the parent receives an
additive .5 max-HP heal, whether the new unit starts at .5 max HP, attack/stand
locking during the five seconds, exact appearance darkening, and the maximum
interpretation of generation count require retail verification. The current
implementation is an explicit approximation in those details.

## Incinerate (`ANic` passive; `ANia` autocast)

`ANia` has a six-mana attack modifier. It is a toggle/autocast command; its
selected state must be on and the mana payment must succeed for the post-hit
mark and stacking damage to apply. No fallback to free `ANic` is permitted
when an owned `ANia` is disabled. The passive `ANic` path remains available
for maps that author that rawcode instead. The damage mark `BNic` lasts four
seconds, incrementing per landed hit. Delayed death damage uses `DataB/C`
within the inner ring and `DataD/E` within the outer ring, after `DataF`, with
one death explosion even if the victim dies from another source. The status
owns target art. Exact retail mana charge at launch versus impact remains
unverified; the game module currently commits it on confirmed hit.

## Volcano (`ANvc`)

[volcano.md](volcano.md) has the measured rock model (#1833): every `DataC` a centre rock and `DataA` rings of rocks,
each a small blast of `DataE` near it and `DataE` x `DataF` farther, one rock per unit a wave, the channel lasting
`DataB` x `DataC`.

The damage is spell damage that pierces spell immunity (`S_SpellDamageUltimate`, #1833). 1.29.2, measured by
`tools/parity/probes/hero-effects-neutral2.j` (round Volcano): an Archmage took 70 or 35 (`DataE` 100 or its `DataF`
half, times the 0.70 Spells-on-Hero factor), a Footman and a spell-immune Footman 100 or 50, a Scout Tower 200
(`DataD` 2). Whether a unit takes full or half depends on how near its rock lands, not on the unit's kind.

## Testing expectations

Regression scenarios include: attack launch vs actual hit, threshold-1 vs
threshold, kill during split delay, generation limit, timed-life inheritance,
no doubled life expiry, save during a pending split; `ANia` on/off and mana
starvation, `ANic` passive, death chain prevention; Volcano visual count,
no duplicate damage, interrupted channel cleanup and in-flight rock save.
These tests must use synthetic archive fixtures and be run by the user; no
build or local test execution was performed while preparing this change.

## Merge hardening (November 2026)

Volcano retains its created destructable incarnation through a saved channel reference; cleanup must never free a reused edict slot. Lava Spawn replication counts only attacks with accepted post-shield damage. Incinerate marks and pays mana only after the physical hit clears invulnerability, Mana Shield, and Spirit Link gating, but before lethal attack dispatch.
