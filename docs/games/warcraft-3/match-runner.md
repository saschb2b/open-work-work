# Computer against computer

`tools/oww.py match MAP A B` plays two computers against each other, several games at once and without a window, and
counts who wins. It answers "is this computer stronger than that one" with a number, for changes to the
[player AI](player-ai.md) and to [our own computers](master-computer.md), Hard and Master
([#2139](https://github.com/saschb2b/open-work-work/issues/2139)).

```bash
tools/oww.py build release                     # the games run build/release/bin
tools/oww.py match "Maps/FrozenThrone/(2)EchoIsles.w3x" human orc --games 10
tools/oww.py match "Maps/(2)PlunderIsle.w3m" undead:insane undead:normal --minutes 40 --seed 7
tools/oww.py match "Maps/FrozenThrone/(2)EchoIsles.w3x" human human:normal --import "Scripts/human.ai=build/mine/human.ai"
```

- A side is `RACE[:LEVEL]`: `human`, `orc`, `undead`, `elf` or `random`, at `easy`, `normal`, `hard`, `insane` (the
  default) or `master`.
- `--import PATH=FILE` writes a file into the map, as in `tools/oww.py parity`. A script there replaces 1.29.2's for
  **both** sides if they play that race, so compare two scripts through two races or two series. A Hard or Master computer
  of that race [plays it too](master-computer.md#maps-with-a-computer-of-their-own).
- `--minutes` (60) ends a game nobody has won, `--jobs` (half the processors) sets how many run at once, `--timeout`
  (3600) how many wall seconds one may take, `--debug` takes the debug build, `--name` names the folder.
- An hour of game time takes about four minutes with six games at once on the reference machine.

## What a game is

Each game is a dedicated server of its own with `-com_fast_forward` and an empty user folder. The console commands of
the lobby (`lobby_start_local`, `lobby_config`, `lobby_options`, `lobby_slot`) seat two computer slots, so the map's
own melee triggers and `Scripts\<race>.ai` play the game as they do in a Custom Game. The tool adds
`tools/parity/match_watch.j` to a private copy of the map. It gives no orders. Once a game minute it writes down both
sides' food, gold, lumber, gold mined, Hero levels, units, buildings and total score, and it notes the melee rules'
victory or defeat, after which the tool ends that server.

A side **wins** when the other is out by the melee rules (`MeleeCheckForLosersAndVictors`), which is when its last
building falls. A game nobody won in `--minutes` is **undecided**. Its line says who led by total score, which is no
win: a computer that has razed all but one building and then stands still has not won. A server that ended with an
error or ran out of `--timeout` is **broken**, counts for nobody, and makes the command exit 1.

The last line gives the wins and the sign test: how often two *equal* sides would give a result at least that uneven.
Five wins of five are 6%, nine of ten 2%, seven of ten 34%. Undecided games are left out of it, so read their number
too.

`build/match/<name>/` keeps `results.json` (each game's seed, slots, winner, second and the rows of every minute) and
`game-<n>.log`, the server's log.

## One game again

Game *n* plays seed `--seed` + *n* − 1, and the sides swap slots with every seed, since the first slot's start location
may be the better one. `--seed 3004 --games 1` plays the fifth game of `--seed 3000` again on the same build, move for
move, which is how a crash after an hour of play can be looked at in a debugger.

`wc3_seed N` is the engine's side of it (`G_RunSeed`, `core/g_state_hash.c`): the seed a run otherwise takes from the
clock. The tool also sets `wc3_test_fixedseed 0`. A dedicated server loads `+map` once before the lobby opens, and that
[direct launch](server-tick.md#same-game-every-run) went back to Test Map's one seed: eight games of eight seeds were
the same two games, one for each order of the slots.

## First series

Insane against Easy of the same race with 1.29.2's own scripts, on `Maps/FrozenThrone/(2)EchoIsles.w3x`, eight games of
45 minutes each, seeds 3000 to 3007, on df85102a9 (2026-12-22):

| Race | Insane wins | Easy wins | Undecided (ahead by score) | Broken |
|---|---|---|---|---|
| Human | 0 | 0 | 8 (Insane 3, Easy 5) | 0 |
| Orc | 0 | 0 | 6 (Insane 2, Easy 4) | 2 |
| Undead | 0 | 0 | 8 (Insane 5, Easy 3) | 0 |
| Night Elf | 1 (17:49) | 1 (28:46) | 2 (Easy 2) | 4 |

Our computers hardly ever finish a game, and Insane is no stronger than Easy. Both say more about our
[player AI](player-ai.md) than about the scripts, so its gaps come before a stronger script. The rows show the same
gold mined on both sides for the first ten minutes, because ours gave Insane no
[income of its own](food-and-upkeep.md#what-upkeep-takes) then. The broken games were crashes of the game, both fixed
since: Ensnare on a worker between two chops
([#3179](https://github.com/saschb2b/open-work-work/issues/3179)) and a Wisp that waited for its Entangled Gold Mine
([race mechanics](race-mechanics.md#race-specific-gold-mining)).

The same games once [the captain fights as one](player-ai-captain-fight.md), with both crashes fixed:

| Race | Insane wins | Easy wins | Undecided (ahead by score) |
|---|---|---|---|
| Human | 1 (27:57) | 0 | 7 (Insane 5, Easy 2) |
| Orc | 0 | 0 | 8 (Insane 7, Easy 1) |
| Undead | 2 (27:38, 43:10) | 0 | 6 (Insane 3, Easy 3) |
| Night Elf | 1 (17:04) | 1 (23:05) | 6 (Insane 2, Easy 4) |

And once [its group stays together](player-ai-captain-group.md) and it weighs a fight and picks its next gold mine as
1.29.2 does (2026-12-23):

| Race | Insane wins | Easy wins | Undecided (ahead by score) |
|---|---|---|---|
| Human | 8 (18:59 to 28:11) | 0 | 0 |
| Orc | 8 (17:56 to 29:59) | 0 | 0 |
| Undead | 8 (21:11 to 41:09) | 0 | 0 |
| Night Elf | 7 (14:25 to 33:09) | 0 | 1 (Easy 1) |

In the undecided game, seed 3003, Easy destroys the Insane army in minute 33 and does not finish it off, although every
building left can be walked to. Why is open.

With the release build of 0.24.0 (2026-12-26), whose computers also pick [their targets](target-choice.md), cast
[their spells](ai-spell-rules.md) and use [their items](ai-item-rules.md) as in 1.29.2, every game has a winner:

| Race | Insane wins | Easy wins | Undecided |
|---|---|---|---|
| Human | 8 (15:33 to 21:55) | 0 | 0 |
| Orc | 8 (13:59 to 44:03) | 0 | 0 |
| Undead | 8 (15:06 to 27:40) | 0 | 0 |
| Night Elf | 7 (20:05 to 26:29) | 1 (18:25) | 0 |

## Insane against Insane

One game of 40 minutes for each pairing of two races, seeds in the order Human and Orc, Human and Night Elf, Human and
Undead, Orc and Night Elf, Orc and Undead, Undead and Night Elf. Decided games before and after that same change
(2026-12-23):

| Map | Seeds | Before | After |
|---|---|---|---|
| Twisted Meadows | 60 to 65 | 3 of 6 | 6 of 6 (20:25 to 36:40) |
| Lost Temple | 70 to 75 | 5 of 6 | 4 of 6 (23:54 to 37:08) |

All undecided games, before and after, have a Night Elf in them. Seed 73 is still being fought at the end. How many games
1.29.2's computers finish has not been measured.

### A last building no army can walk to

On Lost Temple with seed 71 the Night Elf has a Moon Well and a Huntress left from minute 32 on, and the Human's army
stays at home for the rest of the game. The Moon Well stands in a ring of trees without
[a way two cells wide](player-ai-enemy-targets.md#the-way-on-foot), so `GetEnemyExpansion` and `GetEnemyBase` answer
nobody, and `AnyPlayerAttack` in `common.ai` has no target for the army. The width is 1.29.2's own rule, so its computers
should stand still there too. Nobody has watched them do it.

How our own computers do against 1.29.2's is on [their own page](master-computer.md#measured).

## Tests

`make test-oww-match` (`tests/test_oww_match.py`) covers the lobby commands, the rows, the count and the servers'
lifetimes with a stub server; `wc3_same_game_every_run.a_run_starts_from_the_seed_it_is_given` covers `wc3_seed`.
