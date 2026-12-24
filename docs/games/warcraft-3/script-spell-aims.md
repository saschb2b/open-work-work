# What A Script May Aim A Spell At

`IssueTargetOrder`, `IssuePointOrder`, `IssueImmediateOrder`, their `ById` forms and the group natives, each with a
spell's order ([#3065](https://github.com/saschb2b/open-work-work/issues/3065)). Measured in 1.29.2.

## Which order a spell takes

| The spell takes | `IssueTargetOrder` on a widget | `IssuePointOrder` | `IssueImmediateOrder` |
| --- | --- | --- | --- |
| a point (Flame Strike, Silence, Blink, Dispel Magic) | **a point order at the widget's place**, on any unit, building, item or tree | cast there | true, casts nothing, the unit stops |
| a unit or a point (Shockwave, Carrion Swarm, Kaboom!, Mass Teleport) | a target order on what its list takes; on anything else a point order at its place | cast there | the same |
| a unit (Storm Bolt, Polymorph) | a target order on what its list takes, else false | false | the same |
| nothing (Thunder Clap, Frenzy, Replenish) | false | false | cast |

A refused order fires no event and leaves the unit's order alone. Without the mana, or on cooldown, every form answers
false.

**The point is taken once, as the order is given.** The unit may walk off, die, be hidden or be removed: the cast goes
to where it stood. `GetOrderTarget` and the other target getters are null in the event, which is the point one, and
`GetOrderPointX/Y` hold the place. `GetSpellTargetUnit` is null in the cast's events. `GroupTargetOrder` does the same
for each unit.

**The issued event comes first**, before the cast's CHANNEL and CAST, also when the caster walks into range.

`IssueInstantTargetOrder` and `IssueInstantPointOrder` with a spell's order and a unit for the item answer false.

### Spells with a rule of their own

| Spell | 1.29.2 |
| --- | --- |
| Kaboom! (`Asds`, `Asdg`) | A flyer, an invulnerable or dead unit, an item or a unit outside the list: the ground under it, which it does not follow. `Asdg` ordered on itself goes off at its own place; `Asds`, whose list names no side, takes itself as the target. It fires ENDCAST and no FINISH, as the caster died. With a unit standing on the place it gives up beside it, alive, its order over within 2.2 s of an order 300 away. It stood 80 to the side there, in line with the place; here it walks on round the unit for up to 0.8 s (#3099) |
| Mass Teleport | No creep or other neutral unit, no enemy and no flyer is a destination. Ordered on one of them, or on the caster itself, it is a point order there and goes to the nearest own unit within 1000; with none it is refused ([destinations](mass-teleport-channel-cleanup.md)) |
| Dark Conversion (`ANdc`) | Only a unit of race `commoner` (`DataA1`), any owner |
| Dark Ritual (`AUdr`) | Only an own unit classified undead |
| Devour | Level 5 (`DataA`) is the limit for creeps, naga and demons of every owner, not for a unit of the four playable races. Takes Neutral Passive. Needs the cargo hold `Advc` |
| Doom | An own and a neutral unit too |
| The creeps' Lightning Shield | Not the caster itself, nor [the wand's user](stock-item-spells.md#uses-taken-and-refused) |
| Frenzy, Replenish Life and Mana (`Arpb`) | No target: they work on the caster, or around it |
| The Acolyte's Sacrifice (`Alam`), Spirit of Vengeance (`Avng`) | No script order at all, as [Raise Dead](raise-dead.md#script-orders) |
| Breath of Frost (`ACbf`) | Answers `breathoffrost`, not the `breathoffire` of its profile. A cone like Breath of Fire's: `DataA1` at once, `DataE1` each second from its buff, own units spared; at a unit it breathes at the unit's place ([#3095](https://github.com/saschb2b/open-work-work/issues/3095), `s_breath_of_frost.c`) |
| The Rune of Shielding's spell (`ANse`) | Answers `spellshieldaoe` (852572) |
| Dark Portal (`ANdp`) | Answers `darkportal` (852229), which its profile does not name; the troops step out at the point ([#3154](https://github.com/saschb2b/open-work-work/issues/3154), `summon-spots.j`) |
| Finger of Death (`ANfd`, the creeps' `ACfd`) | Answers `fingerofdeath` (852230), which its profile does not name; no Hero is a target ([#3177](https://github.com/saschb2b/open-work-work/issues/3177), `finger-of-death.j`). It takes an own unit and the caster itself (`order-names.j`) |
| Rain of Chaos (`ANrc`, `ANr3`) | Answers `rainofchaos` (852237), which its profile does not name: at a point, and at any unit or without a target as a point spell does ([#3261](https://github.com/saschb2b/open-work-work/issues/3261), `order-names.j`) |
| Preservation (`ANpr`), Sanctuary (`ANsa`) and Shadow Sight (`Ashs`), given to a unit | Answer `preservation` (852568), `sanctuary` (852569) and `shadowsight` (852570), which no profile names. A Sorceress refused the first two at a Footman, own or enemy, and took the third at an enemy (#3261) |
| Force of Nature (`AEfn`, `ACfr`) | At a place without a tree the order is taken: its point event, CHANNEL, FINISH and ENDCAST run inside the call and nothing is cast. Not measured: its mana, which stays here, and a place out of range, which is refused here ([#3099](https://github.com/saschb2b/open-work-work/issues/3099)) |

## The engine

`G_ScriptTargetOrder` (`units/g_script_order.c`) is behind the target natives. When the unit refuses the target order
and its spell for that order takes a point (`order_takes_point`), it gives the point order at the widget's place. It
used to stop at the refusal, so a map's trigger that orders `flamestrike` on the unit that entered a region cast
nothing. A player's click does not come through here.

`S_IssueSpellOrder` (`skills/s_spell.c`) carries the order to the cast, which publishes it in `spell_publish_issued`:
as the cast begins, or as the walk into range starts. `unit_issue_target_order` and `unit_issue_point_order` published
it once the cast function had returned, so a trigger saw CHANNEL and CAST first, and a cast with nothing to wait for
left its order current after it was over.

## Still different

- Breath of Frost's buff: whether it slows, and whether it hurts a last time when `Dur1` ends, are not measured.
- The commands that need a target (`attack`, `move`, `patrol`, `repair`, `harvest` and others) answer true without one
  in 1.29.2, fire the event and stop the unit. Here they answer false.
- An arrow ordered at the archer itself: 1.29.2 takes the order, and it ends 1.4 s later. Here it is refused.

## How it was measured

```sh
python3 tools/oww.py parity point-order-unit --ensure --timeout 240     # the cast after the order: walk, death, removal
python3 tools/oww.py parity spell-order-forms --ensure --timeout 240    # each form, every kind of widget
python3 tools/oww.py parity spell-order-targets --ensure --timeout 240  # unit spells on each side
python3 tools/oww.py parity spell-order-rest --ensure --timeout 240     # Kaboom!, neutral and instant natives
python3 tools/oww.py parity mass-teleport-aims --ensure --timeout 240   # where Mass Teleport goes
python3 tools/oww.py parity devour-levels --ensure --timeout 200        # whose level Devour counts
python3 tools/oww.py parity order-names --ensure --timeout 240          # spells whose profile names no order
```

One row per order: the answer, the order current after the call, then the events in their order (`t`, `p`, `i` for the
issued target, point and immediate event with its id).

Tests: `tools/oww.py test wc3-engine 'wc3_script_spell_aims.*'`.
