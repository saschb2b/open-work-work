# Wave spell timing

When the waves of the channelled area spells land and how long their caster channels. The thinkers are in
`games/warcraft-3/game/skills/s_area_spell.c` (Blizzard, Rain of Fire, Starfall, Tranquility, Death and Decay),
`s_requested_abilities.c` (Earthquake, Bladestorm), `s_monsoon.c` and `s_volcano.c`; the tests are
`games/warcraft-3/game/tests/t_wave_spell_timing.c`
(`python3 tools/oww.py test wc3-engine 'wc3_wave_spell_timing.*'`).

## Blizzard and Rain of Fire

Both read one field family of `Units\AbilityMetaData.slk`, `Hbz1`..`Hbz6`, used by `AHbz`, `ACbz`, `ANrf` and
`ACrf`; their labels come from `UI\WorldEditStrings.txt`:

| Field | Label | `AHbz` 1/2/3 | `ACbz` | `ANrf` 1/2/3 | `ACrf` |
|---|---|---|---|---|---|
| `DataA` | Number of Waves | 6/8/10 | 6 | 6/8/10 | 6 |
| `DataB` | Damage | 30/40/50 | 15 | 25/30/35 | 25 |
| `DataC` | Number of Shards | 6/7/10 | 6 | 6/7/10 | 6 |
| `DataD` | Building Reduction | 0.5 | 0.5 | 0.5 | 0.5 |
| `DataE` | Damage Per Second | 0 | 0 | 5/10/15 | 0 |
| `DataF` | Maximum Damage per Wave | 150/200/250 | - | 125/150/175 | - |
| `Cast` | Casting Time | 1 | 1 | 1 | 1 |
| `Dur`, `HeroDur` | Duration | 0 | 0 | 3 | 0 |
| `Cool` | Cooldown | 6 | 12 | 8 | 12 |

What is data and what is inferred:

- **Data:** every row of the family authors `Cast` 1, and no other field of these rows names a time between waves.
  Reign of Chaos 1.0's `AHbz` had `Cast` 0 and `Dur` 1; later data moved that one second to `Cast` and set `Dur` to
  0 (the `BZ_COMPAT_WORKAROUNDS` branch of `AbilityBlizzard` still reads `Dur` when `Cast` is 0).
- **Data:** `ANrf`'s `Dur` 3 is each wave's burn: its tooltip in `Units\NeutralAbilityStrings.txt` says a wave deals
  "`<ANrf,DataE1>` damage per second for `<ANrf,Dur1>` seconds", and the creep `ACrf`, which has no burn, has no `Dur`.
- **Inferred from the data:** `Cast` is the interval between waves and the channel lasts waves x `Cast`. This gives a
  level 1 Blizzard six waves over six seconds, level 2 eight and level 3 ten, which is the established retail
  behavior (one wave per second). No retail capture of the timing is recorded in these docs.
- **Measured (1.29.2):** a wave's shards or meteors fall first and their damage lands when they hit, 0.9 s after the
  EFFECT for both spells (`tools/parity/probes/hero-effects-human.j` and `hero-effects-neutral1.j`): `WAVE_FALL_MS`.
  The engine used Warsmash's 0.8 s until December 2026, one frame short once the cast's EFFECT moved a frame earlier.
- **Measured (1.29.2):** a unit carries one Rain of Fire burn, which each wave that hits it renews. It ticks
  `DataE` with the wave and then once a second until `Dur` - 1 s after the last wave: waves + `Dur` - 1 ticks (8 at
  level 1, 10 at level 2: 190 and 340 to a Footman with 0 armor). `BNrd` (BuffID's first, the burn's flame art) stays
  until `Dur` after the last wave, `BNrf` (the second) one interval after it.

The engine schedules wave k's shards at k x `Cast` after the channel began, its damage 0.9 s after them (never more
than one interval: a custom row with `Cast` under 0.9 s lands each wave as the next one's shards fall), and releases
the caster at waves x `Cast`, once the last wave has landed. Deadlines are absolute, so frame timing never stretches
the channel. Rain of Fire's waves run through the same scheduler (`area_wave_step` in `s_area_spell.c`), so its
meteors fall for the same 0.9 s. Its burn is one thinker per unit (`rain_of_fire_burn`), renewed by each hit. Breaking
the channel (an order, a stun, death) stops further waves: shards already falling do not land, while Rain of Fire's
landed burns run on.

