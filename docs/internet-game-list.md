# The Internet game list

The main menu's Battle.net button (`menu_online`) opens a screen of its own for finding an Internet game:
`games/warcraft-3/menu/screens/online_browser.c`. The service underneath is the EOS adapter
([Epic Online Services integration](architecture/epic-online-services.md)); the LAN list (`menu_multiplayer`,
`lan_join.c`) lists LAN games only.

## What the player sees

| Part | What it does |
| --- | --- |
| Search | Live, as typed. Every word must be found, spelled right or nearly so, in the game's name, its map's file name (not its folders) or the host's name. Games whose name has the words come first, then those found by host or map file, then near ones, each group below a grey note; the matched letters are highlighted ([how a search matches](map-browser.md#how-a-search-matches)). |
| Player Name | The `name` cvar, applied on Return, Escape, Join and leaving the screen; the host's lobby shows it. |
| Open Games / All Games | Rooms with a free slot only (the default), or full rooms too. The service filters this, so a change is a new search. |
| Any Map / Maps I Have | Hides games whose map this player lacks or has in another version. Local. |
| Players, Game, Host, Age | The list's columns. A click on a title sorts by it, within each group of a search; a second click reverses it. The sorted title is white with `+` (ascending) or `-`. Ties fall back to the newest room, then its address, so refreshes do not reorder equal rows. |
| Row colours | Blue: the map is not installed and downloads from the host on joining. Orange: no Join for the map: another version is installed (same path, other CRC), or its path is one the download would not store. Red player count: the room is full. These are `Online_CheckMap`'s verdicts ([Maps](architecture/epic-online-services.md#maps)). |
| Details | The selected game's map preview, suggested players, size, tileset and description from the player's own copy of the map (the W3I, read once per selection), then Game Creator (the host), Game Speed, Players (`3 of 10, 7 open`), Created (`12 min ago`) and Your Map (Yes, Downloads on join, Another version, Cannot download). Without a copy the description says the map downloads on joining, or why it cannot. |
| Join Game | On for a game with a free slot whose map is installed in the host's version or downloads on joining (`OnlineList_Joinable`, Online_Join's rule). Double click and Return join too. |
| Refresh | A new search that also reads the listed maps from disk again (a map added while the screen was open). |
| Status | The label above the list shows the service's state (signing in, searching, no games, an error) until games are listed, then `Games: 5 of 8`. The line under Internet Game Setup always shows the service's status. In the lobby each new status is a chat notice (`GameSetup_ShowOnlineStatus`): that the game is hosted, an error, or how a guest reaches the host, `Connected to the host (direct connection).` or `(relayed connection)`. It used to replace the Game Name and ran over that row's label (#2910). |

After the service's rooms, the list shows the newest Internet game this player holds a rejoin token for, while its
host answers that the game still runs, as `<game name> (in progress - rejoin)` with its players; Join on it rejoins
that game ([Internet rejoin](architecture/internet-rejoin.md)).

The list searches again every 15 seconds while the screen is open (`OB_REFRESH_MSEC`), and once when signing in
finishes. It keeps the selected game selected across refreshes and re-sorts by its address.

## Where it comes from

The frames are retail `LocalMultiplayerJoin.fdf`, cloned once as `OnlineBrowser` (as the map browser clones it), so
the LAN screen keeps its own: the search box is `PlayerNameEditBox` made narrower with a clone of it and its label
beside it for the name; the filter popups are clones of the options screen's `ModelDetailMenu`; the Players,
Created and Your Map rows and the description are clones of `GameCreatorLabel`/`Value` and the map pane's
`MapDescLabel`/`Value`. Load becomes Refresh. `M_Shutdown` clears every frame when a game starts, so the screen
builds its clone again when its root no longer holds it.

The list is the menu library's map list control with columns: `uiMapListControl_t.Columns` gives each tab-separated
cell's left edge, `Header` is a row of titles above the entries, `HeaderCommand` gets the clicked column, and
`ActivateCommand` runs on a double click (`menu_control_map_list.h`, `UI_MapListSelectRow`). The list's
`generation` moves only when a row changed: the screen rebuilds the rows every frame, and a double click needs
both clicks on one generation.

`games/warcraft-3/menu/online_list.c` decides what the list shows: the search, the filters, the sort, each row's
text and the header. It is pure, and `games/warcraft-3/tests/test_online_list.c` tests it.

Commands: `menu_online_select N`, `menu_online_sort N` (0 Players, 1 Game, 2 Host, 3 Age), `menu_online_slots N`
(0 Open Games, 1 All Games), `menu_online_maps N` (0 Any Map, 1 Maps I Have), `menu_online_refresh`,
`menu_online_join`.

