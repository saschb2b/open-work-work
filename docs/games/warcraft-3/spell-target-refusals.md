# Refused spell targets

When a unit-target spell's cursor is armed and the player clicks a target the spell will not take, 1.29.2 shows a line
from `Units\CommandStrings.txt` `[Errors]`, plays the error sound (`<Key>Sound` in the player's skin, else
`InterfaceError`) and keeps the targeting cursor, so the player can click again. Quick Cast ([quick-cast.md](quick-cast.md))
clicks the cursor's target through the same `select` command and gets the same line. Issue #1211.

## Measured in 1.29.2

Each row was measured by arming the spell's hotkey in a test map and clicking the target (December 2026, 800x600,
`tools/oww.py retail`). Storm Bolt's targs are `air,ground,debris,enemy,neutral,organic`, so it has no `self` token.

| Click | Key | Line |
|---|---|---|
| Storm Bolt on your own unit | `Notowned` | Unable to target your own units. |
| Storm Bolt on a building, yours or an enemy's | `Nostructure` | Unable to target buildings. |
| Storm Bolt on a mechanical unit | `Notmechanical` | Must target organic units. |
| Storm Bolt on a magic-immune unit | `Immunetomagic` | That unit is immune to magic. |
| Storm Bolt on an invulnerable unit | `Notinvulnerable` | That target is invulnerable. |
| Storm Bolt on its caster | `Notself` | Unable to target self. |
| Storm Bolt on the ground | `Targetunit` | Must target a unit with this action. |
| Entangling Roots on a flyer | `Targetground` | Must target a ground unit. |
| Healing Wave (friend-only) on an enemy | `Notenemy` | Unable to target enemy units. |
| Holy Light on an enemy living unit | `Holybolttarget` | Must target friendly living units or enemy Undead units. |
| Holy Light on your own unit at full health | `UnitHPmaxed` | Already at full health. |
| Death Coil on your own living unit | `Deathcoiltarget` | Must target enemy living units or friendly Undead units. |
| Charm (`nonhero`) on a Hero | `Nohero` | Unable to target Heroes. |
| Storm Bolt on a Healing Ward | `Targetunit` | Must target a unit with this action. |
| Storm Bolt on an allied player's unit | `Notfriendly` | Unable to target friendly units. |
| Healing Wave on a Neutral Passive unit | `Notneutral` | Unable to target neutral units. |
| Web (`air` only) on a ground unit | `Targetair` | Must target an air unit. |
| Holy Light on an invulnerable undead enemy | `Notinvulnerable` | That target is invulnerable. |
| Death Coil on your own undead at full health | `UnitHPmaxed` | Already at full health. |
| A custom hero-only Storm Bolt (`air,ground,enemy,hero,organic`) on a Footman | `Targethero` | Must target a Hero. |
| Charm (`nonhero`) on a level-4 creep with Resistant Skin (Misha, `ngzc`) | `Resistantskin` | This unit has Resistant Skin. |
| Unsummon Building or the Acolyte's Sacrifice (`structure,player`) on a unit that is no building | `Targetstructure` | Must target a building. |
| Unsummon Building on its caster or on the ground | `Targetstructure` | Must target a building. |
| The Acolyte's Sacrifice on a building that is no Sacrificial Pit, or on the ground | `Targetpit` | Must target a Sacrificial Pit. |

