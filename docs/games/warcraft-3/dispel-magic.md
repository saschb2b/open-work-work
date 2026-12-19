# Dispel Magic / Disenchant / Devour Magic

## Contract

`Adis`, `Adch`, and `Advm` share one registered procedure `CAbilityDispelMagic`
in `s_human_abilities.c`. Each rawcode keeps its own `AbilityData` row through
`abilityitem_t.code`. Do not add a second procedure.

| Rawcode | Archive | Class (TFT) | Parent | `code=` |
| --- | --- | --- | --- | --- |
| `Adis` | ROC + TFT | `CAbilityDispelMagic` | `AAsm` | `Adis` |
| `Adch` | TFT only | `CAbilityDisenchant` | `Adis` | `Adch` |
| `Advm` | TFT only | `CAbilityDevourMagic` | `AAsm` | `Advm` |

`Adch` is Disenchant(old). TFT also authors `Adcn` (Disenchant(new)) with
`code=Adis`, and creep `Adsm` with `code=Adis`. Creep `ACde` has `code=Advm`.
Those aliases are unregistered here; parent owns `s_skills.c`.

### Authored fields

| Field | `Adis` | `Adch` | `Advm` | Meaning |
| --- | ---: | ---: | ---: | --- |
| `Area` | 200 | 200 | 200 | point blast radius |
| `DataA` | 0 | 0 | 50 | Advm: HP heal per buff removed |
| `DataB` | 200 | 300 | 75 | Adis/Adch: summoned damage; Advm: mana heal per buff removed |
| `DataE` | 0 | 0 | 180 | Advm: summoned damage (not DataB) |
| `DataF` | 0 | 0 | 1 | unused here |
| `targs` | air,ground,ward,invu,vuln(,tree TFT) | … + `enemy` | air,ground,ward,invu,vuln,tree | point-area filter not yet applied |

Ubertips:

- Adis/Adch: remove all buffs in area; DataB damage to summoned units.
- Advm: consume magical buffs; each consumed buff heals the caster DataA HP and
  DataB mana; DataE damage to summoned units.

Retail Advm string wording is “each unit that is devoured of magic”. This
implementation heals **per timed buff actually removed**, as required by the
focused tests (non-stock DataA/DataB × two buffs).

### Summoned predicate

`S_UnitIsSummoned` (`s_human_abilities.c`) is the one answer to "is this a summon" for Purge, Dispel Magic,
Devour Magic, Abolish Magic and Control Magic. A unit is a summon when:

- an ability summoned it: `S_SummonAt` and its siblings set `edict->owner` to the summoner, and some set
  `summon_ability`; or
- a script made it one: `UnitAddType(u, UNIT_TYPE_SUMMONED)` or `UnitApplyTimedLife(u, buff, t)`, which both set
  bit `WC3_UNIT_TYPE_SUMMONED` of `script_unit_types` (`UnitRemoveType` clears it).

`S_DispelIsSummoned` adds illusions (`AI_ILLUSION`) and wards for the dispels' damage. Ordinary units take no
summoned damage.

