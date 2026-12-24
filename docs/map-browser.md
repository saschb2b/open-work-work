# The map browser

Finding custom maps and copying them into the right folder by hand is slow, and every player in a LAN group needs
the same file. The map browser searches [epicwar.com](https://www.epicwar.com/) from inside the game, downloads a
map with one click into a fixed folder, and selects it in the screen the player came from.

## What the player sees

**Online Maps** sits above the map list of the LAN **Create Game** screen and below **Game Settings** in the
single-player custom game. It opens a screen laid out like Warcraft III's own LAN game list
(`LocalMultiplayerJoin.fdf`, cloned so the LAN screen keeps its frames):

- **Map Name**: words of the map's name. **Search** (or Return in the box) asks the site. The screen opens with the
  site's newest maps. A misspelled name is found too ([below](#a-misspelled-name-on-the-site)), and the list shows how
  close each map is ([how a search matches](#how-a-search-matches)).
- **Sort** and **Players** popups beside **Maps:** (the options screen's popup art): *Newest First*, *Most
  Downloaded* or *Best Rated*; *Any Players* or at least 2, 4, 6, 8, 10 or 12 player slots. A change searches again.
- **Maps:** 20 maps a page; **More Maps** adds the next page below (up to 200 rows). A map already on disk is
  green.
- **The info pane**: name, player slots, the site's preview picture, suggested players, map size, tileset; below it
  author, game version, file size, downloads, **On Disk** (green *Yes*, *No*, or *No (the site has a newer
  version)*), and the description.
  - **The preview's box** says *Loading preview...* until the picture is there, and *No preview* when the site has
    none or it could not be fetched or decoded (a map on disk shows its own). An empty box said neither.
  - **The description** is the lobby chat's TEXTAREA (GameChatroom's `ChatTextArea`, the map list's scrollbar art)
    with the pane's small text: wrapped, in whole lines down to the panel's inner edge (`MB_DESC_HEIGHT`, 0.072, five
    lines), its first line on top, scrolled by its arrows or the wheel. It was the pane's TEXT, 0.17 high, and ran past
    the panel. The site's text is cleaned on the way in (`ms_text`): tags dropped, entities decoded, curly quotes,
    dashes, bullets, ellipses and no-break spaces (as entities or UTF-8) written in the ASCII the glue font has, at
    most one empty line between paragraphs, no breaks at its ends. Up to 1023 characters reach the screen (it was 511).
    The site itself cuts `https://` links to `https:` in its descriptions; that is in the page.
- **Download** stores the selected map. Once it is on disk the button reads **Use Map**: it returns to the screen the
  browser was opened from, opens the map's folder there and selects the map. **Back** returns without one.
- The line under **epicwar.com** says what happened last: the page count, the download's percent, where a map was
  stored, or why something failed.

Keys: Up and Down move the selection, Return downloads or uses the map (in the search box it searches), Escape goes
back. A controller reaches the buttons like any other glue screen's.

Any map the site serves can be downloaded, however large; a LAN host sends it to the other players the same way
([LAN map transfer](architecture/network.md#lan-map-transfer-protocol-27)). The download goes straight to disk, and
the content check reads the file in 64 KiB pieces. One bound remains, `BZ_MAPXFER_MAX_SIZE` (2 GiB − 1), far above any
real map: a page that states more shows the size in red with *too large* and Download off, `mapsite_get` refuses it
("the site states 3.00 GB, more than any map"), and a download stops once the server's announced length or the bytes
received pass it ("the server sends more than any map"). Until 0.1.0 the bound was 128 MB, the LAN transfer's old
limit, so a 177 MB map could not be downloaded.

## Where maps go

Downloads go to the user folder's `Maps` (`~/.local/share/warcraft-3/Maps` on Linux and the Steam Deck,
`%APPDATA%\warcraft-3\Maps` on Windows), which the game already searches:

```text
Maps/
  epicwar/
    index.txt                                 what the browser downloaded or found
    Footmen Wars/                             the site's category
      Footmen Frenzy Forever/                 the map's name without its trailing version
        FootmenFrenzyForever-v7.18.w3x        the site's file name
        FootmenFrenzyForever-v7.14.w3x        another version of the same map
    Melee/
      Lost Temple LV/
        4LostTemple_LV.w3x
        4LostTemple_LV (352913).w3x           a different file with the same name gets the site's id
cache/mapsite/<id>.tga                        preview pictures, decoded once
cache/maplist.txt                             the local map catalog (see Finding a map on disk)
```

- **The category folder** is the site's category for the map (*Tower Defense*, *AoS / MOBA* as `AoS MOBA`), cleaned
  like a name and cut to 32 characters (`MS_CATEGORY_MAX`); a map without one goes to `Uncategorized`. A few dozen
  categories keep the top level short after hundreds of downloads, and the map list shows them as folders. Maps
  downloaded before 0.2 stay in `Maps\epicwar\<Map>\`: `index.txt` still points there, and the search finds them.
- **The folder** is the site's map name with a trailing version (`7.18`, `v1.14b`; a bare number such as
  *Footmen Frenzy 2* stays) taken off, so a map's versions share one folder. Names are cut to 48 characters.
- **Names** keep printable ASCII only: `\/:*?"<>|`, control characters and Warcraft's `|c` colour codes go,
  characters outside ASCII are left out (a name of only those becomes `Map <id>`), repeated spaces and dots are
  joined, and Windows' reserved names (`CON`, `NUL`, `COM1`...) get a leading `_`. File names are cut to 80
  characters and must end in `.w3m` or `.w3x`. The path stays valid for `FS_UserMapPathValid`, so a LAN guest
  receives a browser map at the same path.
- **index.txt** has one line per map: the site id, the file's SHA-256, its size and its map path
  (`353280<TAB>4f02…<TAB>244814<TAB>Maps\epicwar\Lost Temple LV\4LostTemple_LV.w3x`). A newer line for an id
  replaces an older one.

## Never the same map twice

- **By the site's id.** A map whose id is in `index.txt`, with a file of the recorded size still at its path, is
  *On Disk*: **Download** becomes **Use Map** and nothing is fetched. A deleted file can be downloaded again.
- **By content.** After a download the file's SHA-256 is compared with every `.w3m`/`.w3x` of the same size below
  each `Maps` folder the game reads: the user folder's and the Warcraft III install's (`FS_GameDirectories`).
  Only files of equal size are hashed. When one is equal, the download is deleted and the index points at the file
  that was there, under its own name (*Already on disk: Maps\FrozenThrone\(10)RagingStream.w3x*).
- **Not a map, not kept.** A download must start with `HM3W` or an MPQ header; an error page saved under a map's
  name is deleted.

What this does not catch: a copy on disk that differs by even one byte (a re-saved or protected map) counts as a
different map, and a map the player got elsewhere is only recognised after its download, since the site publishes
no checksums.

## How a search matches

One matcher (`games/warcraft-3/menu/map_search.c`) serves the four lists with a search box: the maps on disk, Online
Maps, the [Internet game list](internet-game-list.md) and [the replays](replay-list.md#what-a-search-finds).

- **Words.** Each word of the search is looked for in each part of a map, in any order and any case. Colour codes are
  dropped. Names written together are split at case and digits (`ElementTD-v5` reads as *element td v 5*).
- **Where.** In the name, path, author (a game's host) and the site's category a word may sit inside a word or across
  words (`losttemple` finds *Lost Temple*, `frenz` finds *Frenzy*). In the description, suggested players, tileset and
  size it must start a word (`anchor` finds *anchored*, while `td` does not find *light dims*).
- **Typos.** A word of 4 to 7 letters may be one edit off, 8 or more two, in the first four parts only (a description
  has too many words for that): `tempel`, `hreo`, `footman frenzy`. Edits are inserts, deletes, substitutions and
  swaps of neighbours (`MapSearch_Distance`, optimal string alignment).
- **Numbers.** A number is found from its first digit on and takes no typo: `27` finds *v275*, `75` does not. One digit
  off is another version or another day, and the 13 of a date stands inside a time such as 21:30.

The results come in groups, the closest first, and the chosen sort orders each group:

| Group | Its maps | Its note |
| --- | --- | --- |
| `MAP_MATCH_NAME` | have every word in their name | none |
| `MAP_MATCH_TEXT` | have every word, some in another part | `Found in other details:` (games: `Found by host or map file:`) |
| `MAP_MATCH_FUZZY` | have every word, some with a typo | `Close matches:` |
| `MAP_MATCH_PART` | lack a word; Online Maps only, where the site listed them | `With some of the words:` |
| `MAP_MATCH_NONE` | show none of the words; Online Maps only | `Other results:` |

- **Notes** are grey rows (`UI_MAP_ITEM_NOTE`, `MapSearch_Note`). The selection passes over them (`UI_MapListStep`), a
  click on one does nothing, and it ends a double click. When no name has the words, the first note says so:
  `No map named "hreo". Closest matches:` (a search past 18 bytes is cut there).
- **Marks.** The letters that matched are gold, white on the selected row (`MapSearch_Mark`, `uiMapListItem_t.marks`).
- **The reason.** A grey word at the row's right names the part that has a word the name lacks: *author*, *category*,
  *description* (`MapSearch_Reason`). Nothing is said by colour alone.

## A misspelled name on the site

epicwar.com lists a map only when its name has every word of the search, whole, in any order (measured 2026-12-19:
*battle tanks* and *tanks battle* list the same maps; *battle tan* and *batle tnaks* list none). Part of a word or a
typo finds nothing there, so the matcher had nothing to rank. The game asks again with other words:

1. `map_words.c` looks each typed word up among known names and takes the closest known word: the same, then one it
   starts (`foot`, *footmen*), then one or two typos away as above; of equally close words, the one in most names. A
   word nothing known is near is left out, and so is a version, since the site needs every word.
2. Known names are a short built-in list of map kinds and well-known maps (`mb_known_names` in `map_browser.c`), the
   maps on disk, and the last 256 maps the site listed since the game started.
3. The screen hands the result over with the search: `mapsite_search ... -near battle+tanks -part tanks batle tnaks`.
   `-near` is the corrected search, `-part` the one word of it that the fewest known names have.
4. `client/cl_mapsite.c` asks for the typed words. Only when fewer than 5 maps have them (`MS_FEW`) does it ask for
   `-near`, and only when there is still no map for `-part`: at most two more requests, each at least a second after
   the one before. A search spelled right with enough results costs one request, as before.
5. New maps go below the rows, a map both searches found once. The list puts all of them in the groups above, by what
   was typed. **More Maps** continues the last search that found something.

The line under **epicwar.com** names the words: `6 maps with "battle tanks", page 1 of 2`, or
`6 maps, 4 with "footmen", page 1 of 1` when the typed words found two.

The list is grouped by name, file name, author and category only. A description arrives with the map's own page, one
selected map at a time, and its row would move under the pointer. More Maps can add to a group above the part of the
list the player looks at; the map on top of the view stays there.

## How the site is reached

**epicwar.com** serves plain pages to any client. Its `robots.txt` allows search and map pages and disallows `/api/`,
`/maps/*/download/` and `/maps/*/versions/` to crawlers. It has no terms of use page. The browser is a person's
client, not a crawler; the owner decided on 2026-12-02 to use the site this way:

- Every request is one the player asked for: opening the browser, a search, **More Maps**, a selection that rested
  for 0.4 s (its page and its preview), a download. A search that finds fewer than five maps is followed by at most two
  for corrected words ([above](#a-misspelled-name-on-the-site)). Nothing is fetched ahead, in bulk or in the background.
- At least one second between two requests, one at a time.
- The User-Agent names the project: `OpenWorkWork/<version> (+https://github.com/saschb2b/open-work-work)`.
- Search and map pages are kept for 10 minutes; previews are kept on disk.
- Only `www.epicwar.com` and its storage `fr-par-1.linodeobjects.com` may be reached, over HTTPS, on every redirect
  (`MS_UrlAllowed`).
- A download uses the link with the one-time token that the map's page hands out, as a browser does; a link older
  than five minutes is read again from the page first.

The site's previews are 256x256 WebP pictures (named `.jpg`, served as WebP whatever the request's `Accept` says),
linked from the search row and the map's page on its storage; `https://www.epicwar.com/maps/<id>/preview.jpg` serves
the same picture without a signature. They are decoded once into `cache/mapsite/<id>.tga`:

- with FFmpeg's decoder, which the game uses for movies, in a build with `FFMPEG=1` (the releases);
- otherwise, or when FFmpeg could not, with the system's libwebp (`client/cl_webp.c`), loaded at run time as
  `cl_http.c` loads libcurl (`libwebp.so.7`/`.6`, `libwebp.7.dylib`, `libwebp-7.dll`). Linux's debug build is
  `FFMPEG=0` by default, so before this it never showed a site preview: every one logged *could not be decoded*.
- A system with neither logs `webp: no libwebp on this system` once and the box says *No preview*.

A preview that failed is not asked for again while its row is listed (`no_preview`); a new search lists it afresh.

**wc3maps.com** has a JSON API, but Cloudflare answers every request that is not a browser's with a challenge,
`robots.txt` included. The browser does not try to get past that. `MS_HOST` and the parser are the places a second
site would plug in, once its operator allows a client like this one.

**Hive Workshop** disallows `/resources/*/download` in its `robots.txt` and is not used.

## Finding a map on disk

After years of LAN parties a `Maps` folder holds hundreds of maps, and a player remembers a scrap of the one they
want: half its name, its author, a word from its description. The LAN **Create Game** list has a search row above
its maps: a **Search maps...** box, a **Sort** popup (*By Players*, *By Name*, *Newest First*) and a **Players**
popup (*Any Players*, *2+* ... *12+* slots). The single-player custom game has the search box only, at the top of
its left column; its list keeps the original order.

- **Typing searches every folder.** The list shows the matching maps of all folders at once, without folder rows,
  each with its folder in grey at the row's right (three *Lost Temple*s are told apart by it); emptying the box opens the selected map's folder. Return leaves the box, Escape empties it
  (a second Escape leaves it), Up and Down move the list's selection while typing.
- **What is searched:** the map's name, its path without `Maps\` and the extension (so the epicwar category and map
  folders count), author, suggested players, tileset, size (`128x128`) and description. Every word must be found
  ([how a search matches](#how-a-search-matches)). The reason stands before the folder: *author - epicwar\RPG*.
- **Order.** The Sort popup orders each group of matches. *By Players* is the list's original order (fewest slots
  first, then the name byte by byte); *Newest First* uses the file's time. The Players popup leaves out maps with
  fewer slots.

### The catalog

The map list was a full read of every map on each scan, and each scan ran on every return of the window's focus.
The catalog (`menu_map_catalog.c`) keeps what the list and the search need of each map in
`<home>/cache/maplist.txt`, one tab-separated line per map: file time, flags, players, size, tileset, path, name,
author, suggested players and description (tabs, line breaks and backslashes escaped). A scan lists the `Maps`
folders and reads only a map whose file time differs from its line, so a second scan, or the next start, reads
none (`map catalog: 812 maps, 0 read from their files`). A cache written by another version is ignored and
rebuilt. Maps inside an archive have no file time: they are read on every scan and not cached.

Limits: 8192 maps (`MAP_CATALOG_MAX`; a longer listing is logged and cut), a 1 MB file list per extension, and 1024
rows on screen (`UI_MAX_MAP_LIST_ITEMS`; refine the search to see the rest).

## Local maps folder and drag-and-drop

To add maps you already have on disk without hunting for the user data folder:

- **Maps Folder** sits below **Online Maps** on the single-player custom game screen and beside **Online Maps** above
  the map list on the LAN **Create Game** screen (desktop builds). Clicking it opens the writable user `Maps` folder in the system file manager
  (`%APPDATA%\warcraft-3\Maps` on Windows, `~/.local/share/warcraft-3/Maps` on Linux), following the subfolder currently
  open in the map list (creating `<home>/Maps/<subfolder>` if needed).
- **Auto-refresh on focus.** Returning to the game window (`SDL_WINDOWEVENT_FOCUS_GAINED`) while a local map list screen
  is open rescans disk via `menu_maps_refresh`, keeping the current folder and selection so newly pasted maps appear
  immediately without restarting or leaving the screen.
- **Drag-and-drop.** Dropping a `.w3m` or `.w3x` file onto the window while in the menus (`SDL_DROPFILE`) validates its
  `HM3W`/MPQ header, copies it atomically into `<home>/Maps` (skipping redundant copies of identical files, numbering
  collisions as `Name (2).w3x`, and reusing files already inside a mounted `Maps` directory), and selects it in the map
  list via `menu_map_imported`.

## Console

| Command | Does |
| --- | --- |
| `mapsite_search [-sort newest\|downloads\|rating] [-players N] [-near a+b] [-part a+b] [words]` | A new search; page 1 replaces the rows. `-near` and `-part` are the words to ask for when few or no maps have the typed ones |
| `mapsite_more` | The next page, added below |
| `mapsite_select <row>` | Reads the row's page and preview once the selection rests |
| `mapsite_get <row>` | Downloads the row's map, unless it is on disk |
| `mapsite_status` | Prints the search, the rows and where each is on disk |
| `open_maps_folder [subdir]` | Opens `<home>/Maps` (or `<home>/Maps/<subdir>`) in the system file manager |
| `import_map <path>` | Validates and copies an external `.w3m`/`.w3x` file into `<home>/Maps` and selects it |
| `menu_maps_search [words]` | Searches the local map list; no words lists folders again |
| `menu_maps_sort <0-2>` | The local list's sort: by players, by name, newest first |
| `menu_maps_players <0-11>` | The local list's players filter: any, then at least 2 ... 12 slots |

The screen runs these same commands; `menu_map_browser` opens the online browser, `menu_open_maps_folder` opens the
current map list's folder, and `menu_maps_refresh` rescans local maps.

## Code

| File | Does |
| --- | --- |
| [common/mapsite.c](https://github.com/saschb2b/open-work-work/blob/dev/common/mapsite.c) | Pages, addresses, hosts, folder and file names, the index, the content check; no network or UI |
| [client/cl_mapsite.c](https://github.com/saschb2b/open-work-work/blob/dev/client/cl_mapsite.c) | The commands, the request thread, pacing, the page cache, previews, downloads and duplicates |
| [client/cl_webp.c](https://github.com/saschb2b/open-work-work/blob/dev/client/cl_webp.c) | WebP previews through the system's libwebp, loaded at run time, for builds without FFmpeg |
| [client/cl_http.c](https://github.com/saschb2b/open-work-work/blob/dev/client/cl_http.c) | HTTPS GET shared with the [updater](updates.md); each request names its allowed hosts |
| [games/warcraft-3/menu/screens/map_browser.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/screens/map_browser.c) | The glue screen and the Online Maps button |
| [games/warcraft-3/menu/menu_map_catalog.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/menu_map_catalog.c) | The local map catalog: the scan, reading map headers, `cache/maplist.txt` |
| [games/warcraft-3/menu/map_search.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/map_search.c) | Matching a search against a map or game, typos, notes, marks and reasons, the order of the maps on disk |
| [games/warcraft-3/menu/map_words.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/map_words.c) | The corrected and the fewer words for the site |
| [games/warcraft-3/menu/menu_map_list.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/menu_map_list.c) | Rows and selection the screens with a map list share: past the notes, only changed rows |
| [games/warcraft-3/menu/screens/map_filter.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/screens/map_filter.c) | The search box and the Sort and Players popups, shared popup helpers |

## Testing

- `make test-mapsite`: search and map pages recorded from the site (`tests/resources/mapsite/`, trimmed, with
  signatures and tokens replaced), addresses with sort and players, the allowed hosts, sizes, folder and file names,
  the index, and duplicates by id and by content. No test reaches the network.
  `mapsite.browser_downloads_a_map_larger_than_128_mib` runs `client/cl_mapsite.c` itself, its commands and thread,
  against a feed folder in the test's temporary folder: the recorded pages, rewritten to state 130 MB and 3 GB, and
  a 130 MB map. It downloads the first into the user folder's `Maps\epicwar` and refuses the second.
  `mapsite.a_search_that_finds_little_asks_for_other_words` covers which requests follow a search, the rows each adds
  and the status line.
- `tools/oww.py test menu 'menu_map_browser_search*'`: the commands a misspelled search sends, the groups, notes, marks
  and reasons as drawn, a click on a note, More Maps in a scrolled list, and `MapWords_*`.
- **Offline end to end.** `OWW_MAPSITE_FEED=<folder>` answers from files instead of the site: `search-<page>.html` for
  the list without words, `search-<words>-<page>.html` for a search (`search-battle-tanks-1.html`: lower case, a `-`
  for anything that is no letter or digit), `map-<id>.html`, `map-<id>.webp` and the map files under the names the
  pages give. A search without a file says the site did not answer. A map copied from the feed
  reports its percent and stops at the size bound like a download from the site. With `OPENREALM_UI_TEST=1`
  and `OWW_UI_TEST=1`, `com_cmdfile` drives the screen: `menu_map_browser`, `click PlayerNameEditBox`, `type lost
  temple`, `click LoadButton`, `menu_mapsite_select 2`, `click JoinButton` (Download, then Use Map). `type <text>`
  types into the focused edit box. Give each run its own `XDG_DATA_HOME`.
- `tools/oww.py test mapsite 'mapsite.preview*'` decodes `tests/resources/mapsite/preview-16x8.webp` (made up, 72
  bytes) through libwebp in a build without FFmpeg and checks the TGA's size and colours, and that a broken one gives
  *No preview* and is not fetched again; `mapsite.description*` checks the text cleanup on a made-up page.
- `tools/oww.py test menu 'menu_map_browser_info*'`: the description's whole lines, its scroll range from the top,
  the wheel through `M_MouseEvent`, and the preview box's two notes.
- **Shots.** With the feed (`OWW_MAPSITE_FEED`) a `tools/oww.py shot menu --do` script reaches a map's page and
  preview: the screen's own commands go through `Cbuf_AddText` and so run after the rest of the script, so select
  with both `cmd menu_mapsite_select N` (the screen) and `cmd mapsite_select N` (the fetch, at once). `ed_wheel` does
  not scroll glue lists in a scripted run; the menu test covers the wheel.
- `make test-menu` (`tools/oww.py test menu 'menu_map_search*'`): matching and typos, reasons, marks and notes, the
  order of the groups and sorts, cache lines with escapes and malformed lines, the catalog reading each map once until its time changes or
  it comes back after deletion, and the LAN and custom game lists through their commands and search boxes.
- **Live.** The same commands without the feed reach the site; keep such runs to a few requests.

## Not covered yet

- Category filters: the site's form has them, but its server ignores them without JavaScript.
- A second site (wc3maps.com) and author search.
- Map names outside ASCII draw as boxes: Warcraft III's font lacks those letters.
- Steam Deck Game Mode with a controller only, and the Windows build's WinHTTP against the site, were not run.
- Protected maps whose MPQ header is found only past the first 1 KB, or behind a fake header smaller than 32 bytes,
  still fail. Maps with junk header fields, oversized tables, decoy entries or junk sizes, such as Castle Fight
  v1.14b, open: see [protected maps](fs-loading-architecture.md#protected-maps).
