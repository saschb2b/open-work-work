# Hero Siege Maps

One to eight players each pick a hero and defend a castle against waves that grow every minute. Between waves they
buy items and kill bosses; the game ends in victory after the last boss, or in defeat when the castle falls. This page
is the hero-siege genre check of the [custom-map sweep](custom-map-compatibility.md#genre-checks).

Maps (epicwar ID): X Hero Siege 3.12 (496, most downloaded), 3.28 (14722), 3.45 (112448), 10.0.2 (237320, latest of
the original line) and X Hero Siege F-Day v20.83 AI (357846, the latest fork). Checked 2026-12-06 in TFT with the
single-player lobby below, a scripted hero ([driving a run](#driving-a-run)) and `com_fast_forward`.

## Steps

| Step | Status |
| --- | --- |
| Mode and difficulty dialogs | Works. Unanswered, the map's 15 s timer compares a null `GetClickedButtonBJ` with a null button global and picks Double Heroes mode, as on retail; difficulty stays Level 1 Extreme (3.12's `O48120 = 1`), the easiest. The buttons' coloured hotkey letter follows the text with no gap, as on retail. |
| Hero pick (select one of Player 9's heroes twice) | Works in every version. Fixed in PR 79: selection events belong to the selecting player, and a click on a selected unit selects it again ([selection events](selection-and-control.md#jass-selection-events)). |
| Waves spawn and attack-move to the castle | Works. With a single-player start, 6 to 9 attackers reach the castle by the second minute and the map reports the siege. A plain `+map` starts single player as well, as 1.29.2's `-loadfile` does; it kept all eight user slots playing until then, so eight players' waves arrived at once. |
| Hero fights, casts, levels, dies and revives | Works: a Paladin with instant kill reached level 11 in 3.12; on death the map takes its 10000-gold penalty and revives the hero after two minutes. Combat on custom units depends on map weapon overrides (PR 80). |
| Hero abilities (custom rows on stock codes) | Works for the registered codes; the map's aliases resolve through `code=` ([custom-map script contracts](custom-map-script-contracts.md)). |
| Shop items and item abilities | Fixed in PR 95 (Gloves of Haste `AIas`, Boots of Speed `AIms`, Mask of Death `AIva`, permanent damage `AIaa`), PR 105 (Sobi Mask `AIrm`; [held item modifiers](status-effects.md#held-item-and-ability-modifiers-save-v171)) and PR 123 (Wand of Illusion `AIil`: the illusion deals and takes damage by its DataA/DataB, dies on its timer or a dispel, drops no items and gives no bounty; [illusions](illusions.md)). |
| Castle life and armor | Fixed in PR 128. 3.12's castle (`hcas`, 10000 life and 20 armor in its unit data) gets Imbued Masonry and Glyph of Fortification at level 3 from the script: 19000 life and 26 armor. `rhpo` was ignored before, so the castle kept 10000 and fell twice as fast ([`rhpo`](research-and-upgrades.md)). |
| Damage on the castle | Matches 1.29.2. A trace of every hit in the eighth minute of 3.12: Kel'Thuzad's 275+1d4 Pierce × 0.35 (Fortified) × 0.391 (26 armor) = 38; a Naga's 300 Normal × 0.70 × 0.391 = 82. The waves are simply that strong ([attack damage](attack-damage.md)). |
| Defeat | Works through the real path: with one hero the castle falls about 12 game minutes in, its death trigger (3.12 `O104694`) calls `CustomDefeatBJ` for players 0 to 7, and the map's defeat dialog shows Restart, Reduce Difficulty, Load and Quit Campaign. |
| Bosses and victory | The boss events fire ("Muradin is requested"), and in 3.28, 3.45 and 10.0.2 the hero fought and won the Special Event's boss duel ([other versions](#other-versions)). The chain to victory ([3.12's end game](#the-end-game-of-312)) was reached only by its own function: `jass O107727` (the victory timer's actions) calls `CustomVictoryBJ` and shows Victory with Continue and Quit Campaign. A whole game needs more than one hero (see [one hero per client](#one-hero-per-client)). |
| Gold | Fixed: gold and lumber reach 1.29.2's cap, 9999999 ([resource cap](economy-and-unit-presentation.md#resource-cap)). They stopped at 65535 while `playerState_t.stats` was 16-bit, which 3.12 and 10.0.2 reach within minutes of waves. |

### Other versions

Each version ran 900 s of wall time with one invulnerable Paladin (instant kill on) defending the castle, through the
[driver](#driving-a-run) in `look` mode (no end-game goals).

| Version | Castle | Waves | Hero pick | Items | Boss | End |
| --- | --- | --- | --- | --- | --- | --- |
| 3.28 | 19000, regenerates | Work: about 150 units live, attackers at the castle from the first minutes | Works (`select` twice) | Starting items in the inventory (scrolls ×15, potions ×15) | Works: the Special Event teleports the hero into the arena at (3523, −6717) against Muradin (`Hmbr`, player 9, 50100 life); winning pays 50000 gold and Muradin (player 8, 125100 life) joins the castle | Defeat through the real path while the hero was in the arena (the castle had lost 11000 between two polls to the wave at its gates); the map's "YOU LOSE PLAY AGAIN!" dialog |
| 3.45 | 19000, regenerates | Work | Works | As 3.28 | Works, as 3.28 | Defeat through the real path, about three times later than 3.28 in wall time |
| 10.0.2 | 4750 (stock 2500 × 1.9) | Work; a boss wave brings `Nbbc` (player 11, 152500 life) | Works | Starting items; level 13 by the end | The Special Event arena at (4143, −6097) works as in 3.28 | Defeat through the real path |

The Special Event pays its 50000 gold in full: a hero with 23073 gold ends with 73073 (it ended with 65535 while
the stats were 16-bit; `wc3_resource_cap.set_player_state_holds_gold_and_lumber_up_to_retails_cap`).

- 3.45 calls `SetUnitUseFood` only from its `-nofood` command, and F-Day calls `BlzSetUnitAbilityCooldown` to stagger
  its golems' Thunder Clap. Both exist in 1.29.2's `common.j` and are registered (PR 120), and so is
  `BlzDecPlayerTechResearched`.
- 10.0.2 ends threads at the loop iteration limit and F-Day overflows the event queue (long scripts, PR 81).
- **F-Day v20.83 needs a later game version.** It calls 1.31 item natives that 1.29.2's `common.j` does not have:
  `BlzGetItemAbility`, `BlzItemAddAbility`, `BlzItemRemoveAbility` and `BlzSetItemBooleanField`. Retail 1.29.2
  refuses the script, and so does this engine; adding 1.31 natives is an owner decision. Its spells deal their damage
  through `UnitDamageTarget` (188 calls), whose attack and damage types against armor follow the triggered-damage
  path; 3.12 to 10.0.2 do not call it.

## The end game of 3.12

From the map's script; the globals are the trigger and rect names the script gives them.

1. Kill the eight Necropolises (`unpl`, player 9) at (±4736, −9344), (±4736, −8064), (±640, −3968) and
   (±640, −13440): the Darkness Boss and the gates open, and `O34460` is enabled.
2. Enter rect `O44320` (−2592..−1504, −6688..−6496) or `O44388`.
3. Kill the two towers `ndt2` at (±2048, −4352): the final wave comes 60 s later.
4. Kill `Nmag` (`O27443`, near (0, −375)): gate `O30059` opens and `O34551` is enabled.
5. Enter the arena rect `O44534` (−2048..−1536, 3744..4448): five rounds in arena `O44425`.
6. Kill the corner heroes `Nbbc` (−4031, 4031), `Eevi` (−4027, −2892), `Ubal` (4033, −2883) and `Hapm`
   (4031, 4165); `Hapm`'s death enables `O34622`.
7. Enter rect `O44556` (−384..384, 5632..6144): the second arena, which enables `O37466`.
8. Kill `H004` at (0, 9080): `O99875` brings the boss `N001`; its death starts the 180 s timer `O41899`, whose
   actions (`O107727`) call `CustomVictoryBJ`.

The castle death trigger is `O104694`.

## One hero per client

Each client gets one hero (3.12's pick trigger disables itself after the pick; 3.28's second hero is a swap, not a
second unit). One invulnerable hero with instant kill holds the castle for about 12 game minutes and then loses it to
waves arriving at several gates at once, so the end-game chain cannot be walked by one scripted client. Playing it
to victory needs several clients in the lobby, each with its hero ([LAN pairs](../../running-the-game.md)).

## Driving a run

Start the map as single-player Custom Game does, with one user slot, from an `+exec` file
([scripted play](../../diagnostic-tools.md#scripted-play)):

```
lobby_start_local "Maps/Download/compat/X Hero Siege 3.12.w3x"
lobby_config 2 8 HeroSiege
lobby_slot 0 1 0 1 1 0 0 1 100 Host
lobby_slot 1 1 1 0 1 0 1 1 100 Open
...                                   # slots 2 to 7 the same, open
map "Maps/Download/compat/X Hero Siege 3.12.w3x"
```

Run it with `OWW_UI_TEST=1`, `+set sv_cheats 1`, `+set vid_hidden 1` and `+set com_cmdfile <file>`.

1. **Pick at normal speed.** About 20 s after `G_ClientBegin`, send `units` and find a player 8 hero (upper-case
   rawcode) within 1600 of the start (−4032, −5800). Send `select <n>`, wait 0.12 s, send `select <n>` again: every
   version's pick trigger arms its second half 0.03 s after the first selection and keeps it open for 0.3 s, so the
   pick fails under fast-forward or a debugger. `click_at` works only in 3.12's screen layout.
2. **Make the hero hold.** `select <hero>`, then `god` once (it toggles), `instant kill on` and
   `set com_fast_forward 1`.
3. **Fight.** Every few seconds read `units`; when players 10 or 11 are within 2500 of the castle (`hcas` at
   (0, −8704)), send `select <hero>`, `button CmdAttack`, `point <x> <y>` at the nearest. `smart` and `herokey` do not
   work for this: `herokey 0` selects the tavern hero.
4. For the end game, walk the [chain](#the-end-game-of-312) with the same commands (`button CmdMove` to enter a rect),
   or call its functions: `jass O104694` (defeat) or `jass O107727` (victory), then `screenshot` 3 s later.

The tests are `wc3_custom_maps.double_click_picks_a_hero_another_player_owns`, `retail_item_effect.*`,
the upgrade tests in `t_upgrade_hit_points.c` and the illusion tests in `t_illusion.c`.