## What each lobby publishes

`online_attributes` in `common/online_game.c` is the one table both sides use: a host publishes every row but an
optional text without a value (`Online_UpdateHost`), a search reads every row (`Online_ReadAttribute`) into
`onlineGame_t`.

| Key | Type | Required | Value |
| --- | --- | --- | --- |
| `name` | string | yes | The game's name: the host server's `svs.lobby.map_name`, the map's title |
| `map` | string | yes | The map's whole path, under `MAX_PATHLEN` (256) bytes. Copies up to 0.19.1 hold 79 characters: they refuse to host a longer one and leave such a room out of their list |
| `crc` | int | yes | CRC-32 of the map file |
| `speed` | int | yes | 0 slow, 1 normal, 2 fast |
| `slots` | int | yes | Open and human slots |
| `players` | int | yes | Humans in the room |
| `host` | string | no | The host player's `name` |
| `created` | int | no | Unix seconds the lobby was created (`Online_Created`) |
| `game` | string | no | A running game's id while it takes a late observer; not published in a lobby ([Internet observers](architecture/internet-observers.md)) |
| `observe` | int | no | 1 while the running game takes a late observer: the started room is listed again only then (`Online_Admission`) |

A new row must be optional: copies of the same protocol then still list each other's games (an older host's game
shows `?` for host and age; an older viewer ignores the new keys). Lobby attributes are not the engine's wire
format, so neither `BZ_PROTOCOL_VERSION` nor the search bucket (`<game>-<protocol>-<edition>`) changes for them.
A required row changes which lobbies list at all: that needs a new bucket. Remote text that does not fit its field
is refused, not cut, and control characters become spaces (`Online_SetAttribute`), so a name cannot break the
list's tab-separated cells.

The search asks the service for the bucket and, unless All Games is chosen, `EOS_LOBBY_SEARCH_MINSLOTSAVAILABLE >= 1`
(at most 64 results, `ONLINE_MAX_GAMES`). The search text, the map filter and the sort are local: EOS search
parameters are joined with AND and compare one attribute each, case-sensitively, so they cannot express a search
over the game's name, the map and the host at once.

What joining each listed game would do about its map (`onlineGame_t.map`) is decided by the adapter
(`Online_MapState`) with the join's own rule, `Online_MapVerdict` in `common/online_map.c`, on the file at the
host's path and its CRC. Each path is read once per visit (`Online_Begin`) or Refresh, not on every automatic
search, which would read every listed map, megabytes each, every 15 seconds; joining reads it again
(`Online_CheckMap`). `client/cl_main.c` turns `onlineMap_t` into the menu's `menuGameMap_t`, whose 0 is "not
checked" for LAN rows.

## Testing

| Command | What it covers |
| --- | --- |
| `tools/oww.py test menu 'online_list.*'` | Search with typos and its groups, filters, sort and ties, ages, row text, header |
| `tools/oww.py test menu` | Also `menu_fdf.internet_list_filters_sorts_searches_and_joins_by_service_index`: the screen through its commands with fake `mi.Online_*` (run the whole suite: the menu tests need an earlier test's `M_Init`) |
| `tools/oww.py test menu 'menu_lobby_online_status.*'` | The service's state in the lobby's chat, and the Game Name it leaves alone |
| `tools/oww.py test core 'online_game.*'` | The attribute table, its required rows, types, bounds and sanitising |
| `make EOS=1 EOS_SDK_ROOT=... test-eos-service` | `online_service.listed_maps_are_read_once_until_a_rescan` (the map-state cache) and the adapter's other offline tests |

The list with canned rooms, without an Epic deployment: an EOS build registers `online_fixture` when
`OWW_UI_TEST=1` (as `click` and `type`; `tests/online_fixture.inc`). Its rooms use retail TFT maps, so the player's
install decides which are "same"; one is flipped to another version and two are not installed (they download on joining). A separate tree keeps the
debug build as it is:

```sh
make EOS=1 EOS_SDK_ROOT=<sdk> BIN_DIR=build/eos/bin LIB_DIR=build/eos/lib build/eos/bin/openwarcraft3
OWW_UI_TEST=1 LD_LIBRARY_PATH=build/eos/lib build/eos/bin/openwarcraft3 -data <wc3> -tft +set vid_hidden 1 \
    +screenshot 360 +com_frame_limit 380 +menu_online +online_fixture +menu_online_sort 3
```

`+wait 120 +click "PlayerNameEditBox#2" +type t` after it types into the search box (`#2`: the LAN screen's box
has the same name). Test builds (`openwarcraft3-tests`) write no screenshots. The fixture's rooms have no lobby
handles, so Join does nothing there.