What 1.29.2 did with script-made summons (#1741, `tools/parity/probes/unit-buff-timers-3.j`): a player-1 Water
Elemental made by `CreateUnit`, marked by `UnitAddType` or by a 70 s `UnitApplyTimedLife`, read
`IsUnitType(u, UNIT_TYPE_SUMMONED)` true; Purge took 400 from it, Dispel Magic 200, Abolish Magic 300 and Devour
Magic 180; `IssueTargetOrder(..., "dispel" | "devourmagic" | "controlmagic", elemental)` were all taken. A script's
summons are what most custom maps' summons are.

Dispel Magic (`Adis`) and Devour Magic (`Advm`) are registered `SPELL_TARGET_UNIT_OR_POINT`: an order at a unit
casts on the area around it. Devour Magic's profile names no `Order`, so `devourmagic` is bound to `Advm` in the
order table (`units/g_orders.c`). Unbound, the name refused the point order as well: 1.29.2 casts a script's
`IssuePointOrder(destroyer, "devourmagic", x, y)` at a Footman's point 250 away (#1700, `unit-dispel.j`), and
`t_devour_magic_point_order.c` holds that form. Abolish Magic's autocast leaves a hostile summon alone; only an order
casts it there ([autocast.md](autocast.md#abolish-magic-is-cast-on-one-unit), #2270).

### Control Magic's summon lives on a clock

A summon Control Magic takes does not stay its new owner's for good (#2271, `control-magic-life.j`). In 1.29.2 one
with a timed life gets that timed life back whole, counted from the effect: 30, 70 and 100 s timed lives each ran out
that long after it, also when the cast came 20 s after the timed life began, and no `Bcmg` showed. One with no timed
life (`UnitAddType`) carries the ability's BuffID (`Bcmg`) for `Dur` (60 s) and dies when it runs out; `BTLF` never
shows on it. `control_magic_execute` restarts `BTLF` from its `duration_ms`, or applies the BuffID with
`WC3_STATUS_BUFF_TIMED_LIFE`, the status flag whose expiry kills as `BTLF`'s does. What a dispel of `Bcmg` does is
not measured.

Tests: `python3 tools/oww.py test wc3-engine 'wc3_script_summons.*'` (`games/warcraft-3/game/tests/t_script_summons.c`).

## Data Flow

```text
AbilityData.slk (Adis / Adch / Advm)
  -> Area, DataA/B/E, Cost, Rng, targs
CAbilityDispelMagic
  -> clear timed abilstatus slots (skip S_StatusIsUndispellable; unit_expirestatus)
  -> unit_expirestatus runs S_HumanStatusExpired then S_EnsnareStatusExpired for Bens/Bena/Beng
  -> unit_refreshstatusflags restores AI_FLYING / FlyHeight (Purge applies Bprg, which also refreshes)
  -> if DataE > 0: heal caster DataA/DataB per removed buff; damage summons DataE
  -> else: damage summons DataB
S_SpellDamage / S_SpellHeal
```

`S_StatusIsUndispellable` also protects `BTLF`: timed life is an authoritative unit-lifecycle marker, not a removable magical buff,
so Dispel/Purge/Devour Magic cannot accidentally make a temporary summon permanent. `S_SummonIsDispelImmune` separately recognizes
Animate Dead aliases by their registered ability procedure and suppresses only the summoned-unit damage portion of Dispel/Purge; ordinary
statuses on an Animated Dead unit are still processed normally. Cyclone `DataA==0` (ROC) uses the status helper
for its authored undispellable case. Skipped slots do not increment Advm's per-buff heal count. See [Cyclone](cyclone.md) and
[Timed Status Presentation](timed-status-presentation.md).

## Buff sides

Abolish Magic (`Aadm`, `ACdm`, `ACd2`, `Andm`, `s_campaign_abilities.c`) is the one dispel that reads a buff's side:
its Ubertip is "Dispels positive buffs from enemy units, and negative buffs from friendly units". Dispel Magic,
Disenchant (`Adch`, `Adcn`, `Adsm`), Purge (`Aprg`, `Apg2`) and Devour Magic say "Removes all buffs" or "Consumes all
magical buffs", and remove both sides (`t_buff_side.c` pins that). The side is `unit_status_side(status)` in
`games/warcraft-3/game/g_buff_side.c`: the `WC3_STATUS_BUFF_POSITIVE`/`_NEGATIVE` bit the producer set, else
`G_BuffSide(status->code)`.

Where 1.29.2 holds a side, and where it does not:

- `AbilityBuffData.slk` has `alias, code, comments, isEffect, version, useInEditor, sort, race, InBeta`;
  `AbilityBuffMetaData.slk` adds only art, sound and text fields. No side column.
- No `Bufftip`/`Buffubertip` in `Units\*AbilityStrings.txt` carries a colour code; the names are plain.
- The `targsN` of the AbilityData rows whose `BuffIDN` names the buff: this is the rule.

**The rule.** For every AbilityData row and level whose `BuffID` starts with the buff, the target list votes:
`friend` or `self` without `enemy` is positive, `enemy` without `friend`/`self` negative, anything else no vote.
Only the first buff of a list votes, because the others are what the spell puts on someone else (Frost Armor
`ACfa`'s `BUfa,Bfro`: `Bfro` is the slow on attackers). Votes for both sides, or none, give no side. The result is
cached per `G_AbilityDataGeneration()`, so a map's object data and test fixtures are read. A new rawcode that only a
map's `w3a` adds is not scanned (only the table's ids are, with the map's edits).

**The table.** A no-target spell's list names the units its effect hits, while its buff sits on the caster or the
item's carrier. `buff_side_overrides[]` in `g_buff_side.c` makes those positive: Immolation `BEim`, Permanent
Immolation `BNpi`/`Bpig`, Cloak of Flames `BIcf`, Vampiric Potion `BIpv`, Mana Flare `Bmfl`, Wind Walk `BOwk`,
Bladestorm `BOww`, Shockwave and Carrion Swarm (Caster) `BOsh`/`BUcs`, Aerial Shackles (Caster) `Bmlc`, Devour's
`Bdig`, Stampede `BNst`; and gives no side to buffs on what the spell creates: Infernal `BNin`, Lava Spawn `BNlm`,
Tornado `Btdg`. Each row's comment names its source (the `comments` column or the Buffubertip). The rows for Banish
`BHbn` (negative), Unholy Frenzy `BUhf`/`Buhf` (positive) and Storm Bolt's `BPSE` (no side) come from the
[measurement](#measured-in-1292).

With 1.29.2's data the rule and the table give 48 buff and effect codes a positive side and 39 a negative one, for
example Inner Fire, Bloodlust,
Frost Armor, Roar, Rejuvenation, Heal, Anti-magic Shell, Spirit Link, the auras, Invisibility and Speed Bonus
positive; Slow, Curse, Cripple, Faerie Fire, Entangling Roots, Hex, Polymorph, Sleep, Silence, Parasite, Soul Burn,
Drunken Haze, Acid Bomb, Black Arrow, Shadow Strike, Ensnare, Web, Cyclone, Frost (`Bfro`), Impale and Stasis Trap
negative. No side, so Abolish Magic leaves them: Berserk `Bbsk`, Purge's `Bprg`, the runtime stun `Bstu` of Storm
Bolt and the other stuns (in no row; scripts read it as Storm Bolt's `BPSE`, which is no status of its own), Slow Poison `Bspo`,
poisons (`Bpoi`, `Bpsd`, physical by their producers), and other rows whose lists name no side. Auras stay anyway:
they have no end, and only timed statuses are dispelled.

### Measured in 1.29.2

Probe maps gave player 1's units each buff through its own spell (Troll Berserkers' Berserk, a Blood Mage's Banish,
a Shaman's Purge, a Mountain King's Storm Bolt, a Necromancer's Unholy Frenzy, Divine Shield, Avatar, a Dryad's Slow
Poison, Venom Spears given to a Footman), then a Dryad of player 1 and one of player 0 cast Abolish Magic
(`autodispel`, `Resi` researched) on twin targets; `GetUnitAbilityLevel(unit, buff)` read whether the buff stayed.

| Buff | An ally's Abolish | An enemy's Abolish | Side |
|---|---|---|---|
| Banish `BHbn` | removed | stays | negative |
| Unholy Frenzy `BUhf` | stays | removed | positive |
| Berserk `Bbsk` | stays | stays | none |
| Purge `Bprg` | stays | stays | none |
| Storm Bolt's stun `BPSE` | stays | stays | none |
| Slow Poison `Bspo` | stays | stays | none |
| Venom Spears `Bpsd` | stays | stays | none (physical) |
| Divine Shield `BHds`, Avatar `BHav` | order refused | order refused | |

Abolish Magic was accepted on a Paladin without the shield, on a Footman made invulnerable by `SetUnitInvulnerable`
and on a bare Footman, so Divine Shield refuses it on its own: it answers spell targeting as spell immunity, in the
engine too since issue #660 ([Spell immunity](spell-immunity.md)). Divine Shield also removed a Slow the Paladin had.
Unholy Frenzy's producer (`s_melee_spells.c`) marked it negative and Berserk's (`CAbilityFrenzy`) positive; both now
set the measured side. Tests: `games/warcraft-3/game/tests/t_buff_side_measured.c`.

Not decided by the data: whether retail Abolish Magic removes Impale's `BUim` or Stasis Trap's `Bsta` from an ally
(the rule says negative, and both lock the unit like a stun); whether retail Dispel Magic and Purge remove the
engine's stun (they do here, as before).

To check a buff against the data, read the `targsN` and `BuffIDN` cells of the rows that name it (the pull request
that added `g_buff_side.c` lists all 90 with their rows):

```sh
tools/oww.py data cat 'Units\AbilityData.slk' -o build/AbilityData.slk
grep -n '"Bmfl' build/AbilityData.slk   # row numbers (Y) of the rows naming Mana Flare's buffs
```

## Diagnostic Workflow

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw Adis
build/bin/ability_audit -data 'data/Warcraft III' -raw Adch
build/bin/ability_audit -data 'data/Warcraft III' -raw Advm
```

ROC prints `AbilityData: not found` for Adch/Advm; TFT prints the rows above.

## Verification

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.dispel*'
make test-wc3-engine WC3_PATTERN='wc3_spell.devour*'
```
