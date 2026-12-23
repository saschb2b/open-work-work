# The Master, a stronger computer

"Computer (Master)" is the last row of a lobby slot's name popup, in Custom Game and in a hosted game
([#2139](https://github.com/saschb2b/open-work-work/issues/2139)). It is Open Work Work's own computer player, for
players who beat 1.29.2's Insane and until now installed [AMAI](https://github.com/SMUnlimited/AMAI) for more. The host
picks it per slot. Nobody meets it otherwise, and the three levels of 1.29.2 play Blizzard's `Scripts\<race>.ai` as
before.

| | Insane | Master |
|---|---|---|
| Script | `Scripts\human.ai`, `orc.ai`, `undead.ai`, `elf.ai` | `Scripts\OpenWorkWork.ai` for all four races |
| Income | twice what its workers bring | the same |
| Sees enemies in the fog | yes, through the natives | yes, through the same ones |
| `GetAIDifficulty`, `MeleeDifficulty` | Insane | Insane |

## How it plays

The script is ours, line by line. It takes nothing from AMAI, whose license does not allow that, and no function of
Blizzard's `common.ai`, only the natives declared there and in `common.j`. Two threads run beside each other.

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

## Income

A Master's workers bring [what an Insane computer's do](food-and-upkeep.md#what-upkeep-takes). A stronger level that is
poorer than the one below it would be hard to explain in a list that goes from the weakest to the strongest. With an
ordinary income the script is not strong enough yet: it lost all four games against Insane on Echo Isles.

## Maps with a computer of their own

`StartMeleeAI(player, script)` names Blizzard's race script, and for a Master `G_BotMeleeScript`
(`ai/g_bot_master.c`) answers ours. Two calls stay as they are:

- A script that is not one of the four, which is what a campaign or a map with its own opponent starts.
- A race script or a `common.ai` that the map itself brings. A map that has AMAI in it plays AMAI, and the log says
  "player N, a Master, plays the map's own computer".

`GetAIDifficulty` and `MeleeDifficulty` have three values and answer Insane (`WC3_ScriptAiDifficulty`), so a map's script
never meets a fourth. The level goes over the network in the byte the lobby slot already has, and only the host's game
runs the script.

## Saved games

The level and the script's state are in the [save](save-load.md). A script goes on only in the same program, so once a
release changes `OpenWorkWork.ai`, a game with a Master from before does not load any more. The game says so.

## Measured

MEASURED

## Changing it

- `Scripts/OpenWorkWork.ai` is `games/warcraft-3/share/Scripts/OpenWorkWork.ai`, a loose file of the installation. Edit
  it and start a game, no build is needed.
- `python3 tools/oww.py match MAP human:master orc:insane` plays [computer against computer](match-runner.md). A draft
  plays as `--import "Scripts/human.ai=draft.ai"`, for both levels.
- `DisplayText(GetAiPlayer(), "...\n")` writes to the game's log.
- The game finds a wrong name or a missing argument only when it plays that line.
  `wc3_ai_master.every_name_in_the_script_is_declared` checks the whole script, and
  `wc3_ai_master.the_script_plays_every_race` plays three minutes with each race. A native the script starts to use also
  goes into the fixtures `games/warcraft-3/tests/resources-src/Scripts/common.j` and `common.ai`.

Left for later: styles of play, a level that wins with an ordinary income, Town Portals, and transports to an island.