The last three rows are from `tools/parity/probes/unsummon-race.j` (#2837). Unsummon Building's own three lines (another
race, being unsummoned, unfinished) are in [unsummon.md](unsummon.md#which-buildings-it-takes).

The seven rows from Charm on a Hero to Death Coil on a full undead are from `refuse4.j` (#1259). A ward without `ward`
in the targs is refused as no unit at all, not with `Noward`. A Neutral Passive unit is passive towards every player,
yet a `friend` spell refuses it as neutral ([the side words](#what-the-side-words-mean)). An Ancient of War told to uproot still read `IsUnitType(STRUCTURE)` true and Holy Light refused it as a
building, so `nonancient` never decides alone. A Neutral Hostile unit is an enemy: Healing Wave on it says "Unable to
target enemy units."

The hero-only Storm Bolt and the Resistant Skin row are from `refuse5` (#1259): a click probe on a map with the custom
ability (`maptool -objects -new AHtb -obj 'A000.atar:1=air,ground,enemy,hero,organic'`), clicks read back from a video
of the run (`tools/oww.py retail --clicks park.txt --fullscreen --size 800x600 --video`). The hero-only spell cast on a
Paladin. Charm cast on a level-1 Gnoll, and Misha's level is under Charm's cap of 5, so her Resistant Skin is what
refused. Hex (no Hero tokens) took Misha.

A `neutral` spell takes a Neutral Passive unit (#1660, `tools/parity/probes/unit-buff-timers.j`): a player-0
Polymorph, Cripple, Curse, Faerie Fire, Cyclone, Ensnare and Web at a Neutral Passive Footman, level-1 Paladin or
Gryphon 200 away were all taken and landed, while Slow (`air,ground,enemy`) was refused. Neutral Passive is player 27,
and a melee map's W3I describes none of the four neutral slots (24-27), so the `neutral` token does not ask the W3I
alone (`side_player_is_neutral`). The spells' own `A_VALIDATE` (Polymorph,
Cripple, Faerie Fire and Curse, Web) read the targs mask for the side too; an `S_SpellIsEnemy` test there refused the
cast after the mask had taken it. Autocast still goes to enemies only, and a helpful one to friends only: 1.29.2's
Priest left a wounded Neutral Passive Footman alone. The Banshee's early
[Curse](autocast.md) came from the nearby camp's first contact (#2291). Ensnare's buff still appears 0.1 s early
([#2292](https://github.com/saschb2b/open-work-work/issues/2292)). Test: `python3 tools/oww.py test wc3-engine
'wc3_neutral_passive_targets.*'`.

A unit of an empty slot (a player nobody plays, `kPlayerTypeNone`) is an enemy (#2220,
`tools/parity/probes/possession-order.j`): a script's Possession and Storm Bolt at player 2's Footman were both
taken and `IsUnitEnemy` said enemy. `S_SpellIsEnemy` called such units nobody's enemy and refused both, the only
case where Possession was refused. Acquisition keeps its own rule (`m_unit.c`), which that probe does not settle.
The same enemy check admits Thunder Clap against script-created units of an unlisted player (#1659).
At distance 200, rank one deals 65 to the Footman and 45.5 to Hero defense, applying `BHtc` to both.
Tests: `games/warcraft-3/game/tests/t_spell_empty_slot_target.c` and `t_empty_slot_clap.c`.

The same probe samples the Mountain King every 0.5 s (#2285). Both games ignore a request for
[zero acquisition range](neutral-creep-guard.md). By the order at 1 s he has moved east from x=300
to 343 in 1.29.2 and 315 here. Both bolts leave 320 of 420 life at 2 s. The next drops come by 2.5,
4.5 and 6 s in retail (218 left), by 3 and 5 s here (259 left). His current order reads zero through
these attacks. The remaining difference is in the follow-up hits, not the bolt's damage.
The King's only issued point or target order is Storm Bolt (852095). Filtering damage by source
confirms three later hits from the King in 1.29.2 (35.7, 33.0, 33.9) and two here (29.5, 32.1).
`wc3_spell_combat_orders` checks the 100 damage separately, then requires a further hit on the
same Footman with current order zero and no new issued order.

A building is refused as a building before its owner is checked: Storm Bolt on your own Farm says "Unable to target
buildings.", not "your own units". The valid click casts in silence.

## What the side words mean

`tools/parity/probes/alliance-words.j` and `alliance-spells.j` (#2931) set single alliance flags between player 0 and the
target's owner. Only what the caster's player gives the owner counts:

| Given to the owner | Word it answers |
|---|---|
| no `ALLIANCE_PASSIVE`, whatever else | `enemy` |
| `ALLIANCE_PASSIVE` and `ALLIANCE_SHARED_SPELLS` | `friend`, `ally` |
| `ALLIANCE_PASSIVE` without `ALLIANCE_SHARED_SPELLS`, whatever else | `neutral` |
| the caster's own unit | `player`, `friend` |
| Neutral Passive (every player gives it `ALLIANCE_PASSIVE` alone) | `neutral` |
| Neutral Hostile | `enemy`, `neutral` |

A melee ally, a lobby teammate and Blizzard.j's allied states all have shared spells. A map that only calls
`SetPlayerAlliance(a, b, ALLIANCE_PASSIVE, true)` gets a neutral player. `IsUnitAlly`, `IsUnitEnemy`, attack orders,
smart orders, acquisition and Kaboom ask `ALLIANCE_PASSIVE` alone.

What 1.29.2's spells then do with a unit of a player only passive to, the same for Neutral Passive:

| Spells | Result |
|---|---|
| Hostile ones on a unit: Storm Bolt, Chain and Forked Lightning, Frost Nova, Shadow Strike, Acid Bomb, Transmute, Soul Burn, Life Drain, Siphon Mana, Mana Burn, Hex, Sleep, Entangling Roots, Faerie Fire, Cripple, Curse, Possession, Ensnare, Devour, Charm, Polymorph | taken; refused for a friend |
| Doom, Banish, Purge, Anti-magic Shell, Unholy Frenzy | taken, for every side |
| Inner Fire, Bloodlust, Rejuvenation, Heal, Invisibility, Frost Armor | taken |
| Slow, Healing Wave, Spirit Link, Repair, Scroll of Town Portal | refused |
| Death Coil | hurts the living, heals the undead |
| Holy Light | heals the living, hurts the undead |
| Thunder Clap, War Stomp, Immolation, Impale, Cluster Rockets, Cleaving Attack, Drunken Haze, Silence, Starfall | hit it, and no friend |
| Carrion Swarm, Shockwave, Breath of Fire, Fan of Knives, Frost Nova's ring, Chain Lightning's jumps | pass it by, also where the list names no side |
| Blizzard, the Mortar Team's splash | hit it, as they hit everybody |
| Devotion Aura, Scroll of Healing, Voodoo, Resurrection | pass it by |
| Tranquility | heals it |
| Priest's Heal on autocast | passes it by, though the order takes it |

`S_TargetSides` (`skills/s_target_side.c`) answers the words, `S_ListAllowsSide` reads a list, `S_SharesSpells` is
"friend" and `S_SpellHurtsSide` whom a hostile area hurts. Before, the engine took every passive player for a friend and
only the map's neutral slots for neutral: Storm Bolt was refused and Healing Wave taken. The Allies dialog's Ally box
switches the five ally flags together, so an ally made there stays one.

Starfall's waves fall at random, so one run of the probe need not show it on every owner. Not measured at a player only
passive to: Purge's slow, who gets a stolen buff, a dispel's damage to summons, and
Spell Shield. Tests: `python3 tools/oww.py test wc3-engine 'wc3_passive_only_targets.*'`.

## How the game does it

`spell_unit_target_selected` (`skills/s_spell.c`) asks `S_SpellAllowsTarget`; on a refusal `spell_refusal_key` names the
first failing reason (no building for a building-only spell, self, ward, immunity, invulnerable, building, air or
ground, Hero, Resistant Skin, not a Hero, mechanical, own unit, enemy, neutral, ally) and `G_ShowCommandErrorKey` shows
it. A ground click while a unit-only spell is armed goes to `spell_unit_point_refused`, which asks for a building or a
Sacrificial Pit when the targs name buildings only. The click returns false, so `Get_Commands_f` does not run and the
cursor stays.

Holy Light, Death Coil, Unsummon Building and Sacrifice refuse by side and kind in their own `A_VALIDATE`; the click
passes the player as the call's `entity`, and they show their own line. The AI and script paths validate without a
player and stay silent.

## Not measured yet

A resistant creep counts as a Hero for the `hero` and `nonhero` tokens (`S_SpellAllowsTarget`), so the engine lets a
hero-only spell take a resistant non-Hero. That case is not measured.

Tests: `games/warcraft-3/game/tests/t_spell_refusal.c`.
