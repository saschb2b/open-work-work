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

A building is refused as a building before its owner is checked: Storm Bolt on your own Farm says "Unable to target
buildings.", not "your own units". The valid click casts in silence.

## How the game does it

`spell_unit_target_selected` (`skills/s_spell.c`) asks `S_SpellAllowsTarget`; on a refusal `spell_refusal_key`
names the first failing reason in the order above (self, immunity, invulnerable, building, air, mechanical, own unit,
enemy) and `G_ShowCommandErrorKey` shows it. A ground click while a unit-only spell is armed goes to
`spell_unit_point_refused`. The click returns false, so `Get_Commands_f` does not run and the cursor stays.

Holy Light and Death Coil refuse by side and kind in their own `A_VALIDATE`; the click passes the player as the call's
`entity`, and they show their own line. The AI and script paths validate without a player and stay silent.

## Not measured yet

These refusals stay silent (`spell_refusal_key` returns NULL, marked TODO) until a retail run names their line:
a hero-only or non-hero spell on the wrong kind, a ward, an ally or a neutral where the spell takes neither, an
air-only spell on a ground unit, an ancient for `nonancient`, Holy Light on an invulnerable undead enemy, and Death
Coil on a friendly undead at full health. Issue #1259 tracks them.

Tests: `games/warcraft-3/game/tests/t_spell_refusal.c`.
