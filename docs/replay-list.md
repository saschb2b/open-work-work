# The replay list

Single Player's View Replay button (`menu_view_replay`) opens the list of every replay below `<home>/replays`. What a
replay is, how it is recorded and played is in [Replays](architecture/replays.md).

1.29.2 names an automatically saved replay by the minute it was saved and its list shows that name alone, so after some
weeks nobody finds the game they look for. The list says which map it was, who played and how long, finds a replay by
any of it, and new replays can carry it in their name ([#2971](https://github.com/saschb2b/open-work-work/issues/2971)).

## What the player sees

| Part | What it does |
|---|---|
| Search replays | Live, as typed, through every folder. Every word must be found, spelled right or nearly so, in the file's name, the map, the players, the folder, the races or the day ([below](#what-a-search-finds)) |
| Newest First, By Map, Longest First | the order of the replays; folders stand first, by name. Each visit keeps the order of the last |
| The rows | name, map, players (people before computers) and length. A replay of another version, or a damaged file, has its name alone |
| Automatically Save Replays | Off, Named by date (1.29.2's name) or Named by map and players ([below](#automatically-saved-replays)). The [Options page](gameplay-and-sound-options.md) has 1.29.2's checkbox for the same setting |
| The map's pane | 1.29.2's: map, preview and number of players. Below it, ours: length, day and one line per player with race and team |

Emptying the search opens the folder of the replay that was selected, as in the [map lists](map-browser.md). In the box
Return leaves it, Escape empties it and then leaves it, Up and Down move the selection.

A replay that does not open, for instance because its map is not on this computer, says why in a box over the list
([opening a file](architecture/replays.md#opening-a-file)). OK, Return and Escape close it. A replay somebody sent does
not have to be in the list: a double click on the file plays it, and so does dropping it on the window.

## How it is built

The button opens retail's `ViewReplayScreen.fdf` (`games/warcraft-3/menu/screens/view_replay.c`, bound through
`generated/view_replay_screen.h`). The glue sprite layers have no View Replay pose; the screen takes
`BattlenetCustom`'s, which LAN Join uses, since `LocalMultiplayerJoin.fdf` anchors its list and map pane where
`ViewReplayScreen.fdf` does (Custom Game's pose puts its right panel too far right for the pane). The search box is the
map lists' (`MapFilter_SearchBox`), the pop-ups are copies of the Options' (`UI_ClonePopupMenu`).

The menu reads no file itself: two `menuImport_t` entries do it in the client.

| Import | Client | What |
|---|---|---|
| `ListReplays(dir)` | `CL_ReplayList` | `FS_ListUserFiles("replays/<dir>", ".owr")`: the folder's folders by name, each with a trailing `/` (hidden ones left out), then the base names newest first by modification time, as `FS_ListSaves` lists saves; `dir` is `""` or a folder such as `Autosaved/Custom`, and one that leaves the replays folder is refused |
| `ReadReplay` | `CL_ReplayReadHeader` | `Replay_ReadHeader` of `<home>/replays/<name>.owr`, `name` relative to the replays folder (`Autosaved/Custom/Replay_...`); an absolute path, `\` or `..` is refused, and so is a replay of another format version or `BZ_PROTOCOL_VERSION`, which playback refuses too |

`menu/replay_list.c` keeps what the list knows of each file:

- **Names first.** `ReplayList_Scan` lists every folder at once, up to 8 deep and 4096 files (more are left out and
  logged). A name costs no file access of its own.
- **Headers a few at a time.** `ReplayList_Read` reads those of the rows on screen before the list is drawn, then 8 a
  frame. 500 replays open at once and are all read a second later. A search shows what it found so far and says
  `Searching...` while nothing was found and headers are still unread.
- **Rows.** `ReplayList_Rows` makes the folder's rows, or the search's. The selection stays on its file while headers
  come in (`ViewReplay_Update`), and the list moves with it only when it was in view.

| Frame | Filled with |
|---|---|
| `FileListFrame` | a `MapListBox` clone of the folder shown: in a folder first `UP_ONE_LEVEL` ("(up one level)", `icon-folder-up.blp`), then its folders (`icon-folder.blp`), then its replays (`icon-file-melee.blp` with no player count, as retail); the first row is selected. Click selects (`menu_replay_select <n>`); double click or Return (`menu_replay_open`) opens a folder with "(up one level)" selected, goes up with the folder left selected, or watches a replay. Each visit starts in the replays folder |
| `MapInfoPaneContainer` | a `MapInfoPane` clone of the header's map, read as the lobby reads it (`LAN_ParseMapInfo`); a map not on this computer shows the header's map name and, in the empty preview's box, `UNKNOWNMAP_DESCRIPTION` (`UI_MapPreviewNote`: the pane is too low for a description, in whose hidden frame the words stood unseen); a folder or an unreadable replay leaves it empty and hides `MaxPlayersIcon`, as retail shows no icon without a map |
| `NumPlayersLabel` / `Value` | the header's player count; two copies below carry `COLON_GAME_TIME` (the length) and `COLON_GAME_CREATION_TIME` (the header's date, local time), then one line per player: name, race, team (`TEAM_FORMAT`, as the lobby) |
| OK (`KEY_VIEW_REPLAY`, "View Replay") | `menu_replay_watch`: `replay "<folder/name>"`, then the [playback](architecture/replays.md#playback); disabled for a folder, whose pane stays empty, and for a replay of another format version or protocol, whose rows stay empty and whose preview's box says `REPLAY_CONFIRM` ("Incompatible Replay!"). Retail keeps the button on a folder and answers it with "The replay file could not be loaded." |
| Cancel (`KEY_BACK`, "Back") | back to Single Player |

Scripts and pictures use `menu_replay_search <words>`, `menu_replay_sort <n>` and `menu_replay_autosave <n>`:

```sh
python3 tools/oww.py shot menu --size 1024x768 \
  --do 'wait 5; cmd menu_view_replay; wait 2; cmd menu_replay_search tempel; wait 1; shot found'
```

## What a search finds

The matcher is the map lists' ([how a search matches](map-browser.md#how-a-search-matches)).

| Words from | Example | How |
|---|---|---|
| the file's name, the map, the players | `cora`, `lost temple`, `tempel` | anywhere in a word, with small typos. The row shows them, so they count as its name and are marked |
| the folder and the races | `multiplayer`, `night elf` | the same, below the note `Found by folder, race or date:`. A race is found by the game's word for it and by the English one |
| the day it was played | `2026-12-14`, `14.12.`, `12/14`, `20261214`, `december 2026` | from the first figure or letter |

`replay_query` joins a day typed in figures into one word, because `2026-12-14` was three numbers, which every game of
that December had somewhere. The list keeps the day as year first, day first and month first (`replayFile_t.date`), so
each way to write it finds the replay, whole or in part.

## Automatically saved replays

`sv_replay_autosave` says what is kept beside `LastReplay.owr` when a recorded game ends (`Replay_Autosave`,
`common/replay_record.c`): in `Autosaved/Custom`, or `Autosaved/Multiplayer` when the server opened the network port.

| Value | Setting | Name |
|---|---|---|
| 0 | Off, the default as in 1.29.2 | none is kept |
| 1 | Named by date | `Replay_2026_12_14_2130`, the local minute it was saved, as 1.29.2 |
| 2 | Named by map and players | `2026-12-14 Twisted Meadows, Anna and Ben vs Cora` |

The second kind of name is made by `Replay_GameName` from the header:

- The sides are the lobby's teams, `vs` between them. A game of one side alone names its players without `vs`. A co-op
  partner stands with the player they share, an observer is left out.
- Past 80 bytes of names it says how many played: `2026-12-14 Emerald Gardens, 12 players`.
- What a file system refuses (`< > : " / \ | ? *` and control characters), colour codes and double spaces are left out.
  A letter outside ASCII stays whole.
- A second game of the same day, map and players gets ` (2)`, up to ` (999)`. A replay saved within the same minute under
  1.29.2's name gets the number too; it replaced the one before.

### In 1.29.2

Measured with `tools/oww.py retail` (2026-12-13):

| What | 1.29.2 |
|---|---|
| Automatically Save Replays | off by default (no `Gameplay\autosaveReplay` value in the registry) |
| Where | `Replay\Autosaved\Custom` after a single-player custom game, `Replay\Autosaved\Multiplayer` after a LAN game (one human and a computer was enough); `LastReplay.w3g` is written too |
| Name | `Replay_YYYY_MM_DD_HHMM.w3g`, the minute the file was saved: games of 0:37 and 0:42 saved at 09:01:23 and 09:06:18 were named `0901` and `0906`, though both began the minute before |
| View Replay list | folders first with the folder icon, then replays by name without the extension, with the map icon; the first row is selected and a folder shows an empty map pane |
| Opening a folder | double click; its first row "(up one level)" (`icon-folder-up`) is selected |
| Delete | none on View Replay (its FDF has only View Replay and Back; Delete does nothing); deleting is in the score screen's Save Replay panel |
| After a replay | its end shows the score screen with OK only; OK leads to the Single Player menu. Without a score screen (`EndGame(false)`) the last frame holds about 1 s, then Single Player |
| After a game | the score screen's OK leads back to where the game was made: Custom Game, or the LAN screen |

Not measured: the folder of a campaign mission's replay.

## Tests

| Command | What it checks |
|---|---|
| `test menu 'menu_replay_search*'` | the search by each part, days in figures, typos, the note, 500 replays read a few a frame, the sort, a damaged file, the setting |
| `test menu 'menu_view_replay*'` | the rows of the selected replay, OK and double click, a replay of another version, folders, the way back after a replay |
| `test menu 'menu_replay_failed*'` | the box over the list and over the main menu, its words, its keys |
| `test core 'replay_playback*'` | also why a file cannot be watched, and a file dropped at the menu and during a game |
| `test commands 'replay_list.*'` | `FS_ListUserFiles` |
| `test server-net 'server_replay_names*'` | the names made from map and players, forbidden characters, long lists of names, a free name |
| `test server-net 'server_replay_autosave*'` | a game on this computer, a LAN game (the server's port open), 1.29.2's name unchanged, one game after the other, and none kept without the setting |
