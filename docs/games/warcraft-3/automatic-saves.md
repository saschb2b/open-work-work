# Automatic saves

A game that one person plays alone saves itself: every five minutes of play, and once when a campaign mission begins
([#2968](https://github.com/saschb2b/open-work-work/issues/2968)). 1.29.2 saves nothing by itself, only replays. A
crash, a power cut or a forgotten save cost the whole mission.

## What the player has

- **Load Saved Game** in the main menu and **Load Game** in the Esc menu begin with the automatic saves, as "Automatic:
  Human02_2026-12-26_14-35-12". The player's own follow. Both open on the newest save, whoever made it, so after a crash
  the right one is already selected.
- **Three** are kept, over all maps: at the usual five minutes one is up to 5 minutes old, one up to 10, one up to 15.
  More of them would push the player's own saves out of the list's first page, and an older one is rarely worth more than
  the save a player made on purpose.
- **Save automatically** under the main menu's list: *Off*, *Every 5 minutes* (from the start), *Every 10 minutes*,
  *Every 15 minutes* (`sv_autosave`, minutes, 0 for never). Off means none at a mission's beginning either.
- Nothing is said when one is made. Only when it could not be written, for example on a full disk, does the error line
  say so.
- When the folder holds saves of another version of the game, a line under the main menu's list says how many. They
  cannot be loaded ([why](save-load.md#save-compatibility-policy)) and were left out without a word before.

The switch stands under the list it fills, as *Automatically Save Replays* stands in View Replay
([rule](../../design/guidelines/additions-are-opt-out.md)). The Options pages have no room for it either
([limits](../../design/patterns/options-pages.md#limits), #2962).

## When

`G_RunAutosave` (`games/warcraft-3/game/session/g_autosave.c`) runs at the end of every frame, when the script's queue is
empty and nothing waits for the score screen. It saves when all of this holds:

| Condition | Why |
|---|---|
| One person plays, at this machine | A LAN game's save shows everything through the fog, and [who may have it](multiplayer-save-load.md) is the host's choice. A co-op campaign on [one seat](coop-campaign.md) counts as one person: the host's machine keeps the save |
| The game goes on for them | Not after a victory or defeat |
| `sv_autosave` minutes of game time since the last one, or a mission's beginning | Game time, so a pause does not count |
| 3 s of play without a cinematic, a dialog, the quest log or a pause | A save in the middle of a cinematic loads into it, and one between two scenes would interrupt both |
| No agent plays through the [SC2 API](sc2api-agent-interface.md), and it is no game of computers alone | Nobody would load it |
| The map's script does not listen to saves | Below |

A due save waits for its moment and does not get lost. The clock starts again at a load.

**A map that listens to saves has none.** The fifteen maps of the bonus campaign's first two acts (`OrcX01*` and `OrcX02*`)
use `EVENT_GAME_SAVE`: when the player saves, they put the other zones' saves under that name, and look for them there
after a load ([zones](save-load.md#lazy-manual-save-checkpoints)). The event must not go off for a save nobody asked for.
Without it a loaded game has lost its other zones. Of the 97 campaign maps and 227 other maps on the disk here no other
one listens.

## How

The game asks the server for an ordinary named save (`SESSION_SAVE_NAMED`), so the file, its control groups and its folder
are the same as of any other. `G_AutosaveCheckpoint` answers the server's two calls about it, so that the map's event and
"Game saved." are left out. Then `autosave_prune` deletes the automatic saves after the third.

The name is the mark `~`, the map and the moment (`common/save_names.h`). `WC3_SaveIsAutomatic` asks for both the mark and
the moment, and a name typed in the Save Game panel loses the mark, so a player's save never counts as an automatic one.
The Save Game panel does not list them: a click there takes the row's name for the save to write.

`WriteGame` does not wait for the disk with an automatic save. That wait was the longest and least predictable part of a
save, up to 1.6 s ([host transfer](../../architecture/host-migration.md#saves)). A power cut in the seconds after it can
cost this one, and the one before is still there.

## What a save costs

A save was 22 to 58 MB, and nine tenths of it were zeros: pools and tables are written with their unused fields. A record
of 64 bytes and more is now written as runs of "so many zero words, then so many words as they are"
(`session/save_bytes.c`). That is quicker than writing the zeros, so every other save profits too.

Release build on the Linux machine of [the older numbers](../../architecture/host-migration.md#saves), 2026-12-26, one
human and computer players, 6 to 13 automatic saves each (`sv_autosave 1` and
`oww tick MAP --ticks 6200 --warmup 0 --home DIR`). Median (shortest to longest):

| Map | Save before | Save now | Game stopped before, without the wait for the disk | Game stops now |
|---|---|---|---|---|
| Human02 | 22.9 MB | 3.2 MB | 33 ms | 21 ms (20 to 24) |
| (4)LostTemple | 41.3 MB | 5.2 MB | 105 ms | 34 ms (31 to 34) |
| (12)DivideAndConquer | 54.4 MB | 6.5 MB | 75 ms | 44 ms (41 to 46) |
| DotA 6.78c | 38.9 MB | 6.8 MB | 64 ms | 56 ms (54 to 63) |

The server has 100 ms from one step of the game to the next, and the longest step with a save in it took 76 ms. So units
do not stop. The picture and the camera run beside the server on a thread of their own
([where it is on](../../architecture/threads.md)). That is why saving is on from the start.

## Not done

- Multiplayer. [Host transfer](../../architecture/host-migration.md) keeps a LAN game going when its host is lost.
- The Esc menu's Load panel has no room for the line about other versions.
- 1.29.2 has a screen of its own for *Load Saved Game* (`LoadSavedGameScreen.fdf`) with a pane for the save's map. Ours is
  a panel in the Single Player menu.

## Tests

`wc3_autosave.*` (`games/warcraft-3/game/tests/t_autosave.c`): when, when not, what is kept, the lists. `wc3_save.*` in
`t_save_bytes.c`: the format. `menu_saved_games.*` (`games/warcraft-3/tests/test_menu_saved_games.c`): the main menu's list,
its pop-up and the line about other versions.