Before December 2026 Blizzard waited `Cast` before its first shards and a full `Cast` after each impact: 1.8 s a
wave, about 12 s for six, so a Blizzard channelled twice as long as its data says and did half its damage per
second. Rain of Fire divided `Dur` by the waves: six waves 0.5 s apart in three seconds. Until December 2026 its
waves also hit at the EFFECT, and each wave started a burn of its own, three ticks from one second after it: 18
ticks at level 1, 240 damage where 1.29.2 deals 190, and neither buff (#1821; `wc3_rain_of_fire_burn.*`). Players' and computers'
casts share these thinkers (`ai-spell-casting.md`).

## Bladestorm

Bladestorm (`AOww`) is not channelled, but it deals its damage in ticks. Its `DataA` is damage per second, and
1.29.2 splits it into five ticks a second of `DataA` / 5 (22 at level 1). The first tick lands 0.2 s after the cast
and the last on the expiry. For a Footman (`Dur` 7) that is 0.20 ... 7.00, 35 hits for 770, measured by
`tools/parity/probes/hero-effects-orc.j` (round Bladestorm). The row has no interval cell, so the 0.2 s is
`BLADESTORM_TICK_MS` beside `whirlwind_think`. Until December 2026 the engine dealt the whole `DataA` at the cast
and then once a second, 7 hits from 0.0 to 6.1 (#1789; `wc3_bladestorm_ticks.*`).

## Tranquility

Tranquility (`AEtq`, `s_tranquility.c`) has no pulses. Its row's buff `AEtr` raises the life regeneration of the unit that
carries it by `DataA` / `DataB` a second, 0.8 life in each 0.02 s at the stock 40 and 1. Measured in 1.29.2 with
`tools/parity/probes/heal-steps.j` and `tranquility-area.j`:

- **The beat.** The spell looks for units at its EFFECT and every 0.5 s after it, whatever `DataB` is. A Knight put in or
  out between two beats is healed, or no longer healed, from the next one on.
- **Whom.** Every unit of the target list whose collision circle reaches into `Area`: a spell-immune, a mechanical, an
  invulnerable and a paused one too, and those of Neutral Passive and of a passive player. No building, ward or hidden
  unit. `DataC` (Building Reduction) changed nothing, because the stock list names no building.
- **How much.** It adds to a Healing Ward and to the unit's own regeneration. Two Tranquilities give what one gives, and
  when one is stopped the other goes on without a gap. A banished unit gets 1.66 times as much.
- **The end.** Buff and heal end with the channel: at its last moment, at a stop and at the caster's death.
  `UnitRemoveBuffs` leaves the buff on. `UnitRemoveAbility` takes it off, and 1.29.2 does not heal that unit again; here the
  next beat lays it once more.

Until December 2026 the engine gave `DataA` at the EFFECT and every `DataB` seconds after, 79 life two seconds after the
order where 1.29.2 gives 51, and passed spell-immune units by (#3129). Tests: `wc3_tranquility.*`.

## The other wave spells

The engine uses these pulse schedules for the stock rows.

| Spell | Interval | Channel | Engine |
|---|---|---|---|
| Starfall `AEsf` | `DataB` Damage Interval (1.5) | `Dur` 45 | a wave at EFFECT, then every interval, for 30 waves in 45 s |
| Tranquility `AEtq` | none: `DataA` / `DataB` life a second | `HeroDur` 15 | [its own section](#tranquility) |
| Death and Decay `AUdd`, `SNdd` | none in the row: 1 s, from the `Udd1` label "Max Life Drained per Second (%)" | `HeroDur` 35 | a pulse at the cast, then every second; the end is checked before the pulse, so none falls at 35 s |
| Earthquake `AOeq` | none in the row: 1 s, from the `Oeq2` label "Damage per Second to Buildings", after `DataA` Effect Delay (0.5) | `Dur` 25 | the end is checked before the pulse: 25 pulses in 25 s (`EARTHQUAKE_PULSE_MS`) |
| Monsoon `ANmo` | `DataB` Damage Interval (1.5) | `Dur` 12/15 | absolute deadlines from the cast to `Dur` |
| Volcano `ANvc` | `DataC` Wave Interval (5) | `DataB` Wave Count (8) waves | a wave at the cast, then every interval; ends with the last (35 s, as its tooltip says) |

Death and Decay's `DataB` is Building Reduction (`Udd2`, 1 in the stock row): a building takes `DataA` x max life x
`DataB` a pulse, a unit or a tree `DataA` x max life. Until December 2026 the engine read `DataB` as the pulse
interval (one second only because the stock reduction is 1) and reduced nothing. The reduction is read from the row
at each pulse, so no saved field changed meaning.

Death and Decay hits every side: its tooltip says it "damages everything in its area of effect" and its target list
(`air,ground,structure,ward`) names none, so allies and neutrals take the pulse as enemies do (through
`S_SpellAllowsTarget`, like Blizzard). Until December 2026 only enemies were hit.

**The Lich takes his own Death and Decay, and a hero takes 70%** (#1803). Measured with
`tools/parity/probes/hero-effects-undead.j`, round "Death And Decay" (Lich level 6, level 1, 2000-life units of 0
armor): a Footman, a Siege Engine, a magic-immune Footman, a Gryphon and a Scout Tower took 80 a tick (4%), an
Archmage 56, and the Lich himself 25.9 (4% of 925 x 0.7) until he died at 24.2 s, which ended the channel without
`FINISH`. So the pulse pierces spell immunity but goes through the armor table's spell multiplier
(`G_AttackTypeDamageMultiplier(ATK_SPELLS, ...)`, Hero 0.70); the engine spared the caster and gave a hero the full
4%. Test: `t_death_and_decay_everyone.c`.

**The `BUdd` marker follows area membership** (#1803, #1786). Retail 1.29.2 first exposed it just after
`SPELL_EFFECT`, including on the caster, structures, and spell-immune units in range. A Footman moved out at
1.150 s and lost the marker at the 1.410 s poll. Moved back at 1.550 s, it regained the marker at the 1.910 s
poll. Stop at 2.450 s cleared it by the 2.460 s poll. The channel thinker applies the authored marker at effect,
updates membership every half second, and clears its own markers when the channel ends. Each instance uses the
status source already persisted in saves, so ending an overlapping cast preserves the other's markers.
Test: `t_death_and_decay_marker.c`.

Damage has its own timing. In two identical target clusters ordered at 5.000 s, 1.29.2 first dealt damage
at 5.435–6.408 s, depending on the victim. The first damage follows entry by about 0.01–1.01 s. Each
subsequent hit advances that recipient's deadline by exactly one second. Tree damage and area art
stay on the original one-second area clock.

For both spells, `tools/parity/probes/channel-lethal-callback.j` kills the caster inside the first
Footman's damage callback. With two Footmen in range, both engines recorded one hit, one ENDCAST and
no FINISH per cast. `S_AreaChannelContinues` checks the thinker, owner and cast serial before
an individual hit and after a damage callback that could invalidate later work such as hit art
or the next tree. The channel end is exclusive.

**Starfall pierces spell immunity** (#1815). `tools/parity/probes/hero-effects-nelf.j`, round "Starfall" (level 1,
2000-life units of 0 armor): a magic-immune Footman (`hfoo` + `ACmi`) took 28 to 30 stars of 50 as the plain Footman
did, and an Archmage took 35 a star (the armor table's Hero 0.70). `starfall_strike` deals each star through
`S_SpellDamageUltimate(..., false)` and keeps Starfall's `DataC` building reduction in floating point. A Scout
Tower takes 50 × 0.35 = 17.5 per hit in both its health and its damage callback. Tests:
`t_starfall_spell_immune.c`, `t_starfall_building_damage.c`.

In two matching groups of stationary targets, both casts reached EFFECT at 3.500 s. Retail first-hit times
ranged from 5.127 to 6.564 s. The full-channel Footman's first three hits were 5.127, 6.621 and 8.752 s. The
immune Footman's were 5.843, 6.681 and 8.047 s. The changing intervals rule out a single shared phase or fixed
per-target offset. Retail landed 26–29 hits per target in the full group and 1–2 in the group stopped at
7.250 s, with no hits after either channel ended.

**Independent recipient clocks** (#1803, #1815). Run
`python3 tools/oww.py parity tools/parity/probes/channel-intervals.j --record --timeout 112`.
Group hit rows by unit, subtract the same caster's EFFECT from the first hit and take successive
differences for all later hits. Compare these distributions across engines. A row-by-row diff will
also report differences in the random draws and the relative order of independent targets.

| 64 stationary targets per spell | Previous | Current | Retail 1.29.2 |
|---|---:|---:|---:|
| Death and Decay first hit after EFFECT, s | 0 | 0.038–1.000 | 0.031–1.000 |
| Death and Decay intervals of one second within 0.1 ms | 1,600 | 1,600 | 1,600 |
| Starfall hits in 45 s | 1,920 | 1,750 | 1,738 |
| Starfall hits per recipient | 30 | 24–30 | 25–30 |
| Starfall mean interval, s | 1.500 | 1.591 | 1.610 |
| Starfall interval standard deviation, s | 0 | 0.408 | 0.396 |

The 1,674 retail intervals between stars span 0.612–2.575 s with a triangular distribution
centred near 1.6 s. To vary the authored interval, add `--import war3map.w3a=FILE` with
an original-object override for `AEsf`, field `Esf2`, type unreal (2), level 1, data column 2.
Type real (1) gave identical retail results for both settings and is an invalid control.
The same 64-target recording with each override gave these results.

| Authored interval | Current mean | Retail mean | Current hits | Retail hits |
|---|---:|---:|---:|---:|
| 0.5 s | 0.718 s | 0.724 s | 3,922 | 3,893 |
| 3.0 s | 3.092 s | 3.092 s | 881 | 888 |

`s_channel_pulse.c` models the measured spread using independent uniform draws in seconds.
Each interval is `0.1 + max(0, Esf2 - U) + V`, with an extra uniform second of spread on
entry. The first-hit and interval distributions constrain this model. Retail's exact random
number sequence is unknown. A single draw seeds the cast's saved `variation` and later hits
use that state, independently of area art. Each target has a private, non-networked
`S_SpellIdentityThinker` recording its next hit. The frame hit clock orders those deadlines
relative to script timers. The area scan keeps existing deadlines and retires lost contacts.
Targets teleported away at 3.050 s still took pending hits until the 3.400 s Decay and
3.500 s Starfall scans. Moving at 3.550 s shifted those cutoffs by half a second.
Removing a target or ending the spell invalidates pending hits immediately.

The re-entry control for #1803 and #1815 runs with
`python3 tools/oww.py parity tools/parity/probes/channel-return.j --record --timeout 70`.
The comparison currently reports differences. Each cast has two paused, disarmed Footmen
150 units from the caster. In one cast of each pair the eastern Footman leaves on the first
50 ms poll after its first hit, spends 1.75 s outside and returns. Its partner stays in range.
The other cast leaves both in place. Times are seconds on the probe clock, with orders at
1.000, Death and Decay EFFECT at 1.400, Starfall EFFECT at 1.500 and Stop at 11.000.
Each seed reproduced twice on 1.29.2. For the other run change `SetRandomSeed(846)` to
`SetRandomSeed(135)` in a scratch copy.

| Spell and moving target | Seed | First hit | Out | Back | Next two hits |
| --- | ---: | ---: | ---: | ---: | ---: |
| Death and Decay 7 | 846 | 1.855 | 1.900 | 3.650 | 4.028, 5.028 |
| Death and Decay 7 | 135 | 1.587 | 1.600 | 3.350 | 3.800, 4.800 |
| Starfall 3 | 846 | 3.799 | 3.800 | 5.550 | 7.869, 9.839 |
| Starfall 3 | 135 | 3.671 | 3.700 | 5.450 | 7.083, 7.993 |

Death and Decay lost `BUdd` outside and resumed with a different fractional second.
Its stationary partner kept hitting at exactly one-second intervals. Starfall also varied
on the stationary partner (seed 846 gave 3.354, 5.282, 7.418). Neither returning unit
took damage during that absence. In the native seed 846 run the returning Death and Decay
target took damage at 2.289 s, left at 2.300 s, returned at 4.050 s and took damage at
4.458, 5.458 and 6.458 s. The returning Starfall target took hits at 6.960, 8.425 and
9.992 s after coming back at 5.450 s.

Earthquake's second is not a field either, but its `DataB` label and tooltip ("`<AOeq,DataB1>` damage per second to
buildings ... Lasts `<AOeq,Dur1>` seconds") give it, as `Udd1` does Death and Decay's; the engine already pulsed so,
and `earthquake_pulses_once_a_second_after_its_delay` holds it.
