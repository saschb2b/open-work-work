# Warcraft III Autocast and Auto Repair

## Scope

Open Work Work has a small generic autocast contract in `ability_t` and uses it for the Repair family (`Arep`, `Aren`, `Arst`) and Human support spells. The scheduler owns *when* a unit gets an automatic acquisition opportunity, idle ([Acquisition ordering](#acquisition-ordering)) or fighting ([In an attack and on attack-move](#in-an-attack-and-on-attack-move)); the ability owns toggle state, target selection, and issuance of its ordinary order.

The implementation intentionally does not turn the existing `AB_AUTOCAST` metadata flag into behavior for every spell. Cold Arrows and other autocast abilities still need their own targeting/execution rules.

## Ability contract

Autocast procedures receive three typed messages:

- `A_AUTOCAST_ON` checks the selected policy;
- `A_AUTOCAST_SET` supplies `call->enabled` and returns whether the procedure accepts the change;
- `A_AUTOCAST_ACQUIRE` acquires a target and issues its ordinary order using `call->item->code`.

`G_SetUnitAutocast(unit, rawcode, enabled)` enforces one selected autocast ability.
Command-card right-click toggling applies the requested state to every controllable selected unit in the currently focused unit-type subgroup that owns the same authored ability. Selected units in other subgroups keep their existing autocast state.
`edict.autocast_code` retains the actual authored alias; `AI_AUTOCAST_ACTIVE` is
its fast scheduler marker. Human Heal, Inner Fire, Slow and Spell Steal use that
selection directly. Repair additionally stores its policy bit in
`AI_AUTOCAST_REPAIR`. Both fields survive ordinary completion and interruption.

Switching disables the previous policy before enabling the new one because
related procedures can share a policy bit. If the new procedure rejects the
change, the old policy is restored. Disabling a nonselected alias leaves the
selection intact. Removal disables a selected ability; acquisition accepts
runtime-added abilities and does not require a static UnitAbilities entry.

A hit (`A_DAMAGED`, from `attack_survived_hit` in `s_attack.c`) reaches the unit's selected autocast, besides the
engine-event, status and innate abilities (`S_UnitAbilityEventWithCall`). Phase Shift (`CAbilityPhaseShift`) casts
on it: 1.29.2's Faerie Dragon with 77 mana, attacked by two Archers, shifted at 2.6 s (77 to 57 mana), 9.7 s and
17.2 s, each shift 1.5 s, the 6.5 s cooldown plus the next hit apart (probe `unit-misc-abilities.j`, "phase", #1752).
Before, the hit reached no autocast and the Dragon never shifted. Test: `t_phase_shift_autocast.c`.

`abilityCall_t` is a message-tagged union: boolean messages must not decode
`call->target`. See [ability verification](ability-verification-review.md) for
alias, switching, removal and crash regression coverage.

## Command tooltips

In retail 1.29.2, Heal and Repair show a light-blue right-click hint below their description (#2056).
Their ability profiles provide the enable hint in `Untip` and the disable hint in `Unubertip`, including
the localized wording and color markup. The card picks the hint from the same autocast state that drives
its glow, including the selected subgroup. An alias can inherit the hint from its base ability, as with
Human Repair (`Ahrp` and `Arep`). The hint follows the tooltip detail display and leaves the title, cost
and description intact. `wc3_autocast_tooltip.*` checks both directions with localized fixture text.

## Default active ability

`UnitAbilities.slk:auto` and unit object field `udaa` are Warcraft's Default
Active Ability. The value is an ability rawcode, not a boolean. After ordinary
unit initialization, spawn calls `G_ApplyDefaultAutocast(unit)`, which passes
the ability the unit carries for that value through
`G_SetUnitAutocast(unit, rawcode, true)`. This keeps `edict.autocast_code`,
ability-owned policy state, `AI_AUTOCAST_ACTIVE`, and the command-card active
glow synchronized. A morph runs the same spawn, so the new form's default
applies to it (Storm Crow: `auto=Afae`, carried as `Afa2`). In `unit-morphs.j` the Druid takes off
without issuing `faeriefireon`. The order fires once on landing, under the form's own order: its event reads
`unravenform` as the current order, which stays to the landing's `ENDCAST` (`spell-end-moments.j`, #3293). A takeoff
issues it once its altitude's change is over (`DataC`), if its hold (`Dur`) lasts that long: the Destroyer's
`flamingattack` came 1.0 s into its 1.1 s, while the crow's hold of 0.6 s ends ahead of its 1 s (`spell_rise_think`,
`destroyer-form-orders.j`, #3323). A newly created crow still uses the normal creation path (#1866).

### The default names the base rawcode

In 1.29.2's `UnitAbilities.slk`, 55 of the 74 units with an `auto` cell do not
carry that rawcode: their `abilList` holds an alias with the same
`AbilityData.slk` `code`. 50 of them are creeps.

| Unit | `auto` | Carried in `abilList` |
| --- | --- | --- |
| Kobold Geomancer `nkog` | `Aslo` | `ACsw` |
| Ogre Magi `nomg` | `Ablo` | `ACbb` |
| Dark Troll Shadow Priest `ndtp` | `Anhe` | `Anh1` |
| Heretic `nhhr` | `Arai` | `ACrd` |
| Harpy Witch `nhrw` | `Afae` | `ACff` |
| Storm Crow `edtm` | `Afae` | `Afa2` |

`G_ApplyDefaultAutocast` therefore keeps the exact rawcode when the unit has it
and otherwise asks `S_ResolveAbilityAlias(unit, G_AbilityCode(auto))` for the
owned ability of the same `code` ([creep ability aliases](creep-ability-aliases.md)).
The selection is the alias, so its own cost, range and data are what the
autocast casts with. A map's own alias resolves the same way; no rawcode table
is involved.

### On without an `auto` cell

Two abilities start with autocast on although the unit's `auto` cell is blank:

| Ability | `code` | Stock units, all with `auto=_` |
| --- | --- | --- |
| Raise Dead | `Arai` | Necromancer `unec`, Kel'Thuzad (Necromancer) `uktn` |
| Replenish Mana and Life | `Ambt` | Moon Well `emow`, Corrupted Moon Well `ncmw` |

1.29.2's data does not say so anywhere. `AbilityMetaData.slk` has no field for
a default autocast state (its fields without a level are names, art, button
positions, orders, `checkDep`, `priority`, `levels`, `targs` and the cast
numbers); the `AbilityData.slk` rows of `Arai` and `Ambt` have the same columns
as Heal `Ahea`, which is off unless `auto` names it; and the Func profile of
`Arai` has the same `Order`/`Orderon`/`Orderoff` triple as Heal, while `Ambt`
has only `Order=recharge`. The game does it in its ability classes, so here it
is a table too: `autocast_on_codes` in `s_skills.c`, by AbilityData `code`.

`G_ApplyDefaultAutocast` reads it after `auto`:

1. `auto`, resolved to the ability the unit carries, takes the unit's one
   autocast slot (the Heretic: `auto=Arai`, carried as `ACrd`).
2. Only if that names nothing the unit carries, the first table entry the unit
   carries is selected, through `S_ResolveAbilityAlias`, so the creep alias
   `ACrd` and a map's own alias of either `code` are covered.

**A user's Necromancer starts with Raise Dead off** (#1696). 1.29.2's Necromancer of player 0, created by a script
beside two fresh corpses, raised nothing until the script's `raisedeadon` at 1.0 s (which returned true, so it was
off), then raised at 4.5 s and 13.1 s (probe `unit-autocast-idle.j`, rows `raise`). The engine raised at 0.6 s and
refused the order. **A user's Moon Well starts with Replenish off** too (#1793): 1.29.2's wells of player 0 kept
their 100 mana for 20 s beside a wounded Footman and a manaless Banshee, also while an enemy shot the Footman, and
cast within 1 s of `rechargeon`, which returned true (probe `moon-well-autocast.j`); the engine's cast at 2.5 s and
refused the order. A unit whose owner's slot is `kPlayerTypeHuman` takes nothing from the fallback table.

The stock Necromancer (`unec`) and custom `w3u` copies — as well as any computer or
neutral unit carrying `Arai` or `ACrd` with a blank `auto` cell — start with Raise
Dead off (#1841, #2824). In 1.29.2 all of `unec`, custom `unec`, and Footman copies
with `Arai`/`ACrd` and blank `auto` issued no birth toggle and accepted `raisedeadon`
(while `nhhr` authors `auto=Arai` explicitly). The birth fallback table now contains
only `Ambt`; authored `auto` still takes precedence. Computer Priests and custom
`w3u`/`w3a` Heal copies continue healing after `healoff` (#2309, #2824), and custom
Druid of the Talon `Arav` takeoffs suppress `faeriefireon` just like `edot`/`edtm`.

Replenish's profile names only `Order=recharge`, its cast. Its on and off orders are the order table's
`rechargeon` and `rechargeoff`, bound to Ambt there (`g_orders.c`); `S_ToggleOrder` reads a class's own on and off
rows before a profile's plain `Order`/`Unorder`. Test: `t_moon_well_recharge_order.c`.

For #2181, `tools/parity/probes/support-timing.j` samples the well every 50 ms after enabling Replenish at
0.50 s. The first and second mana drops appeared at 0.55 and 1.10 s in 1.29.2 and at 0.65 and 1.15 s in the
engine after fractional backswings joined the timer pass. The stock well has `UnitWeapons.castbsw=0.51`
even though `Ambt.Cool1=0`. Omitting the backswing lets both casts land before 1 s. In layout w3 of
`moon-well-target.j`, both engines read 80 well mana, 420 Footman life and 0 Banshee mana at 1 s, then
0, 420 and 41 at 2 s. `wc3_moon_well_sequence.*` covers those integer reads.

Everything after the selection is the ordinary contract: the player's toggle
clears it and nothing brings it back, a morph or an illusion goes through the
same spawn ([Illusions](#illusions)), and a hero that learns such an ability
later is not switched on, because the default is applied at spawn only.

Raise Dead's autocast looks for corpses whose edge is within the caster type's acquire of its own edge, not within
the row's `Area1` (900), as 1.29.2 does ([Raise Dead's corpse search](raise-dead.md)).

Not in the table, and still off until the player switches them on: Carrion
Beetles `AUcb` ([Carrion Beetles](carrion-beetles.md)), Essence of Blight `Arpl`
and Spirit Touch `Arpm` on the Obsidian Statue, and the workers' Repair, Renew
and Restore. The data is as silent about them as about the two above, so each
needs a measurement in retail before it is added.

`games/warcraft-3/game/tests/t_autocast_default_on.c` spawns a Necromancer and
a Moon Well from stock-shaped rows and lets the ordinary thinker run: one
corpse is raised at the row's count and cost, a wounded friend inside `Area` is
restored at `DataB` well mana per life point, either one switched off does
nothing more, the alias and `auto` precedence hold, a Crypt Lord's Carrion
Beetles stay off, and an illusion follows `IllusionsGetAutocast`.

### A default whose research is pending

Selecting an autocast and casting it are separate. `A_AUTOCAST_SET` is not
gated by research, so a Shaman (`auto=Ablo`, `[Ablo] Requires=Rost`,
`Requiresamount=2`) trained before Shaman Master Training keeps `Ablo` as its
selection (`unit_state.autocast`, `AI_AUTOCAST_ACTIVE`). Until the research
completes:

- `G_UnitAutocastIsOn` answers false, so the command card shows no glow and
  `G_TryUnitAutocast` does nothing;
- `A_AUTOCAST_ACQUIRE` stays gated by `G_UnitAbilityResearchAvailable` in
  `S_AbilityMessage`.

When the research completes, the same selection is on, for units that already
exist and for later ones, with no hook on the research and no extra saved
state. The selection is the only memory of the default: a toggle (command card,
order or script) replaces or clears it, and a cleared one does not come back
with the research.

A unit made while the research is missing issues no on order. `tools/parity/probes/autocast-pending-order.j` (#3293)
made a Shaman, a Dryad and a Crypt Fiend for Player 0 before their research, and none issued one, nor did the Fiend as
it rose from its burrow; made after it, all three did, and the Fiend issued `webon` (852212) on rising. Ours issued it
every time. In 1.29.2 the research itself makes the standing Fiend and Shaman issue the order; ours issues none
([#3296](https://github.com/saschb2b/open-work-work/issues/3296), with a crow made as one that lands).

### Illusions

`MiscGame.txt` `[Misc] IllusionsGetAutocast` is 0 in both the Reign of Chaos
and The Frozen Throne sections. An illusion spawns through the ordinary unit
spawn, which applies its type's default; `illusion_spawn` (`s_mirror_image.c`)
clears the selection again unless the constant is nonzero. A table without the
key reads as 0.

### Which defaults are on

Measured by spawning every stock unit with an `auto` cell against 1.29.2 data,
before Abolish Magic, Frost Armor and Parasite had autocast handlers: 62 of 74
had their default selected and on (47 of them through an alias), the Shaman
and the Storm Crow selected theirs pending research (`Rost` level 2, `Reec`),
and 10 selected nothing: `edry`, `ners`, `nwgs` (Abolish Magic), `nfps`,
`nlrv`, `nvdg`, `nwzr` (Frost Armor) and `nnsu`, `nnsw`, `nerd` (Parasite).
Those ten select theirs now ([the handlers](#abolish-magic-frost-armor-parasite-and-frenzy)),
seven through the alias they carry and the Dryad pending `Resi`;
`t_autocast_handlers.c` spawns one unit of each ability list. The full spawn
of all 74 was not repeated.

There is no worker-specific hidden Auto Repair state. If the unit's authored
default-active rawcode names a supported Repair ability, Repair starts enabled
and idle acquisition may use it. Otherwise Repair starts disabled and idle
workers cannot acquire a Repair target until the player or script enables it.
Missing, placeholder, unsupported, or non-autocast rawcodes are rejected by the
normal autocast setter. Map-object `UnitAbilities` overrides merge `uabi`,
`uhab`, and `udaa` into stable per-map rows, including inheritance by custom
unit IDs. This lets a map-authored default active ability take effect on the
custom unit without changing the stock row.

## Command-card toggle

A command button can expose an optional secondary command through `gameCommandButton_t.alternate`. The WC3 HUD serializes it in the command frame's `text` field; `alternate_active` maps to `UIFLAG_ALTERNATE_ACTIVE`, and the card adds the moving yellow border ([sprite](ui-button-particles.md)). The green frame is for [what the unit does now](command-card-layout.md#the-lit-button).

For Repair the secondary command is:

```text
autocast <repair rawcode>
```

Left click remains the normal Repair targeting action. Right-button down/up over a command button with a secondary command is consumed by the client layout layer so it cannot also become a world Smart order. Right-button up sends the secondary command.

The server toggles all controllable selected units that carry the requested authored rawcode and plays `AutoCastButtonClick`. Enabling Auto Repair on an already idle worker immediately tries one acquisition pass; toggling during active movement/work does not interrupt that behavior.

JASS/string immediate orders `repairon` and `repairoff`, a Wisp's `renewon` and an Acolyte's `restorationon` switch it like
any autocast's ([which are refused](bare-orders.md)). The canonical order table also exposes `repair=852024`, `repairon=852025`, and `repairoff=852026`, so numeric `IssueTargetOrderById` / `IssueImmediateOrderById` resolve through the same ordinary order paths.

### Script orders

A spell's `Orderon` and `Orderoff` from a script switch its autocast as the right-click does. Measured in 1.29.2
with probe maps `ims2.j` and `aq.j` (in the spells workers' notes, run through `tools/oww.py retail`), each order by
`IssueImmediateOrder` on a unit of player 0 with the research done:

| Order | Returned | Then |
| --- | --- | --- |
| `raisedeadon` (Necromancer) | true | raised a corpse by autocast |
| `slowoff` at 0 s, `slowon` at 6 s (Sorceress beside two enemy Footmen) | true, true | no Slow until 6.48 s, then every 1.6 s |
| `healoff` at 0 s, `healon` at 5 s (Priest beside a wounded Footman) | true, true | no Heal until 5.52 s, then every 1.5 s |
| `curseoff`/`curseon`, `faeriefireoff`/`faeriefireon`, `bloodlustoff`/`bloodluston`, `innerfireon` | true | the spell cast by autocast within 4 s |
| `healon` (Priest, Heal on from birth), `innerfireoff` (Inner Fire off) | false | nothing (probe `aq2.j`) |

Each order that returned true changed the state: the units' `auto` cell turns Slow, Heal, Curse, Faerie Fire and
Bloodlust on at birth, and Inner Fire and Raise Dead start off. One that would change nothing is refused.

**The order ends at once** (#1856). Measured with `tools/parity/probes/toggle-current-order.j`, Priests given
`healoff` or `healon` by `IssueImmediateOrder`:

| Priest before the order | `GetUnitCurrentOrder` in its event | after the call | then |
| --- | --- | --- | --- |
| idle (p1) | 852065 | 0 | stands |
| fighting a Footman it took on itself (p2) | 852065 | 0 | fights on |
| walking under Move (p3) | 852065 | 0 | stops where it is |
| attacking under an Attack order (p4) | 852065 | 0 | stops, and takes on nobody with the enemy beside it |

That is [the toggle rule of #1521](instant-cast-acquire-hold.md): a unit with an order stops and holds acquisition.
The engine kept the order as current until the unit stood (a Lich fighting from birth kept `frostarmoron`, a Priest
fighting kept `innerfireon`, so its next autocast took the fight for an ordered one and gave the `attack` back), and
walked and attacked on. `unit_toggle_order` sets the hold, and `G_IssuedOrderEventRan` (`m_unit.c`) stops the unit and
ends the order once the order's own event has run, as for `stop` and `holdposition` (#1624). The player's right-click
(`g_commands.c`) publishes the same order, which ends the same way, but never stops the unit: its publish clears the
hold and nothing sets it again (whether a retail right-click stops a walking unit is not measured). An arrow's on or
off order (`unflamingattack`, `blackarrowon`) did the same in the same four states
(`tools/parity/probes/arrow-current-order.j`, #3323); ours left the arrows out. Test: `t_autocast_toggle_order.c`.

`unit_issueimmediateorder` (`m_unit.c`) hands an order no spell casts to `unit_toggle_order`, which finds the unit's
toggle or `AB_SPELL` autocast that names it on or off (`S_UnitAbilityForOrder` with `toggle`, `S_ToggleOrder`). A
toggle's own procedure answers it; an autocast is refused when `G_UnitAutocastIsOn` already answers as the order
asks, and otherwise goes to `G_SetUnitAutocast`, the right-click's switch, and the order is published as the
right-click publishes it. The unit keeps its current order. Raise Dead's and Carrion Beetles'
on and off orders pass, though a script cannot cast them ([script orders](raise-dead.md#script-orders)). Before
issue #709 a script's autocast orders returned false and changed nothing. Test: `t_script_autocast_order.c`.

### Made with its autocast on

A unit made with its default autocast on issues that autocast's on order as it is made (#938). Measured in 1.29.2 on
Lost Temple (`ai-heal-autocast.j`, `ai-heal-mana.j`, in the AI workers' notes), each event fired inside `CreateUnit`,
before it returned:

| Unit made | Orders issued |
| --- | --- |
| player 0's Priest, Sorceress, Forest Troll Shadow Priest | `healon`, `slowon`, `creephealon` |
| player 0's Footman, Paladin (no autocast) | none |
| Neutral Hostile Shadow Priest, Kobold Geomancer | `creephealon`, `slowon`, then `stop` and an order with no name |
| Neutral Hostile Paladin, Ogre (no autocast) | `stop` and an order with no name |

`G_ApplyDefaultAutocast` (`s_skills.c`), the last step of a unit's spawn, publishes the on order once it has switched
the autocast on, and ends it at once (`G_EndCurrentOrder`): `GetIssuedOrderId` reads it, `GetUnitCurrentOrder`
reads 0. Units placed with the map are made the same way; a trigger registered after them does not hear it
([a trigger registered late](trigger-events.md#a-trigger-registered-late)). Test: `t_autocast_birth_order.c`.

A creep is then made issuing `stop` (851972) and order 851974, which has no name in the order table (#982): the last
step of the spawn (`g_monster.c`) publishes both for a unit that guards its camp (`creep_guard_enabled`: Neutral
Hostile, not a building) and ends each at once. Measured on Lost Temple (`ai-heal-beat-2.j`, scene 7): an Ogre, a
Shadow Priest after its `creephealon`, and an Ogre then given `UnitAddSleepPerm(false)` (which issued nothing) each
had no current order after `CreateUnit`; a player's Footman and a Neutral Passive Sheep issued nothing. A computer
player's units issued 851974 too, each time the move its AI script gave them ended; the engine does not (#1006). Not
measured: a trained or summoned unit, and a unit given to Neutral Hostile later. `t_creep_birth_orders.c`
(`'wc3_creep_birth_orders.*'`) counts a creep's two orders and none for the others; it failed before #982.

### The creeps' Heal orders

The creeps' Heal (`Anhe`, and `Anh1` and `Anh2`, whose AbilityData `code` is `Anhe`) has orders of its own,
`creepheal`, `creephealon` and `creephealoff` (852248 to 852250), although its profile in `NeutralAbilityFunc.txt`
names the Priest's `heal`, `healon` and `healoff`. Measured in 1.29.2 on Lost Temple with probe map `ai-heal-off.j`
(in the AI workers' notes, `parity-ai-heal/`, run through `tools/oww.py retail`), Forest Troll Shadow Priests and
High Priests of Neutral Hostile made by `CreateUnit` beside a wounded Ogre:

| What | Result |
| --- | --- |
| `CreateUnit` | each priest issued `creephealon` as it was made (its default autocast) |
| `IssueImmediateOrder(u, "healoff")` | false, nothing issued, the priest healed on (every 1.53 s, `creepheal` on the Ogre) |
| `"autodispeloff"`, `"innerfireoff"` on a High Priest | false |
| `IssueImmediateOrder(u, "creephealoff")` | true, `creephealoff` issued; the priest still healed every 1.53 s |

So the order table's rows bind the class (their owner column is `Anhe` in `g_orders.c`), and
`ability_profile_order` (`s_skills.c`) passes over a profile order that is none of the rows the table gives the
ability's class: `S_AbilityOrder`, `S_ToggleOrder` and `S_ArrowTargetOrder` then read the rows, as for Cold Arrows.
Among the stock abilities only the creeps' Heal has both a profile order and class rows that differ. An autocast's
on and off rows are no cast (`G_UnitSpellForOrder` leaves them to `unit_toggle_order`). Lost Temple's own
script sends `healoff` to its Shadow Priests in `main`; the engine took it, switched their Heal off and published
the order (#873). Not settled: whether the High Priest's `false` for `innerfireoff` means "already off".
Test: `t_creep_heal_orders.c`.

### A creep's autocast switched off

A creep casts its default autocast (UnitAbilities `auto`) though a script switched it off (#939). Measured in 1.29.2
on Lost Temple (`ai-heal-autocast.j`, `ai-heal-beat.j`, in the AI workers' notes), each caster beside a wounded Ogre
of its owner:

| Caster | Order | Then |
| --- | --- | --- |
| Neutral Hostile Shadow Priest | `creephealoff` true, a second time false, `creephealon` 5 s later true | healed every 1.53 s throughout |
| player 0's Shadow Priest | `creephealoff` true | healed nobody |
| player 0's Priest | `healoff` 5 s in, true | healed every 1.53 s, then nobody |
| Neutral Hostile Kobold Geomancer, attacked by a Footman | `slowoff` true | slowed the Footman at once, as without the order |

So the order switches the autocast off as for any unit (a second off finds nothing to switch), and the creep casts
the spell anyway. `G_UnitAutocastCode` (`s_skills.c`) gives a Neutral Hostile unit with no autocast on its `auto`
ability, so its autocast turns (`G_TryUnitAutocast`, `G_TryUnitCombatAutocast`) cast it while
`G_UnitAutocastIsOn` stays false. Not measured: whether the command card shows it off, and an autocast the creep
has that is not its `auto` (Raise Dead and Replenish, switched on by the engine), which keeps the switch.
Test: `t_creep_autocast_off.c`.

The computer's Priest also heals with the switch off (#2309). Run
`python3 tools/oww.py parity tools/parity/probes/computer-priest.j --record` on Lost Temple.
Each Priest accepted `healoff` at 0.2 s and refused a second one at 6 s. Each had a paused
Water Elemental 180 away set to 250 life just after the first order. Both human targets
had 251 life at 6 s. With no AI script, the computer Priests had order 852063 (Heal).
After an intervening Inner Fire order the target had 326 life in both engines. Without
Inner Fire it had 301 in 1.29.2 and 351 here. The timing of that first heal remains open.

`G_UnitAutocastCode` gives a computer-controlled `hmpr` its authored default `Ahea` when no
autocast is selected. This leaves the switch off and keeps the existing scan, cooldown and
target selection. The result does not establish a rule for other computer casters.
Test: `t_computer_priest.c`.

## Acquisition ordering

`ai_stand()` tries the unit's autocast first, on the idle scan below, and its attack acquisition at the staggered
acquisition slot (every 500 ms at the unit's phase):

```text
idle scan due: try enabled autocast abilities
    -> if one starts an order, stop
acquisition slot: try enabled autocast abilities if the scan is due, then normal automatic attack acquisition
```

This lets a worker with an attack prefer a valid Auto Repair target over an enemy when both are available. Units with no attack can still autocast because the autocast pass occurs before the attack-capability early return.

### The idle scan

**An idle unit's autocast comes on a scan every 3.0 s from its creation, not at every acquisition slot**
([#1247](https://github.com/saschb2b/open-work-work/issues/1247)). 1.29.2 measured with
`tools/parity/probes/autocast-cadence.j`, `autocast-cadence-2.j` and `autocast-foe-cadence.j` (December 2026; the
cast's order comes about 0.5 s before its effect, the cast point):

| Case | Heal or debuff effect |
| --- | --- |
| eight idle Priests, their paused Footmen wounded 0 to 1.75 s after creation, and two wounded under Heal's 25 | all at 3.52 s after creation |
| Priests made at 0, Footmen wounded at 3.0, 4.0 to 6.0, 7.0 and 8.0 s | 3.52, 6.52, 9.52 s |
| a Priest made at t beside a Footman already wounded | t + 0.52 s (0.57 and 0.62 for t = 5 and 6 s) |
| attackless Sorceresses (Slow) and Banshees (Curse), an enemy attacking their Peasant from 3.5 to 5.75 s | ordered at 6.03 s |
| the same, the enemy from 7.25 s | ordered at 9.03 s |
| a Priest with Heal off, healon at 1.00 s, its Footman wounded at 0 | 1.63 s |
| a Priest ordered to move 20 at 0.5 s, its Footman wounded then | 1.39 s |

`unitState_t.autocast_scan` (saved, version 234) holds the next scan, 0 for the unit's `spawn_time`.
`G_TryUnitIdleAutocast` (`s_skills.c`) tries the autocast once the time is past it, then moves it on by whole 3 s
periods (`AUTOCAST_SCAN_PERIOD`). Every published order (`unit_restart_autocast_scan`, `m_unit.c`) moves it to the next
frame. So does a cast, to its cooldown's end if that is later, which keeps 1.29.2's heal every 1.53 s: the Priest's
and the creep's Heal heals again as its 1 s cooldown is ready. The orders a unit is made with do not: its autocast's
on order and a creep's guard orders leave the scan on creation (`SP_SpawnUnit` puts it back). They used to move every
later scan 100 ms late; 1.29.2's creep Geomancers and Shadowdancers ordered Slow and Curse 3.02 s after `CreateUnit`
(`creep-ai-cast-2.j`, #1247). `ai_stand` calls it every frame before the acquisition
slot, and `G_UnitAcquire` calls it in place of `G_TryUnitAutocast`. The engine tried at every slot before, 0.25 to
0.8 s after the need arose.

The combat turn below is on the same scan. In 1.29.2 a Priest attack-moving from 0 healed an ally hurt at 1.0 s at
3.1 s (`heal-repeat.j`): the order's restart at 0.1 s and one period. One ordered to attack-move as the ally was hurt
healed 0.02 s after the order. The engine healed at its next 500 ms slot. The 3 s a debuff caster waits after it was made
([Not in the caster's first 3 s](#not-in-the-casters-first-3-s)) is this scan: the Footmen of `aq2.j` arrived 0.3 to
0.5 s after the casters, past the scan at their creation, and were slowed at the next one, 3.03 s; a caster made
beside a foe already attacking casts at once. Not measured: a unit on Hold Position, which does not call the generic
autocast, and what 1.29.2 does at a scan that falls in a cooldown. Test: `t_autocast_scan.c`.

Hold Position has stable persistent no-chase state, channel interruption, queue replay, and command-card engagement, but its own stand still does **not** call generic autocast: the `A_AUTOCAST_ACQUIRE` contract has no movement-policy input and several ability implementations own their own approach/order behavior. The walk thinkers of Patrol and Follow do not call it either. What every one of them shares is the attack loop, which has the combat turn below.

## In an attack and on attack-move

A unit that is fighting gets the same opportunity as an idle one. Until this was added, a caster that had acquired a target attacked until the target died and only then had one autocast turn, and an army that travelled by attack-move, as every computer army does (`g_bot.c`), cast nothing on the way.

`G_TryUnitCombatAutocast(unit)` (`s_skills.c`) is that turn. Its autocast runs on [the idle scan](#the-idle-scan), checked every frame; the spells of a computer's or a creep's unit (`S_TryUnitAICast`) keep `ai_stand`'s acquisition slot (`G_ShouldAcquireThisFrame`: every 500 ms at the unit's own phase, [acquisition timing](neutral-creep-guard.md#acquisition-timing)). It and its windup half are called from six thinkers in `s_attack.c`:

| Thinker | When | After a cast |
| --- | --- | --- |
| `ai_melee_cooldown`, `ai_ranged_cooldown` | between two swings or shots, whatever started the attack: acquisition, retaliation, attack-move, Patrol, Follow, Hold Position or the player's Attack order | the tick ends; the target, the weapon cooldown and the retained attack-move, Patrol or Follow are untouched, and the next swing follows |
| `ai_melee` | in a swing once its hit is dealt: a unit whose swing animation outlasts its weapon cooldown chains its swings and never enters "stand ready" (#819) | as between two swings; the rest of the swing's animation is not played |
| `ai_ranged` | in a shot's windup, before its missile leaves, the autocast only (`G_TryUnitWindupAutocast`), of an attack the unit acquired itself (#1247): 1.29.2's creep Geomancer ordered Slow on its scan 0.14 s into a 0.38 s windup | the shot ends without its missile; the caster acquires afresh after the cast. Not measured: a melee swing's windup (no turn there) and an ordered attack's or attack-move's, which would resume into the windup |
| `ai_attack_walk` | while chasing a target beyond its weapon's reach, whatever started the attack | the tick ends; the chase goes on with the same target and order |
| `ai_attackmove_walk` | while walking, before the enemy scan, as `ai_stand` orders it | the tick ends; the unit walks on, and the next acquisition slot scans for enemies |

Only abilities on the shared cast processor (`AB_SPELL`) take the combat turn. `S_CastUnitTargetSpell`, `S_CastNoTargetSpell` and `S_CastPointTargetSpell` validate cooldown, mana, cast range and the target list as for a player's cast and then resolve it where the caster stands: no approach, no change of `currentmove` or `goalentity`. That is why nothing has to be resumed, why the player's own Attack order keeps its target through a cast, why a held unit never leaves its place, and why a creep stays in `CREEP_GUARD_COMBAT`: its guard phase only changes when its attack ends. A caster only casts on what is already inside the spell's cast range; it does not walk to a target.

The three autocast rows without `AB_SPELL` (Repair: `Arep`, `Aren`, `Arst`) answer `A_AUTOCAST_ACQUIRE` with an order of their own, which would replace the attack. They keep to the idle turn: a worker that is fighting keeps fighting beside a damaged building and repairs it when it is idle again. Get Corpse (`Amel`) is a spell and keeps to the idle turn by its own rule: 1.29.2's Meat Wagon on an ordered attack left a corpse beside it alone ([its orders](exhume-corpses.md#the-wagons-orders)).

Attack modifiers (Searing Arrows and its relatives) are not part of this: they apply inside the attack itself (`throw_missile`, `S_ResolveAttackHitWithArrow`) and never went through the scheduler.

After the autocast, the same turn goes to `S_TryUnitAICast`: a computer player's or a creep's unit that is attacking uses its spells that have no autocast ([spells cast by computer players and creeps](ai-spell-casting.md)). `G_TryUnitCombatAutocast` therefore no longer returns early for a unit without a selected autocast.

The chase used to have only the computer's turn (`S_TryUnitAICast`), so a player's Priest walked up and swung before
she healed anyone (issue #593). Measured in 1.29.2 with a JASS probe map: a Priest ordered to attack a Footman 1000
away, with Heal on autocast (its default) and a wounded Peasant beside her, cast Heal on the first tick of the order
before moving, took up the Attack order again after the cast and healed again whenever Heal's cooldown allowed,
chasing in between. Test: `t_autocast_chase.c`.

A buff is not cast again on a unit that carries it ([Not on a unit that has the buff](#not-on-a-unit-that-has-the-buff)), so a Sorceress in a fight slows each enemy once and moves on.

Which enemy a Sorceress slows is the subject of [Who a debuff goes to](#who-a-debuff-goes-to).

### On an attack order

A unit that attacks the unit its player's or a script's Attack or right-click named casts no autocast between its
swings. Measured in 1.29.2 with probe maps `aq.j`, `aq2.j` and `aq3.j` (in the spells workers' notes, run through
`tools/oww.py retail`), each caster of player 0 beside two enemy Footmen, 12 s a scene:

| Caster, autocast | On `IssueTargetOrder` "attack" onto an enemy in reach | Target acquired by itself |
| --- | --- | --- |
| Sorceress, Slow | none (also on "smart", the right-click) | Slow every 1.6 s |
| Banshee, Curse; Druid of the Talon, Faerie Fire; Shaman, Bloodlust | none | cast from 1.6-3.7 s |
| Priest, Inner Fire; Priest, Heal on a Footman at 50% | none | cast every 1.5 s |
| Necromancer, Raise Dead beside two corpses; Lich, Frost Armor | none | cast at 0.6 s, 1.4 s |
| Sorceress on attack-move or Patrol | Slow at 0.7 s on both | |

A Priest ordered to attack a Footman 2500 away healed the wounded Footman beside her every 1.5 s, as in the chase
above; whether a Sorceress slows while she chases was not settled (the probe's chase did not happen).
`G_TryUnitSwingAutocast` (`s_skills.c`), called by `ai_melee_cooldown`, `ai_ranged_cooldown` and `ai_melee`, skips the
autocast while the unit's current order (`G_GetCurrentOrderId`) is `attack` or `smart` and its issued target
(`G_GetIssuedOrderTarget`) is the unit it attacks; a target it acquired after the ordered one died, attack-move and
Patrol (whose orders are other or carry a point) keep the turn, and so does `S_TryUnitAICast`. Before issue #736
every attack had it. Test: `t_autocast_attack_order.c`.

## The shared acquisition

`s_spell.c` has one acquisition for unit-target autocast spells, `S_AutocastAcquire(autocastPick_t const *)`, and two entries that build its pick. It takes the spell's own target list (`targs`), range, mana cost and cooldown, runs the ability's ordinary `A_VALIDATE`, picks the first unit that passes in the pick's order and casts through `S_CastUnitTargetSpell`, so an autocast can do nothing a player's cast could not.

| Entry | Which units | Used by |
| --- | --- | --- |
| `S_AutocastAcquireUnit(caster, code, friendly, wounded, fallback)` | one side, optionally only wounded units | Heal, Spell Steal, Frenzy, Replenish, Web |
| `S_AutocastAcquireSensed(caster, code, sense)` | the units the ability's `sense(caster, code, target)` accepts | Abolish Magic, Frost Armor, Parasite, Slow, Curse, Faerie Fire |
| `S_AutocastAcquire(&pick)` | as the pick says | Inner Fire |

`autocastPick_t` (`s_skills.h`) says which unit goes first: `.order` is `AUTOCAST_NEAREST` (the default) or
`AUTOCAST_FACING` (the smallest angle off the caster's facing, the nearer on a tie), and `.caster_last` puts the
caster after every other unit whatever the order. They are independent: Heal takes the nearest unit and itself last
with `.caster_last` alone, Inner Fire sets both ([who Inner Fire goes to](#who-inner-fire-goes-to)).

A sense is the ability's reason to cast by itself, and only autocast asks it: "a unit with something to dispel", "a friendly unit". A player's cast is not held to it.

**Heal looks as far as the caster's acquire** (#1697). 1.29.2's Priest (Heal range 250), with Footman A wounded 150
away and Footman B wounded 400 away, healed A at 0.6, 2.1, 3.6, 5.2 and 6.7 s until it was full, then B at 8.7 s
and every 1.5 s after (probe `unit-autocast-idle.j`, rows `heal`, `heal-far100`, `heal-near300`). The engine
searched only the cast range and left B wounded. For `CAbilityHeal` (Ahea and its creep rows) `S_AutocastAcquire`
searches out to `max(Rng, UnitWeapons acquire)`, still nearest first, and a target beyond the cast range is given
through `S_IssueUnitTargetSpell`, which walks into range as a player's order does. Only 400 is measured: the rule
that the reach is the type's `acquire` measured centre to centre is borrowed from [Raise Dead](raise-dead.md), whose
search is the acquire. The other autocasts still search their cast range. Test: `t_autocast_heal_reach.c`.

**Heal takes the caster last** (#1864). 1.29.2's Priest at 150/290 life beside a Footman at 300/420 healed the
Footman first, at 0.02 s, then every 1.53 s (case `h2` of the probe in PR #1857). The nearest-first pick put the
caster, at distance 0, ahead of every friend, so the engine's Priest healed itself each time. `S_AutocastAcquire` now
ranks the caster behind every other qualifying unit when the pick sets `caster_last` (`autocastPick_t`, which
`S_AutocastAcquireUnit` sets for `CAbilityHeal`); with no other friend wounded it still heals
itself. Inner Fire sets it too ([who Inner Fire goes to](#who-inner-fire-goes-to)); the other self-targeting autocasts
are unchanged and unmeasured. Test:
`t_autocast_heal_self_last.c`.

### The order of an autocast cast

**An autocast cast issues its spell's target order first, as a click does** (#1610). 1.29.2 measured with
`build/retail/ac1.j` (not committed; player 0's Sorceress, two Priests, Banshee and a Lich with Frost Armor, their
autocast on beside Footmen fought by enemies of 20000 life, and a Neutral Hostile Kobold Geomancer a Footman attacks;
every issued order and spell event logged):

| Caster | `ISSUED_TARGET_ORDER` | `SPELL_CHANNEL` |
| --- | --- | --- |
| Sorceress | `slow` (852075) at the attacking enemy, 2.02 s | 2.20 s, once it faced the target |
| Banshee | `curse` (852190), 2.02 s | 2.20 s |
| idle Priest, a wounded Footman | `heal` (852063), 2.02 s; each next one 0.01-0.03 s after the last ended | 2.20 s |
| Priest | `innerfire` (852066) at the Footman, 2.57 s; then at itself, 4.25 s | 2.73 s; 4.25 s |
| Lich | `frostarmor` (852225) at the attacked Footman, 2.57 s | 2.57 s |
| creep Kobold Geomancer | `slow` (852075), 2.77 s and 23.30 s | the same instant |

`build/retail/ac2.j` then gave the order back: an attack-moving Priest's autocast Heal and an attack-moving
Sorceress's Slow each issued their order, and `attack` (`ISSUED_POINT_ORDER`, the attack-move's point) again as the
cast's order ended, 1.0 s after the effect; the Priest's next `heal` came 0.01-0.03 s after that `attack`. A Priest
under a script's Attack order on a unit, and one under Move, healed nobody on the way.

`G_TryUnitAutocast` (`s_skills.c`) runs the ability's `A_AUTOCAST_ACQUIRE` under `S_SpellIssues`, so the cast's
`spell_cast_begin` publishes `S_AbilityOrder`'s order at its target before it turns and winds up, as a computer's own
casts do (#872). The engine published the spell's events alone. Repair answers with an order of its own and starts no
cast there. The cast thinker keeps `channel_t.issued` (save 242), and:

- the order an interrupting cast gives back (`spell_resume_order`, `s_spell.c`) is published again as it resumes:
  `attack` at `unitOrders_t.attackmove_origin` for an attack-move, `attack` at the unit for an attack order; an
  instant cast (`spell_cast_now`) gives it back at once;
- an autocast Heal is no ordered Heal: its order ends at the cooldown and the next autocast picks and issues `heal`
  again, where an ordered Heal repeats under its one order ([heal-repeat.j](#the-idle-scan), #1247).

The Lich's Frost Armor on its attacked Footman is [an attack's damage point](#when-frost-armor-is-cast) (#1631). Not
settled: a Patrol or Follow whose acquired attack a cast interrupted issues nothing on resuming (`/* TODO: */`).
Tests: `t_autocast_order_event.c`, `wc3_save.autocast_cast_issued_round_trip`.

### Who a debuff goes to

Storm Crow Faerie Fire (`Afa2`) has **Always Autocast** (`Fae2`, DataB) set. It can pick an idle enemy.
When Enchanted Crows (`Reec`) unlocks that selected autocast, the next frame can scan again. In 1.29.2
the crow facing a paused Footman 300 away had already spent 45 mana and applied `Bfae` half a second after
research. Both `IssueTargetOrder` and order ID 852149 then returned false during cooldown. With autocast off
both succeeded. The order name was correct throughout (#2244, `tools/parity/probes/ability-requires.j`,
`wc3_faerie_always.*`).

Slow, Curse and ordinary Faerie Fire go only to an enemy attacking a unit of the caster's own player or of an ally;
Inner Fire only to a friend that is attacking. Measured in 1.29.2 with JASS probe maps (`sl1.j` to `sl4.j` in the
spells workers' notes; 0.02 s timer, damage events, `GetUnitCurrentOrder`), a Sorceress with Slow on by default and
no attack of her own beside Footmen with acquisition range 0:

| The enemy Footman | Slowed |
| --- | --- |
| attacking her Peasant, her house or her own Footman (melee, also through an attack-move that acquired it) | yes |
| attacking an allied player's Peasant | yes |
| attacking her | yes |
| walking to her Peasant 2800 away under an Attack order, as it passed her | yes, before its first swing |
| standing, holding position, or attacked by her and not hitting back | no |
| walking past under a Move order | no |
| attacking another player's Peasant, a hostile or a passive neutral's | no |

A Banshee's Curse and a Druid of the Talon's Faerie Fire went to the Footman attacking her Peasant and not to an
enemy Footman holding position nearer. A Priest with Inner Fire put it on a Footman of hers fighting, and not on
one walking past under a Move order inside 500 while she was off cooldown; it went on that one after its first
swing. Heal is not held to this: a wounded friend is healed whatever it is doing.

`S_AutocastFoeSense` (Slow, Curse, Faerie Fire without `Fae2` and their creep aliases) asks `S_UnitAttackTarget(target)`, the
unit it chases or swings at by an order or an acquisition, and takes the enemy when that unit is a friend of the
caster (`S_SpellIsFriend`: her own player or an ally). `S_AutocastFighterSense` (Inner Fire) takes a friend with
an attack target, the caster included ([who Inner Fire goes to](#who-inner-fire-goes-to)). The engine took any unit
of the side in range ([#622](https://github.com/saschb2b/open-work-work/issues/622)).

- Not measured: whether a friend still walking to its target counts for Inner Fire (the engine counts it,
  `BZ_COMPAT_GUESS` at `S_AutocastFighterSense`), and whether Spell Steal, Frenzy, Replenish and Web follow the
  rule (they keep the side filter).
- After a Slow she slowed the next enemy as soon as its 1 s cooldown allowed.
- A Sorceress under a player's Attack order slowed nobody, not even the Footman she attacked that was attacking her
  Peasant: [On an attack order](#on-an-attack-order).

The `curse-unit` scene of `tools/parity/probes/unit-buff-timers.j` (#2291) includes the map's own
creeps. Register `EVENT_UNIT_ACQUIRED_TARGET` on the map's Neutral Hostile units and log
`GetEventTargetUnit` alongside the probe's `GetSpellTargetUnit`. The Gnoll Assassin at (121, -45)
acquires player 0's Footman at (-350, 0) on tick 3 in 1.29.2. Here the camp acquired on tick 1,
before the Banshee at (550, 0) took her creation scan in the same pass. She cursed the Gnoll
on tick 8 and refused the scripted order on tick 10.

`curse_foe` excludes that first contact from the creation scan. `G_TryUnitIdleAutocast` has
already advanced the deadline by one scan period when the ability picks. A guard enters combat
with its guard clock set to the current time. Damage refreshes that clock too and stamps
`hurt_time`, so a hit in an established fight still permits Curse. The probe now matches
1.29.2 on both orders and targets, player 27's Footman and Paladin, with `Bcrs` one tick
after each effect. Run `wc3_curse_contact.*` for the first contact and established fights.

#### Not in the caster's first 3 s

**The wait is the autocast scan, not an age** ([#1247](https://github.com/saschb2b/open-work-work/issues/1247)). A
caster made beside an enemy already attacking its side casts at its first scan, right after it is made
(`tools/parity/probes/autocast-birth-foe.j`): Sorceresses made at 1.0, 1.5 and 2.0 s, with their attack or without
it, ordered Slow 0.03 s after they were made, and Priests made beside a wounded Peasant ordered Heal 0.03 s after. The
casters below met their foes 0.3 to 0.5 s after they were made, past that first scan, and so cast at the next, 3 s
on ([the idle scan](#the-idle-scan)). `AUTOCAST_FOE_AGE`, a 3000 ms age before `S_AutocastFoeSense` took a target,
is gone. Not explained: the Shaman's Bloodlust at 1.67 s below, off the scan.

A caster whose foes came after it was made ordered its first Slow, Curse or Faerie Fire 3 s after. Measured with probe maps `aq2.j` and
`aq4.j` (run through `tools/oww.py retail`): each caster of player 0 had two enemy Footmen made 0.3 or 0.5 s after it,
which it fought from then on, and the effect time minus the caster's cast point (`castpt`) is when the cast was ordered:

| Caster, made at | First effect | Cast point | Ordered after it was made |
| --- | --- | --- | --- |
| Sorceress, at initialization (three of them) | 3.48 s | 0.45 s | 3.03 s |
| Banshee, Curse, at initialization | 3.52 s | 0.5 s | 3.02 s |
| Druid of the Talon, Faerie Fire, at initialization | 3.73 s | 0.7 s | 3.03 s |
| Sorceress at 0.5, 1, 2, 3 s | 3.98, 4.48, 5.52, 6.52 s | 0.45 s | 3.03-3.07 s |

Friendly autocasts were not held: a Priest made at initialization healed at 0.52 s, a Shaman's Bloodlust went out at
1.67 s, and the units fought from 0.4-1.0 s on. Before issue #737 the first acquisition slot cast. Tests:
`t_autocast_birth_delay.c` (a caster made beside a foe), `t_autocast_scan.c` (foes made after it).

### Who Inner Fire goes to

**Inner Fire goes first to the fighting friend the Priest faces, and to the Priest itself last** (#1856). Measured in
1.29.2 with `tools/parity/probes/autocast-friend-pick.j` (scenes i1 to i12, the Priest facing east unless noted, its
Footmen attacking paused enemies):

| Scene | 1.29.2, first then second | Engine before |
| --- | --- | --- |
| i6, i7: Footmen at 0° 400 off and -45° 283 off, made in either order | 0°, then -45° | -45° (nearer), then 0° |
| i8: 0° 300 off, -63° 335 off, 34° 541 off | 0°, then 34° (541 off, past the 500 range) | -63°, then 0° |
| i11: facing west, one 300 west, one 250 east | west, then east | east, then west |
| i5: the Priest alone, attacking | the Priest | none |
| i2, i4: one Footman fighting, the Priest attacking | the Footman, then the Priest | the Footman only |

Inner Fire's procedure (`s_human_abilities.c`) calls `S_AutocastAcquire` with `AUTOCAST_FACING` and `.caster_last`;
`S_AutocastFighterSense` takes the caster when it attacks; and Inner Fire searches as far as the caster's acquire, as
Heal does (#1697). In i4 the Priest's second cast also needed its `innerfireon` order to end ([script
orders](#script-orders)). The first cast came at 3.02 s in 1.29.2 and 3.20 s in the engine, the second at 4.54 s
against 6.30 s: the autocast scan's cadence, not the pick. i8's second cast went to the -63° Footman, which walks
toward its enemy and comes to stand 21° off the Priest's facing; in 1.29.2 it never swung. Test:
`t_inner_fire_facing.c`.

### Not on a unit that has the buff

In retail an autocast buff is not cast on a unit that already has it: a Sorceress slows each attacker once and turns to the next unslowed one, Priests do not stack Inner Fire, Banshees do not re-Curse. Both entries pass over such a unit before the ability's own validation, which accepts it because a player's cast may refresh a buff. Without this the nearest unit was cast on again after every cooldown while it stayed in range: a Sorceress on attack-move slowed one flyer ten times and reached the next enemy with no mana.

"Has it" comes from the data: `S_SpellTargetHasOwnBuff(target, code)` is true when the unit carries the first `BuffID` token of any level of the ability's `AbilityData.slk` row. So a creep alias (`ACsw`, `ACcs`, `ACff`, `ACif`, `ACf2`, `ACpa`, `ACwb`) and a map's own alias with a buff of its own work without a table, and a caster at level 1 passes over a unit carrying level 2's buff.

- Only the first token counts. Later ones name what lands on other units: Frost Armor's `BUfa,Bfro` slows the attacker with `Bfro`, Parasite's `BNpa,BNpm` marks the minion, Web's `Bwea,Bweb` is the air and the ground bind and Web only reaches flyers. A friend slowed by an enemy's Frost Armor still gets Frost Armor.
- Only the ability's own buff counts: a map's Slow that applies its own buff still goes on a unit slowed by a stock Sorceress.
- A row without `BuffID` has nothing to ask. In 1.29.2 every autocast buff row has one in both the Reign of Chaos and The Frozen Throne tables (checked with `mpqtool cat 'Units\AbilityData.slk'`); the per-file fallbacks for older data where it is blank (`human_buff`, `melee_buff`, `frost_armor_buff`) are not consulted here.
- Heal's row names `Bhea`, but Heal applies no status, so it keeps going on a wounded unit; the `wounded` filter keeps it off a unit at full life.
- A buff about to run out is never refreshed by autocast. Retail may refresh one shortly before it expires; when is not known (`BZ_COMPAT_GUESS` at the check in `S_AutocastAcquire`).

The abilities with their own acquisition follow the same rule: Bloodlust asks `S_SpellTargetHasOwnBuff` among its attacking friends (it knew only the stock `Bblo` before), Barkskin still checks `Bbar` itself. Web used its own pick of the first enemy flyer in entity order, webbed or not, and now goes through `S_AutocastAcquireUnit`. Frost Armor's and Parasite's senses asked the same question through `S_SpellStatusIsNew`, which is gone; they keep only the side.

Unholy Frenzy, Cripple and Rejuvenation have no autocast in 1.29.2 (no `AB_AUTOCAST` row, no `Orderon`), so the rule does not concern them.

The computer players' spell policy ([spells cast by computer players and creeps](ai-spell-casting.md)) keeps its own `S_AICastWasted`: it asks every BuffID token of the current level, which is right for its stuns and area spells. Its friendly buffs (Anti-magic Shell) are spells without autocast; an autocast buff is left to the scheduler and this rule.

### `self` in a target list

`self` is a side of its own, beside `friend`, `player`, `ally`, `enemy` and `neutral`. `S_SpellAllowsAreaTarget` reads it: the caster passes a list that names it, and a list that names it and no other side reaches the caster alone. In 1.29.2 three rows are like that: Frenzy `Afzy` (`air,ground,self`), Mana Shield `ANms` and Chemical Rage `ANcr` (`self`). Frenzy asks for no target: 1.29.2 casts `frenzy` from `IssueImmediateOrder` and refuses it at any unit, the caster included (`spell-order-targets.j`, #3065).

The acquisition skipped the caster whatever the list said. It now takes it:

- where the list names `self` alone, for both entries: a Quilbeast (`auto=Afzy`) puts Frenzy on itself;
- where the list names `self` beside other sides, for a sensed ability: a Lich or a creep shaman armors itself too.

The side filter of `S_AutocastAcquireUnit` still skips the caster in the second case, as it did before, though Heal's list names `self`. A retail Priest inner-fires itself when it attacks, after its friends ([who Inner Fire goes to](#who-inner-fire-goes-to)), and heals itself after its wounded friends (probe h2, #1696).

## Abolish Magic, Frost Armor, Parasite and Frenzy

These are the default of eleven stock units and could not be switched on: their registry rows had no `AB_AUTOCAST`, or the procedure passed the autocast messages to `CAbilitySimpleSpell`, which refuses them. Each procedure now answers `A_AUTOCAST_ACQUIRE` itself and hands the selection messages to `CAbilityModalSpell`.

| Ability | Rows | Default of | Autocast goes on |
| --- | --- | --- | --- |
| Abolish Magic | `Aadm`, `ACdm`, `ACd2`, `Andm` | Dryad `edry`, `ners` (`ACdm`), `nwgs` (`Andm`) | an ally with a negative buff, an enemy with a positive buff; never an enemy summon for being one (#2270) |
| Frost Armor | `AUfu`, `ACfu`, `ACf2` | `nfps`, `nlrv`, `nvdg`, `nwzr` (all `ACf2`); the Lich learns `AUfu` (`undead.ai`, levels 2, 7 and 9) | a friend an enemy attack reaches, the caster included, without Frost Armor ([when](#when-frost-armor-is-cast)) |
| Parasite | `ANpa`, `ACpa` | `nnsu`, `nnsw`, `nerd` (`ACpa`) | an enemy without the parasite |
| Frenzy | `Afzy` | Quilbeasts `nqb2`, `nqb3`, `nqb4` | the Quilbeast itself |

`AUfa` and `ACfa`, the Frost Armor rows without "(Autocast)" in their name, stay manual.

Which unit goes first where several qualify is not in the data: for Abolish Magic and Parasite the nearest does, as for the other autocast spells (`BZ_COMPAT_GUESS` in their senses). Frost Armor was measured and waits for an attack ([when Frost Armor is cast](#when-frost-armor-is-cast)).

### When Frost Armor is cast

**Frost Armor goes on a friend at the instant an enemy attack on it reaches its damage point** (#1631). Measured in
1.29.2 with `tools/parity/probes/autocast-friend-pick.j`: Liches of player 0 that learned `AUfu` and switched it on
with `frostarmoron`, one scene each, player 1's units attacking whom the scene says; times from the attack's start:

| Scene | 1.29.2 orders `frostarmor` |
| --- | --- |
| a Footman swings at the Lich's Footman (f2) | at the Footman, 0.50 s in |
| a Grunt swings (f9) | at the Footman, 0.33 s in |
| a Rifleman shoots from 400 off (f10) | at the Footman, 0.17 s in: the shot's launch, not its landing |
| a Footman swings at the Lich (f3) | at the Lich itself |
| two Footmen attacked (f5, f7, f8) | at the one hit first; at the other at a hit after the 2 s cooldown |
| an idle Footman nearer than the attacked one (f6) | at the attacked one only |
| an idle Footman (f1); one attacking a paused enemy (f4) | none in 12 s |

A Lich that had taken on the enemy itself cast as well (f2, f9, f10). `damage_target` and `throw_missile`
(`s_attack.c`) call `S_AttackDamagePoint` (`s_skills.c`) where the swing hits or the missile leaves. Every friend of
the victim with its autocast on, the victim included, gets `A_FRIEND_ATTACKED` with the victim, under
`S_SpellIssues`, when it stands or fights a unit it acquired, and is not winding up a cast. A fight its player
ordered keeps its swings ([on an attack order](#on-an-attack-order)). `CAbilityFrostArmor` answers it through
`S_AutocastAcquireSensed`, with the victim the only unit its sense accepts, so the target list, range, mana, cooldown
and the buff rule stay the cast's. It no longer answers `A_AUTOCAST_ACQUIRE`. The engine cast it on the idle scan at
the nearest friend without the buff, so the Lich armored itself at 0.10 s and an idle friend at 3.3 s.

Only Frost Armor answers the message. Other autocasts may follow the same event where 1.29.2 shows them waiting for
an attack. The caster's state is the test, not its current order (which `frostarmoron` held until the Lich stood,
before [script orders ended at once](#script-orders), #1856). A caster walking under an order is not told
(`BZ_COMPAT_GUESS`, not measured).

`frostarmoron` itself was refused before: the order table binds the `AUfu` class to `frostarmor` alone, and the rule
that keeps a creep Heal on `creephealon` (#873) threw the profile's `Orderon` away too. `ability_profile_order` keeps
a profile's `Orderon` and `Orderoff` when the order table binds the class to one order. Tests:
`t_frost_armor_autocast.c`.

### Abolish Magic is cast on one unit

The rows have `Rng1=500` and no `Area1`, and `DataA` is Mana Loss (0 in every stock row), `DataB` Summoned Unit Damage. The registry rows were point-target and the effect searched `Area1` around the point and read `DataA` as a target count, so with stock data it reached only a unit standing exactly on the point. The rows are `SPELL_TARGET_UNIT` now and the effect is applied to the target: a friendly unit loses its negative buffs, any other its positive ones, and a summoned unit of another side takes `DataB`. `DataA` is not applied.

Abolish Magic has no cooldown (`Cool1=0`), so a Dryad with mana casts it at every acquisition slot (500 ms) while a unit qualifies, and not at all when none does.

A hostile summon is no reason to autocast (#2270, `tools/parity/probes/abolish-autocast.j`, Dryads with Abolish researched and 1000 mana). 1.29.2's Dryad never autocast at a Water Elemental 250 to 300 away, whether a script marked it summoned (`UnitAddType`), gave it a timed life or an Archmage summoned it, and an ordered cast landed once and was not repeated. On its 3 s scan it took Inner Fire off an enemy and Slow off a friend. Ours cast at the summon until it died. `abolish_autocast_sense` asks only for a buff to take off; `S_DispelSense`, which the computer's Purge and Dispel Magic ask (`s_ai_cast.c`), still counts the summon. The research matters for a probe: without `Resi` every Abolish order is refused, in both games.

What it removes depends on each buff's side, which is not a column of `AbilityBuffData.slk`: a status has the side its producer set, else its buff's side from the target lists of the abilities that apply it ([Buff sides](dispel-magic.md#buff-sides)). A buff with neither, such as the engine's stun `Bstu`, is left alone by Abolish Magic, by hand or by autocast.

### Not covered

- The `...on` and `...off` order strings `autodispelon`, `parasiteon` and `frenzyon` are in the order table but, as for `healon`, no procedure answers them; the command card and `G_SetUnitAutocast` are the ways in. `frostarmoron` and `frostarmoroff` switch the Lich's `AUfu` ([when Frost Armor is cast](#when-frost-armor-is-cast)).
- Frenzy's `DataB` (Movement Speed Increase) is applied as movement speed by `status_apply_authored_modifiers` ([Which field holds a movement-speed bonus](unit-stat-modifiers.md#which-field-holds-a-movement-speed-bonus)); `S_FrenzyArmorDelta` returns 0.

## Auto Repair target policy

Repair implements Warsmash's `NEARESTVALID` policy for units:

1. Read the worker's normal acquisition range with `G_AcquisitionRange()`.
2. Enumerate nearby edicts in a box expanded by the worker collision radius.
3. Reject candidates that the existing Repair rules do not accept.
4. Rank valid candidates by collision-aware edge distance:

```text
max(0, center_distance - worker_collision - target_collision)
```

5. Issue the ordinary `repair` entity-target order for the nearest candidate.

The acquisition range is a discovery radius, not Repair cast range. Once the normal Repair order is issued, `s_repair.c` remains authoritative for building-footprint or live mechanical-unit approach routing, `Rng` plus floating-target `DataE`, work animation, completed-target costs, Human paused-construction/power-building rules, failure, completion, and Shift-order continuation.

Auto Repair uses the same high-confidence Repair validator as explicit orders. Authored stock-style `targs` can therefore admit completed Friend structures and damaged mechanical non-buildings, including `ground`/`air` and Ancient/Non-Ancient classification restrictions; sparse rows still fall back to the legacy building-only policy. Human power building remains owner-only, and Auto Repair never power-builds: a construction whose builder is at work is no autocast target (`construction_has_builder`), because 1.29.2's idle Peasant with Repair autocast on got no order beside a Barracks another Peasant built for its whole 60 s (#1606, `t_autorepair_construction.c`). Warsmash's helper rule had the computer's Barracks done in 55.7 s. Destructible Repair and complete generic target-mask semantics remain separate gaps.

## Repair cancellation and replacement orders

Repair cleanup must not destroy state already installed by the replacement order. Move/Attack/Follow paths can install their new goal before `unit_setmove()` switches away from the Repair move, and that switch calls `S_CancelRepair()`.

`S_CancelRepair()` therefore clears `goalentity` only when it still names the Repair-owned target. If a replacement order has already installed a different goal, that goal is preserved. Conversely, an ordinary Stop/stand transition still retires the old Repair target.

This ownership rule prevents the previous crash where Move installed a waypoint, Repair cancellation nulled it, and the new movement behavior subsequently dereferenced the missing goal.

## Diagnostics

Autocast investigative diagnostics are compile-time disabled in normal builds. Build the WC3 game module with `WC3_DEBUG_AUTOCAST` defined, then opt into runtime verbosity with:

```text
+set wc3_autocast_debug 1
```

Level 1 reports toggle/acquisition/Repair lifecycle summaries. Level 2 also reports every Auto Repair candidate and its rejection reason. Without `WC3_DEBUG_AUTOCAST`, neither the diagnostic CVar lookup nor the per-order/per-candidate tracing is compiled into the game module.

Useful prefixes:

```text
WC3_AUTOCAST
WC3_AUTOREPAIR
```

Typical level-2 candidate output distinguishes reasons such as full health, wrong owner, construction state, missing Repair code, and ordinary Repair target-rule rejection. Keep this logging behind both the `WC3_DEBUG_AUTOCAST` compile-time guard and the runtime CVar; do not add unconditional per-frame acquisition logs.

## Tests

Focused coverage lives primarily in `games/warcraft-3/game/tests/t_building.c` and `tests/test_net.c` and covers:

- typed `UnitAbilities:auto` / `udaa` default-active rawcode decoding;
- spawn-time default autocast initialization and command-card active state;
- Repair toggle state and `repairon` / `repairoff`;
- command-card secondary command serialization and active state;
- client right-click dispatch/consumption;
- nearest valid damaged building selection;
- nearest valid damaged mechanical-unit selection;
- Friend/allied completed-target validation without stealing active Human construction ownership;
- `DataE` naval range only for `float` mechanical targets;
- canonical numeric `repair` / `repairon` / `repairoff` order IDs;
- collision-aware acquisition of a large nearby building whose centre lies outside `uacq`;
- ignoring a nearer full-health building;
- autocast before idle auto-attack, with attack fallback when autocast is off;
- routing automatic/manual Repair through the normal target-order path;
- Shift-queued Repair;
- moving away while repairing without losing the replacement goal;
- normal Repair cleanup still clearing a Repair-owned goal.

`games/warcraft-3/game/tests/t_autocast_default.c` covers the default itself:
a creep alias and a map's own alias of `auto` selected at spawn, a default that
waits for its research and comes on when it completes, a toggle winning over
the default, and an illusion with and without `IllusionsGetAutocast`.

`games/warcraft-3/game/tests/t_autocast_combat.c` covers the combat turn through the ordinary thinkers, never by
calling the scheduler: a Priest that acquired an enemy heals an ally wounded during the fight and lands its next
hit, with a missile and with a melee weapon and on the player's Attack order; a Sorceress on attack-move slows a
flyer she cannot attack and walks on, then slows and attacks a ground unit with the attack-move retained; a creep
caster heals its camp mate and stays in `CREEP_GUARD_COMBAT`; with the autocast off nobody casts; and a worker
with Auto Repair stays in its attack beside a damaged building.

`games/warcraft-3/game/tests/t_autocast_handlers.c` covers the four abilities above, each cast by the idle thinker
in simulation frames: the stock units' defaults on at spawn through the alias they carry; a Dryad taking a
Sorceress's Slow off an ally and not casting again; an enemy's buff, and an enemy summon left alone until ordered; Abolish Magic refusing a
point and reaching one unit; a creep shaman's Frost Armor on itself and an ally, each attacked, once each; a Lich with two points
in `AUfu`; Parasite on each enemy once; and a Quilbeast's Frenzy on itself, which a player cannot put on its
neighbour.

`games/warcraft-3/game/tests/t_autocast_slow_target.c` covers [who a debuff goes to](#who-a-debuff-goes-to): Slow,
Curse and Faerie Fire passing over an idle enemy and one attacking another player's unit, and reaching one attacking
the caster's Peasant, an ally's Peasant or walking to attack; Inner Fire reaching a friend once it attacks.

`games/warcraft-3/game/tests/t_autocast_no_rebuff.c` covers the buff rule with stock-shaped rows, one case per
autocast buff class and its creep alias (Slow, Inner Fire, Curse, Faerie Fire, Web, Frost Armor, Parasite and a
map's Slow): the nearer of two targets carrying the buff, the farther one gets it and the nearer one's buff is not
refreshed; every target carrying it, nothing is cast. It also covers a map's own buff id against a stock one, the
buff of another level, a frenzied Quilbeast, Heal passing over a unit at full life and a map's Bloodlust.

## Mixed selected-subgroup state

For a focused multiselection subgroup, the command card treats autocast as active only when every controllable selected unit of that unit type that owns the ability has autocast enabled. A mixed subgroup therefore presents the autocast button as off.

Right-click uses that aggregate state as the requested destination rather than inverting each unit independently:

```text
off, off, off -> on, on, on
on, off, on   -> on, on, on
on, on, on    -> off, off, off
```

Units outside the focused type subgroup are unchanged, even when custom object data gives them the same autocast ability rawcode. This keeps the visual state and issued subgroup command consistent regardless of which member currently owns selection focus.

`SetPlayerAbilityAvailable(player, rawcode, false)` is checked by shared command,
order, validation, execution, and autocast dispatch. It does not simulate a
per-unit `A_DISABLE` event, because availability belongs to the player while
the ability lifecycle belongs to each unit. Ability effects that persist or
update over time must check availability in their owning update/damage path or
define a specific inverse when disabled. Current examples include Blight
Growth (`Abli`) pausing its growth tick, Mana Flare (`Amfl`) stripping its
channel status through `A_DISABLE`, and Moon Well effects releasing their
presentation when the ability is explicitly removed. This player-wide native
does not currently walk every owned unit to reverse an already active effect;
new persistent effects must specify and test that policy.
