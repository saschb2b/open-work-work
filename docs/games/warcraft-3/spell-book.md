# Spell Book (`Aspb`)

The Spell Book ability (`Aspb`, stock item `sbok`) is a command-card submenu container and a standard custom-map carrier for hidden passive abilities.

## Retail 1.29.2 measurements

Measured 2026-12-18 in retail Warcraft III 1.29.2 (`tools/oww.py retail` on `maptool -objects` maps packing custom `Aspb` / `A00*` / `I000` object data, issue #2823):

### Submenu layout and navigation

- **Sequential slot packing:** Opening a Spell Book displays its selected contained abilities sequentially left-to-right, top-to-bottom in cells `(0,0)` through `(2,2)` (slots `0..10`), **ignoring** each contained ability's authored `Buttonpos`.
- **Passive abilities visible:** Passive abilities (such as `AHad` Devotion Aura) inside an enabled Spell Book appear in the submenu as borderless passive indicators alongside active spells.
- **Disabled contained spell leaves a blank cell:** Disabling a contained ability with `SetPlayerAbilityAvailable(p, abilId, false)` hides that spell from the submenu and leaves its cell blank instead of shifting later spells forward.
- **Cancel button and Escape:** `CmdCancel` (`Cancel (ESC)`, hotkey Escape) occupies `(3,2)`. Pressing Escape or clicking Cancel closes the submenu back to the unit's root command card.
- **Target-mode cancel returns to the book:** Clicking a targeted spell inside an open Spell Book enters target mode (`CmdCancel` at `(3,2)`). Cancelling target mode with right-click or Escape returns to the open Spell Book submenu rather than the root command card.

### Casting and shared cooldown (`DataB` / `spb2`)

- **Unshared cooldown (`DataB == 0`):** Casting an instant or targeted spell inside the Spell Book starts only that spell's cooldown and **keeps the Spell Book submenu open** (with the cast spell's cooldown sweep visible).
- **Shared cooldown (`DataB == 1`):** Casting a contained spell with cooldown `D > 0` starts cooldown `D` (the cast spell's cooldown, not the Spell Book's `Cool1`) on **both** the cast spell and every Spell Book on the unit sharing that `DataE` (`spb5`), and **closes the Spell Book** back to the root card. Trying to re-open a Spell Book while on cooldown is refused with `"Spell is not ready yet."`.
- **Zero-cooldown spell in a shared book:** Casting a contained spell with `Cool == 0` inside a `DataB == 1` book triggers neither a shared cooldown nor a submenu close; the book stays open even when the book's own `Cool1` is nonzero.

### Base Order ID (`DataE` / `spb5`) stacking and JASS orders

- **Same `DataE` merges (unit books only):** Multiple unit Spell Books on one unit with the same `DataE` (default `"spellbook"`) merge their contained abilities into a single submenu—including spells carried by a disabled peer book (`SetPlayerAbilityAvailable(p, peerBook, false)`), whose own button is hidden from the root card. Two enabled books with the same `DataE` both display buttons on the root card and open the same merged submenu. Item-granted Spell Books (such as `sbok`) stay isolated in their own submenu and do not merge with unit Spell Books even when both default to `"spellbook"`.
- **Distinct `DataE` stays separate:** Spell Books with different `DataE` values open independent submenus and do not share cooldowns.
- **JASS order boundary:** `"spellbook"` is absent from 1.29.2's order table (`OrderId("spellbook") == 0`), whereas custom `DataE` strings that name real orders (such as `"absorb"` or `"ambush"`) can be issued via `IssueImmediateOrder` and fire the book's own spell order. JASS `IssueImmediateOrder` / `IssueTargetOrder` for an ability that only exists inside a Spell Book returns `false` even while the submenu is open (`DIRECT_ROAR=true`, `BOOK_ROAR=false`).

### Min/Max spell selection (`DataC` / `spb3`, `DataD` / `spb4`)

