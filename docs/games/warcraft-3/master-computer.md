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
scripts stop at the first wish that does not work out, which is why an Insane computer sits on thousands of gold. The
army is made of shares per kind of unit and level of the hall (`ow_soldier`), and the kind furthest behind its share is
trained next. More flyers come against an army that hardly hits them, more shooters against his flyers. A second mine is
taken once the army has cleared it. From minute 5:30 on it builds towers, more of them against a stronger enemy.

**The army** (`ow_step`, every two seconds) is one group behind the engine's attack captain.

- It weighs both sides: a unit counts its food, a Hero 5 and 1.5 for each level, everybody less when hurt, a tower 4.
- It attacks an enemy when what stands together is a quarter stronger and 6 more than him, his towers and what his
  allies would send. At the top of its food it needs no more than to be as strong. Until then it clears creep camps it
  can take, and heals at home after a fight that cost it much.
- It goes from building to building, the nearest first, and leaves one it finds no way to. Whoever was trained meanwhile
  follows as a group. It walks home when the enemies around it outweigh it.
- It comes back for a raid on its own town. Away at an enemy's, it does so only if those at home and the towers cannot
  take that raid, because one Hero would call it off every time.
- Its shooters aim at one enemy at a time, the one worth most for the hits he still takes (`ow_aim`).
- With allies it helps a town of theirs under attack that it can reach, counts their soldiers around it as its own, and
  names what it attacks with `SetAllianceTarget`, as 1.29.2's computers do. They come along, and it follows theirs.

Everything it wants of a unit goes through the natives, so [construction](player-ai-setproduce.md),
[gathering](player-ai-gathering.md) and [the captain](player-ai-captain-fight.md) are the same for all levels.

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

MEASURED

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

Left for later: styles of play, Town Portals, and transports to an island.
