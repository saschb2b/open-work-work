# Hard and Master, our own computers

"Computer (Hard)" and "Computer (Master)" are rows of a lobby slot's name popup, in Custom Game and in a hosted game
([#2139](https://github.com/saschb2b/open-work-work/issues/2139),
[#3397](https://github.com/saschb2b/open-work-work/issues/3397)). One script plays both, Open Work Work's own. The host
picks them per slot. Nobody meets them otherwise, and the three levels of 1.29.2 play Blizzard's `Scripts\<race>.ai` as
before.

| From the weakest to the strongest | Script | Gold and lumber of a trip | `GetAIDifficulty`, `MeleeDifficulty` |
|---|---|---|---|
| Easy | the race's, `human.ai`, `orc.ai`, `undead.ai` or `elf.ai` | once | Easy |
| Normal | the race's | once | Normal |
| **Hard** | `OpenWorkWork.ai` for all four races | once | Normal |
| Insane | the race's | twice | Insane |
| **Master** | `OpenWorkWork.ai` | twice | Insane |

## Why two levels

- **Master** is for players who beat Insane and until now installed [AMAI](https://github.com/SMUnlimited/AMAI) for more.
  Its workers bring [what an Insane computer's do](food-and-upkeep.md#what-upkeep-takes): a level that is poorer than the
  one below it would be hard to explain in a list that goes from the weakest to the strongest.
- **Hard** is for players who want a strong opponent that earns what they earn. Insane's double income is what they have
  objected to since Reforged ([is not fair](https://us.forums.blizzard.com/en/warcraft3/t/insane-difficuly-is-against-the-game-rules-and-is-not-fair/3789)),
  others miss a step between Normal and Insane ([Hard and Very Hard](https://us.forums.blizzard.com/en/warcraft3/t/ai-difficulty/18802)),
  and AMAI's players call that gap [gigantic](https://github.com/SMUnlimited/AMAI/issues/531).
- **No income setting per slot.** That would be another column in the lobby for a question the two levels answer, and the
  one thing we cannot say of it is how strong it makes a computer.

Both are named in the shape of 1.29.2's "Computer (Normal)" in the player's language (`UI_ComputerName`,
`menu/menu_computer_name.c`). Hard has 1.29.2's own word for a hard game, `HARD`, so a German lobby lists "Computer
(Schwer)". For Master it has none, so that word is English everywhere.

## How it plays

The script is ours, line by line. It takes nothing from AMAI, whose license does not allow that, and no function of
Blizzard's `common.ai`, only the natives declared there and in `common.j`. It sees enemies in the fog through the same
natives as Blizzard's scripts, which is what 1.29.2's computers do at every level. Two threads run beside each other.

**The economy** (`ow_plan`, once a second) goes through one list of wishes, the most urgent first. What it cannot pay
yet it saves for: the price is held back from every wish further down, and the next one it can afford is bought. 1.29.2's
scripts stop at the first wish that does not work out, which is why an Insane computer sits on thousands of gold.

- What an enemy has torn down comes first: a hall, and for the Undead the Haunted Gold Mine, without which a town brings in
  nothing.
- The hall gets its second level at 13 food of soldiers and Heroes, its third at 32 (`ow_ripe`).
- A second mine is taken once the army has cleared it. Until it is worked the army stays at 50 food, where
  [upkeep](food-and-upkeep.md) takes nothing, unless gold piles up. Workers for it are trained once its hall stands.
- The Undead's lumber comes from Ghouls, and `HarvestWood` takes the newest one that does not cut, out of an attack too.
  So while the army is away the script asks for those alone that cut or were trained since (`ow_cutters`).
- The army is made of shares per kind of unit and level of the hall (`ow_soldier`), and the kind furthest behind its
  share is trained next. More shooters come against flyers, and more Wind Riders against an army that hardly hits them.
  The kinds and the Heroes are those [worth most in a fight](#what-a-soldier-is-worth).
- Each town gets two towers at 8:30, the first one up to six against a stronger enemy (`ow_guard`).
- Its Heroes buy a Scroll of Town Portal, Humans a Scroll of Regeneration and Orcs a Healing Salve. The army waits for
  them, but not for one who finds no way to the shop (`ow_shopping`).

**The army** (`ow_step`, every two seconds) is one group behind the engine's attack captain.

- It weighs both sides (`ow_weigh`): a soldier counts his food, a Hero 6.5 and 1.7 for each level, everybody less when
  hurt, a tower 4. Workers, mirror images and its own Ghouls at the trees count nothing.
- In the open it keeps away from an army that weighs more than three quarters of its own (`ow_shuns`), and clears creep
  camps meanwhile. At its own town it fights as soon as it is about as strong, beside its towers even against a stronger
  one (`ow_defend`). Drafts that met Normal's army anywhere won no more games than Normal did:

  | Fights of two drafts against Normal | Fights | Ours lost | Normal's lost |
  |---|---|---|---|
  | At our own town | 30 | 8.5 | 28 |
  | In the open, 0.9 to 1.4 times as strong as Normal's | 24 | 13 | 19 |
  | In the open, less than 0.7 times as strong | 13 | 15 | 5 |

- It attacks an enemy when what stands together outweighs his soldiers, his towers, what his allies would send, and what
  he will train until it is there (`ow_dares`). An equal one it attacks when it will be no stronger itself: at the top of
  its food, if it has a scroll, and once no mine of its own brings in anything.
- On the way the captain [keeps his group together](player-ai-captain-group.md). The script waited there as well, for
  Ghouls at the trees too: an army of 100 food went to and fro in its town for ten minutes.
- It goes from building to building, the nearest first, and leaves one it finds no way to. Whoever was trained meanwhile
  follows as a group, but at the enemy's town only once they are many, because the captain halts everybody until the last
  has come (`ow_attack`).
- It leaves a fight that it would lose. With a scroll it does so as soon as the others are the stronger ones. On foot it
  goes only when it has no chance, because a third to a half of an army that walks away is killed (`ow_yields`).
- It comes back for a raid on its own town. Away at an enemy's, it does so only if those at home and the towers cannot
  take that raid, because one Hero would call it off every time.
- With allies it helps a town of theirs under attack that it can reach, counts their soldiers around it as its own, and
  names what it attacks with `SetAllianceTarget`, as 1.29.2's computers do. They come along, and it follows theirs. The
  armies meet first, beside the hall of the alliance that is nearest to the enemy (`ow_gather`).

**What a Master does differently** (`ow_rich`): its double income replaces losses twice as fast, so three of these rules
are looser for it. It grows to 80 food at once. In the open it keeps away only from an army a tenth stronger than its own.
It attacks once it outweighs the enemy by a quarter and 6 more. With Hard's rules a draft won as well, but minutes later,
because an Insane enemy earns as much and catches up meanwhile.

Everything it wants of a unit goes through the natives, so [construction](player-ai-setproduce.md),
[gathering](player-ai-gathering.md) and [the captain](player-ai-captain-fight.md) are the same for all levels, but for one
thing: its woodcutters go on to [farther trees](player-ai-gathering.md#the-woodcutting-list) once those around the town
are gone, where 1.29.2's stand idle. In a fight the captain and the units themselves choose whom they hit. A draft that
aimed all shooters at one enemy at a time was no better for it (1.4 % ± 2.5 worse).

## What a soldier is worth

Random armies, each of one race with one to three Heroes, met for about the same gold: 227 fights without upgrades, both
sides led by the engine's captain. The worth of each kind is what fits the results best, with an error of 5 to 20 %. A
Footman, 135 gold, is worth 1.24. This measures our own engine, spells and all, and 1.29.2 may differ.

| Race | Worth for 100 gold | Heroes at level 1, about a fifth more for each level |
|---|---|---|
| Human | Knight 1.25, Sorceress 1.23, Mortar Team 1.23, Priest 1.21, Gryphon Rider 1.09, Dragonhawk Rider 1.01, Footman 0.92, Spell Breaker 0.91, Rifleman 0.77 | Paladin 5.6, Archmage 5.6, Mountain King 4.3, Blood Mage 4.3 |
| Orc | Wind Rider 1.49, Kodo Beast 1.33, Tauren 1.31, Headhunter 1.30, Grunt 1.14, Raider 0.94, Demolisher 0.85, Spirit Walker 0.80, Witch Doctor 0.74, Batrider 0.69, Shaman 0.64 | Blademaster 6.4, Far Seer 5.8, Shadow Hunter 5.0, Tauren Chieftain 4.7 |
| Undead | Frost Wyrm 1.46, Abomination 1.25, Banshee 1.14, Ghoul 1.01, Meat Wagon 0.99, Crypt Fiend 0.91, Gargoyle 0.84, Necromancer 0.80, Obsidian Statue 0.73 | Lich 5.6, Dreadlord 5.2, Crypt Lord 4.7, Death Knight 4.2 |
| Night Elf | Chimaera 1.38, Dryad 1.29, Mountain Giant 1.22, Archer 1.02, Huntress 0.93, Druid of the Claw 0.84, Druid of the Talon 0.83, Faerie Dragon 0.79, Glaive Thrower 0.75 | Warden 5.9, Keeper of the Grove 5.4, Demon Hunter 5.0, Priestess of the Moon 3.4 |

Not every strong kind is in the army. One that needs another building costs that as well, and Mortar Teams and Chimaeras
lose to whoever comes close to them.

## Maps with a computer of their own

`StartMeleeAI(player, script)` names Blizzard's race script, and for a Hard or Master computer `G_BotMeleeScript`
(`ai/g_bot_master.c`) answers ours. Two calls stay as they are:

- A script that is not one of the four, which is what a campaign or a map with its own opponent starts.
- A race script or a `common.ai` that the map itself brings. A map that has AMAI in it plays AMAI, and the log says
  "player N, a Hard or a Master, plays the map's own computer".

`GetAIDifficulty` and `MeleeDifficulty` have three values, and a script of the map compares with each of them. They answer
the one with the same income (`WC3_ScriptAiDifficulty`), so no script meets a fourth. The level goes over the network in the
byte the lobby slot already has, and only the host's game runs the script.

## Saved games

The level and the script's state are in the [save](save-load.md). A script goes on only in the same program, so once a
release changes `OpenWorkWork.ai`, a game with a Hard or Master computer from before does not load any more. The game says
so.

## Measured

Three series with the release build of 0.24.0 ([match runner](match-runner.md), 2026-12-26). In each every race plays every
race once, 45 minutes at most, on Echo Isles, Terenas Stand and Twisted Meadows of The Frozen Throne and Lost Temple of
Reign of Chaos:

| 16 games each | Won | Lost | Undecided |
|---|---|---|---|
| Hard against Normal | 12, after 17:01 to 39:58, half of them by 24:04 | 3, Undead against Human and Night Elf, Night Elf against Night Elf | 1, Undead against Undead, with one building left |
| Master against Insane | 14, after 9:26 to 23:38, half of them by 12:46 | 2, Undead against Undead and Night Elf against Human | 0 |
| Hard against Insane | 2, Human and Night Elf against Orc | 12 | 2, Undead against Orc ahead, Night Elf against Night Elf behind |

So Hard stands where the list has it, between Normal and Insane.

The same games just before 0.23.0 (2026-12-24) ended with 13 won, 2 lost and 1 undecided for Hard against Normal, 16, 0 and
0 for Master against Insane and 1, 13 and 2 for Hard against Insane. The script has not changed since. What changed is how
every computer's units pick [their targets](target-choice.md), cast [their spells](ai-spell-rules.md) and use
[their items](ai-item-rules.md).

To play a game of a series again, count the races Human, Orc, Undead and Night Elf from 0. The seed is 120, 100 or 140 for
the three rows, plus 4 times our race, plus theirs. The two races added up name the map in the order above, starting over
at Echo Isles after Lost Temple:

```bash
tools/oww.py match "Maps/FrozenThrone/(2)TerenasStand.w3x" human:master orc:insane --seed 101 --games 1 --minutes 45
```

Fourteen games of more than two computers, played just before 0.23.0 with a copy of the match runner, which itself seats
two:

| Sides | Maps | Won | Lost |
|---|---|---|---|
| Two Masters against two Insanes | Twisted Meadows, Lost Temple and Turtle Rock | 8, after 12:04 to 30:03 | 0 |
| Three Masters against three Insanes | Dark Forest of Reign of Chaos | 1, at 12:54 | 0 |
| Two Hard against two Normal | the same three as in the first row | 2, at 21:49 and 28:41 | 2, at 32:41 and 42:36, both with a Night Elf |
| Two Masters and two Insanes, each for itself | Twisted Meadows | A Master, at 39:43. The Insanes were out at 10:45 and 17:45 | |

[A tick](server-tick.md) of a game with twelve Masters, the worst case, took 32 ms of the 100 it has on average, 107 ms at
p99 and 165 ms at most on that build (`(12)EmeraldGardens`, the first 12 minutes). With twelve Insanes these were 18, 40 and
110 ms.

## Changing it

- `Scripts/OpenWorkWork.ai` is `games/warcraft-3/share/Scripts/OpenWorkWork.ai`, a loose file of the installation. Edit
  it and start a game, no build is needed.
- `python3 tools/oww.py match MAP human:master orc:insane` plays [computer against computer](match-runner.md). A draft
  plays as `--import "Scripts/human.ai=draft.ai"`, for both sides if they play that race.
- `DisplayText(GetAiPlayer(), "...\n")` writes to the game's log.
- The game finds a wrong name or a missing argument only when it plays that line.
  `wc3_ai_master.every_name_in_the_script_is_declared` checks the whole script, and
  `wc3_ai_master.the_script_plays_every_race` plays three minutes with each race. A native the script starts to use also
  goes into the fixtures `games/warcraft-3/tests/resources-src/Scripts/common.j` and `common.ai`.
- A level's number is `wc3AiDifficulty_t` in `common/difficulty.h`, its place in the lists `wc3_ai_ranks` there.

Left for later: styles of play, and transports to an island.