Measured on 60 Footmen per book (`tools/parity/probes/input-book-picks.j`, #3238). The maximum is first cut to the
length of the list.

- **`max <= min`:** the first `max` abilities of `DataA` (`spb1`) in list order. A book of 5 to 1 holds the first one,
  a book of 0 to 0 none.
- **`min < max`:** a random count **above** the minimum, up to the maximum, and a random subset of that size in list
  order. The minimum itself never came up.

| List, minimum, maximum | Abilities in 1.29.2 |
|---|---|
| 1 ability, 0 to 5 | always 1 |
| 3 abilities, 0 to 5 | 1, 2 or 3 (17, 25 and 18 units) |
| 4 abilities, 1 to 2 | always 2 |
| 4 abilities, 0 to 2 | 1 or 2 (24 and 36) |
| 4 abilities, 2 to 4 | 3 or 4 (31 and 29) |
| 4 abilities, 3 to 11 | always 4 |
| 4 abilities, 0 to 1 | always 1, any of the four |
| 4 abilities, 2 to 2 / 5 to 1 / 0 to 0 | the first two / the first / none |

Custom maps rely on the first row: a hidden book of 0 to 5 with one ability always holds it. Ours drew the minimum
too, so every second book of Custom Hero Line War was empty.

### The levels of a unit's abilities

- **A level set on a contained ability stays in the book.** After `SetUnitAbilityLevel(u, containedId, 2)` the ability
  still has no button on the root card, and `IssueImmediateOrder` for it still answers false (#3238). Ours drew the
  button: the four upgrades of Custom Hero Line War stood as blocked buttons on the last row.
- **Levels take no skill slot.** A Hero with four levelled upgrades in books learns all his four skills. `ranks[]`
  (`unitState_t`) holds the learned skills and every level a script set. It had five entries, so those four left one
  and the Hero learned a single skill. It now has `MAX_HERO_ABILITIES` (21) entries, and one past them says so on
  stderr (`units/ability_ranks.c`). The game cache file still stores five, the Hero's own skills first.
- An aura or another passive that `UnitAddAbility` gave a unit works at the level the script set, not at level 1.

### Disabled passive containers, levels, removal, and items

- **Disabled Spell Book passives stay active:** Disabling a Spell Book with `SetPlayerAbilityAvailable(p, bookId, false)`—either before or after `UnitAddAbility`—hides its command-card button while keeping every contained passive active:
  - Item stat bonuses (`AId5` armor, `AIat` attack damage, `AIsx` attack speed, `AIlf` max life, `AImz` max mana, `AIx1` all attributes, `AIms` move speed, `Arel` HP regen, `AIrm` mana regen, `AIsi` sight, `AIva` vampiric, `AIsr` spell damage reduction, `Avul` invulnerable).
  - Auras (`AHad` Devotion Aura and all aura families, affecting both the carrier and nearby allies).
  - Combat passives (`AOcr` Critical Strike, `AEev` Evasion, `AHbh` Bash, `Afbk` Feedback, and other proc/passive families).
  - `ANeg` Engineering Upgrade (see [Goblin Tinker](goblin-tinker.md)).
- **Queries and level changes:** `GetUnitAbilityLevel(u, containedId)` returns `>= 1` for every selected contained ability (whether the book is enabled, disabled, or granted by an inventory item like `sbok`). `SetUnitAbilityLevel(u, containedId, lvl)` updates the contained ability's rank. Leveling a multi-level `Aspb` (via `SetUnitAbilityLevel` or Hero `SelectHeroSkill`) replaces the previous level's contained abilities with the new level's `DataA` list, reverting old passive modifiers and applying new ones.
- **Removal:** `UnitRemoveAbility(u, containedId)` returns `true`, drops that contained ability's level to `0`, and immediately reverts its passive effects. Removing the Spell Book (`UnitRemoveAbility(u, bookId)`) or dropping/removing an item-granted Spell Book reverts all contained passives.
- **Item-granted Spell Books:** Stock `sbok` and custom items carrying `Aspb` activate contained passives while carried and open the Spell Book submenu when clicked in the inventory slot without consuming the item.

## Implementation

- `games/warcraft-3/game/skills/s_spellbook.c` owns `CAbilitySpellBook`, per-edict Spell Book instance state (stored in a separate fixed-size table cleared by `G_PoolsReset` / `G_FreeEdict` without altering `edict_t`, wire protocol, or save layout), min/max selection, passive attach/detach lifecycle, contained-ability removal, shared-cooldown propagation, and per-client-view `ui_spellbook` submenu state.
- `skills/s_skills.c`, `skills/s_hero_passives.c`, `skills/s_creep_abilities.c`, `skills/s_item_stats.c`, and `skills/s_engineering.c` enumerate active Spell Book contained abilities alongside unit/item abilities so passive hooks, auras, proc passives, item stat bonuses, and Engineering Upgrade resolve uniformly.
- `skills/s_spell.c` keys cooldowns by the Spell Book's own rawcode (so distinct custom `Aspb` variants do not collapse onto `'Aspb'`) and notifies `S_SpellBookOnSpellCooldown` when a contained spell starts a cooldown.
- `player/g_commands.c` routes submenu clicks/hotkeys through `S_SpellBookDispatchCommand`, returns to the open book on target-mode cancel (`S_SpellBookResumeFromTargetMode`), closes or refreshes the book after target casts (`S_SpellBookAfterTargetCast`), and clears submenu state when switching selection.
- Regression tests live in `games/warcraft-3/game/tests/t_spellbook.c` (`wc3_spellbook.*`), covering submenu layout/packing/Escape/target-cancel, shared vs. unshared cooldowns and `DataE` merging, disabled passive containers (item stats, auras, Crit/Evasion/Bash, `ANeg`), min/max selection, multi-level & Hero-learnable books, contained/book removal, and item-granted Spell Books. `t_hero_picks.c` (`wc3_hero_picks.*`) covers the counts and the whole skill pick of a custom Hero map.

## Known limits

- Live Spell Book submenu state is per-client UI state and is not persisted across save/load (consistent with other transient command-card submenus such as Build and Hero Skills).
- Random `min < max` selection re-rolls on load because `Aspb` runtime state uses an in-memory table rather than adding save-format fields; a book with only one possible choice (`max <= min`, or one ability in the list) reconstructs identically.
