# Chat cheat codes

A single-player game of 1.29.2 takes cheat codes typed into chat: Enter, the code, Enter. Open Work Work reads them in
`games/warcraft-3/game/g_chat_cheats.c` (issue [#623](https://github.com/saschb2b/open-work-work/issues/623)). The
developer's console cheats behind `sv_cheats 1` are another thing ([cheat commands](../../cheat-commands.md)).

## Measured in 1.29.2

Probe maps (`ch1.j` to `ch3.j` in the spells workers' notes) logged gold, lumber and `GAME_STATE_TIME_OF_DAY` every
0.02 s and an `EVENT_PLAYER_CHAT` trigger for every line. The lines were typed into the game's window on its Xvfb
display by a small XTest program, and the window was captured after each line.

| Typed | 1.29.2 |
|---|---|
| `greedisgood 500` | +500 gold and +500 lumber |
| `keysersoze 100`, `leafittome 50` | +100 gold; +50 lumber |
| `greedisgood`, `keysersoze`, `leafittome` without a number | +500 |
| `GreedIsGood 7`, `  greedisgood 3`, `greedisgood  4` | +7, +3, +4: any case, any spaces |
| `greedisgood -100`, `greedisgood 12abc` | +100, +12 |
| `greedisgood 1000000` | +1000000 |
| `greedisgood 1 2` | nothing given, "Cheat enabled!" shown |
| `riseandshine`, `lightsout` | the clock at 6:00, at 18:00 |
| `daylightsavings 3` | the clock at 3:00 |
| `daylightsavings 25`, `30`, `12.5`, `abc` | the clock at 0:00 |
| `daylightsavings` | the clock stops; the second time it runs again |
| `iseedeadpeople` | the map revealed; the second time fogged again ([below](#iseedeadpeople)) |
| `hello there` | an ordinary chat line, and the chat trigger fired |

- No cheat line fired the chat trigger, and the code was not shown. The player read a line of its own,
  `name: Cheat enabled!` with the name in its colour and no `[All]` tag, though the map's chat lines had one. A toggle
  going off read `Cheat disabled!` (GlobalStrings `CHEATENABLED`, `CHEATDISABLED`).
  These confirmations use the transient text lane. In 1.29.2 probe lh1, all six single-player cheats
  showed a confirmation on screen and the Message Log (F12) stayed empty.
- The number is the second word's digits: a minus sign, letters and a decimal point are dropped (`12.5` is 125, past
  the day's last hour). A third word leaves no number.

### iseedeadpeople

Probe maps `ide.j` and `ide2.j` logged, every 0.02 s, `IsVisibleToPlayer`, `IsFoggedToPlayer` and
`IsMaskedToPlayer` at a far point (the engine answers them as [asking the fog from JASS](fog-and-cinematics.md#asking-the-fog-from-jass) says), `IsUnitVisible` of a far enemy and `IsFogEnabled`/`IsFogMaskEnabled`. The typed
lines `fogon` and `fogoff` ran a chat trigger calling `FogEnable` and `FogMaskEnable`.

| Typed, in order | Far point | Far unit | `IsFogEnabled`, `IsFogMaskEnabled` |
|---|---|---|---|
| (start) | masked | hidden | true, true |
| `iseedeadpeople` | visible | seen | false, false |
| `fogon` (script fog on) | fogged | seen | true, true |
| `iseedeadpeople` (off) | fogged | hidden | true, true |
| `fogoff`, `iseedeadpeople`, `iseedeadpeople` (off) | fogged | hidden | true, true |
| `fogoff`, `fogon` without the cheat | masked | hidden | true, true |

- On, the cheat turns fog and mask off as `FogEnable(false)` and `FogMaskEnable(false)` do, and explores the whole
  map: a script's fog off and on alone leaves the far point masked again, after the cheat it is fogged.
- A script's `FogEnable(true)` brings the fog back on the main view, but every unit stays seen. In that state the
  minimap draws no fog at all; typed again, the minimap is fogged outside the sight circle. The game sets
  `RDF_NOMINIMAPFOG` on the player's view each frame while the cheat is on (`G_FowAuthorMask`, issue #761), and the
  renderer draws the minimap without fog under it ([minimap](fog-and-cinematics.md#the-black-mask-and-the-dark-mask)).
- Off, fog and mask come back on, though a script had turned them off; the map stays explored.

### Spells, combat and production

Probe maps `ch5.j` to `ch8.j` gave a Paladin Holy Light (65 mana, `Cool1` 5 s) and logged its mana, each accepted
`holybolt` order and each `SPELL_EFFECT`. They also logged the units' life, the food states, tech counts, and
`TRAIN`, `CONSTRUCT`, `RESEARCH` and `UPGRADE` start and finish times. Plain chat lines (`a1`, `a2`, ...) between
the codes bracket when each code was typed, since a code fires no chat trigger.

| Code | 1.29.2 |
|---|---|
| `whosyourdaddy` | the player's footman and Paladin killed two full-health footmen with one hit each; the footman both attacked lost no life |
| `thereisnospoon` | Holy Light took no mana (200.5 before, 202.3 after); the mana was not filled |
| `thedudeabides` | on: the running Holy Light cooldown ended at once; casts after it still cooled down 5 s, on or off. Typed again: `Cheat disabled!` |
| `warpten` | training, construction, research and building upgrades 16 times faster, work in progress too: footman 1.26 s (20 s), farm 2.2 s (35 s), Keep upgrade 8.75 s (140 s), Defend finished 2.4 s after it with 38 s left |
| `pointbreak` | a footman trained at 7 food used of a cap of 0, refused before; the cap did not change, the used food went to 9 |
| `synergy` | a Knight trained from a lone Barracks and a Keep upgraded to a Castle without an Altar, both refused before |
| `sharpandshiny` | every upgrade with an `effect1` in UpgradeData went up one level, every race's (Rome, Rume, Resm too): Iron Forged Swords to level 1 of 3 though a Castle stood, Animal War Training, Long Rifles, Storm Hammers. Four typings (`ch9.j`) took Rhme, Rhar and Rome to 3, Rhlh, Rhst and Rhpt to their 2, Rhan, Rhri, Rhhb and Rhgb to their 1; `Cheat enabled!` each time. Defend, Backpack, Flare, Control Magic and Cloud, whose `effect1` is `_`, stayed at 0. The Defend research that finished early in `ch8.j` was `warpten`'s |
| `whoisjohngalt` | a toggle (`Cheat enabled!`, then `Cheat disabled!`). Research took its full time, and a Blacksmith with no Keep was still refused Steel Forged Swords |

With the toggle on and zero gold and wood, a Blacksmith refused Iron Forged Swords and a Barracks refused a
Footman. Given 1000 of each, the two orders left 765 gold and 950 lumber. The Footman still took 20 s.
In a second run the code was typed during research. The player's `Rhme` count was still zero 49.5 game seconds
after the order. In paired runs with the toggle off and on, Defend and Iron Forged Swords both started at 15 s
and finished at 60 and 75 s respectively. Together they cost 250 gold and 150 lumber in both runs.

Nor does it lift what a map disabled (`tools/parity/probes/cheat-johngalt.j` with `cheat-johngalt-driver.py`, which
types the code between three rounds: off, on, off again; 2026-12-14). The map set `SetPlayerTechMaxAllowed` 0 for
Iron Forged Swords (`Rhme`) and Footmen, and `SetPlayerAbilityAvailable` false for a Peasant's Repair (`Ahrp`). In
every round the Blacksmith's card lacked the swords, the Barracks' the Footman and the Peasant's Repair. The orders
for all three were refused (`IssueImmediateOrderById` and `IssueTargetOrder` false), and the swords' level and
maximum stayed 0 with no Footman made, through 70 s. No effect beyond the confirmation was found: in 1.29.2 the code
is a toggle only, as ours is.

### Game end and decay

Probe map `ge.j`, run twelve times with `tools/oww.py retail` and the lines of `ge1.lines` to `ge12.lines` typed,
logged the player's `EVENT_PLAYER_VICTORY`,
`EVENT_PLAYER_DEFEAT` and `EVENT_PLAYER_LEAVE`, its slot state, each unit's death and decay events and the moment a
corpse was gone (`GetUnitTypeId` 0, read every 0.02 s). Chat lines `v` and `d` ran Blizzard.j's
`CustomVictoryBJ(Player(0), true, true)` and `CustomDefeatBJ(Player(0), "probe defeat")`.

| Code | 1.29.2 |
|---|---|
| `allyourbasearebelongtous` | `Cheat enabled!`; the player's `EVENT_PLAYER_VICTORY` fired. No dialog in 20 s, the slot stayed playing, the game went on |
| `somebodysetupusthebomb` | `Cheat enabled!`; the player's `EVENT_PLAYER_DEFEAT` fired, and nothing else |
| `itvexesme` | a toggle. While on, `v` showed no dialog (without it: `Victory!` with Continue and Quit Campaign); `allyourbasearebelongtous` still fired its event |
| `strengthandhonor` | a toggle. While on, `d` showed no dialog (without it: the text with Restart, Reduce Difficulty, Load Game and Quit Campaign); `somebodysetupusthebomb` still fired its event |
| `iocainepowder` | a toggle. A footman whose death animation (3.04 s) ended while it was on was gone 5.63 s later in place of 90 s (`DecayTime` 2 plus `BoneDecayTime` 88), a farm 1.86 s after its 2.33 s one in place of 30 s (`StructureDecayTime`): 16 times faster. It held when the code was turned off during the decay. Corpses already decaying when it went on, the bone phase too, kept their time. The death animation kept its length |

### Music and campaign jumps

Both codes consume the line silently. For the music probe, stop map music, record with
`tools/oww.py retail --audio` and cross-correlate the PCM with the local expansion track. The first four seconds
of `Sound\Music\mp3Music\PH1.mp3` matched at 21.18 s in the recording, just after entering
`tenthleveltaurenchieftain`. The chat trigger saw only the ordinary lines around it.

Enter the campaign from the single-player menu to measure `motherland`. On the custom probe map
`motherland human 2` gave no message, no chat event and no jump. The Frozen Throne campaign runs gave these
loading screens, including a change of race from the Sentinels campaign.

| Code | Destination | CampaignStrings_exp.txt |
|---|---|---|
| `motherland nightelf 2` | The Broken Isles | NightElf, Mission1 |
| `motherland human 2` | A Dark Covenant | Human, Mission1 |
| `motherland human 4` | The Crossing (secret level) | Human, Mission3 |
| `motherland human 5` | The Dusts of Outland (interlude) | Human, Mission4 |

The number is the one-based mission row. Both of the last two filenames start with `HumanX03`.
The campaign menu also offered the missions reached by the earlier jumps when reopened. The destination
map can unlock itself through its script, as NightElfX02 does with `SetMissionAvailableBJ`.

## In the engine

`G_PlayerChat` (`g_commands.c`) hands each line to `G_ChatCheat` first. In a single-player game (`G_IsSinglePlayer`)
a line whose first word is a code runs it and is consumed: no recipient, no trigger. The message goes out through
`G_ChatDeliver`, which writes a single-player line as `name: text`. In a multiplayer game every line is chat.

| Code | Engine |
|---|---|
| `greedisgood`, `keysersoze`, `leafittome` | `G_AddResource` on the player's gold, lumber or both, clamped as any change |
| `riseandshine`, `lightsout` | `G_SetTimeOfDay` to Misc `DawnTimeGameHours` and `DuskTimeGameHours` |
| `daylightsavings` | `G_SetTimeOfDay(N)`, 0 at or past `GameDayHours`; alone, `G_SuspendTimeOfDay` toggles the script's own flag |
| `iseedeadpeople` | toggles `CHAT_CHEAT_SEE_ALL`; on sets `RDF_NOFOG` and `RDF_NOFOGMASK` and writes the whole map visible once (`G_FowSetStateRect`), which marks it explored; off clears both flags |
| `whosyourdaddy` | toggles `CHAT_CHEAT_GOD`: `T_DamageInternal` (`s_attack.c`) makes the player's attacks lethal, as the `instant kill` console cheat does, and ignores attacks on its units; spell damage, not measured, is untouched |
| `thereisnospoon` | toggles `CHAT_CHEAT_NO_MANA`: `S_SpellSpendMana` and `spell_pay` (`s_spell.c`) take no mana; mana drains of other kinds still run |
| `thedudeabides` | toggles `CHAT_CHEAT_COOLDOWNS`; on runs `S_SpellResetCooldowns` on each of the player's units |
| `warpten` | toggles `CHAT_CHEAT_FAST`: `G_PlayerWorkRate` is 16, and training (`ai_train_build`), research, building upgrades (`G_RunBuildingUpgradeFrame`) and construction (`s_repair.c` for Human, `g_building.c` for the others) advance by it each frame; a hero's revival, not measured, keeps its time |
| `pointbreak` | toggles `CHAT_CHEAT_FOOD`: `G_PlayerHasFoodFor` (`units/g_food.c`) answers yes, and the trained unit's food is still counted |
| `synergy` | toggles `CHAT_CHEAT_TECH`: `G_RequirementsSatisfied` (`g_building.c`) skips the type's own `Requires`; the hero limit and hero tiers, not measured, still hold |
| `allyourbasearebelongtous`, `somebodysetupusthebomb` | `G_PublishEvent` of the player's `EVENT_PLAYER_VICTORY` or `EVENT_PLAYER_DEFEAT`; the player is not removed, so a map's own triggers decide (melee's `MeleeTriggerActionPlayerDefeated`) |
| `itvexesme`, `strengthandhonor` | toggle `CHAT_CHEAT_NO_VICTORY` and `CHAT_CHEAT_NO_DEFEAT`, which the natives `IsNoVictoryCheat` and `IsNoDefeatCheat` report (`G_ChatCheatOn`) to Blizzard.j's `AllowVictoryDefeat` |
| `iocainepowder` | toggles `CHAT_CHEAT_DECAY`; `unit_begin_decay` (`units/corpse_decay.c`) sets or clears the corpse's `AI_CORPSE_FAST_DECAY` from it, and each phase of such a corpse is 1/16 of its Misc time to the end; a Hero's dissipation, not measured, keeps its time |
| `sharpandshiny` | `G_AddPlayerTechResearched` by 1 on each UpgradeData row whose `effect1` is not `_` and whose level is below its `maxlevel`; a map's own new upgrade types, not measured, are not walked |
| `whoisjohngalt` | toggles `CHAT_CHEAT_JOHN_GALT` and reports its state |
| `tenthleveltaurenchieftain` | `G_MusicPlay` starts the expansion track from the beginning |
| `motherland race N` | `G_CampaignJump` looks up mission N minus one in the campaign strings used for victory progress. It requests a level change without a score screen in a stock campaign session |

The codes that stay on are bits of `gameClient_t.chat_cheats` (`chatCheatFlag_t`, saved, version 215), read through
`G_PlayerChatCheat`. While `CHAT_CHEAT_SEE_ALL` is on, `G_FowPlayerCanSeeEntity` and `G_FowPlayerCanHoverEntity` answer true for every unit not
invisible to the player, as with fog off (`G_FowPlayerSeesUnits` in `g_fow.c`). `G_FowPointIsVisible` follows the
script's fog. The `fog` console cheat (`g_cmd_status.c`) sets the script's flags, not this one.

The developer console's own `warpten` (`g_commands.c`) is instant build.

`warpten`, `pointbreak`, `synergy` and `thedudeabides` print `Cheat disabled!` when typed again (`ch9.j`), as do
`itvexesme`, `strengthandhonor`, `iocainepowder` and `whoisjohngalt` (`ge9.j`).

Tests: `games/warcraft-3/game/tests/t_chat_cheats.c`, `t_iseedeadpeople.c`, `t_chat_cheats_spells.c`,
`t_chat_cheats_production.c`, `t_sharpandshiny.c`, `t_chat_cheats_game_end.c`, `t_iocainepowder.c`,
`t_campaign_chat_codes.c`.
