# The map browser

Finding custom maps and copying them into the right folder by hand is slow, and every player in a LAN group needs
the same file. The map browser searches [epicwar.com](https://www.epicwar.com/) from inside the game, downloads a
map with one click into a fixed folder, and selects it in the screen the player came from.

## What the player sees

**Online Maps** sits above the map list of the LAN **Create Game** screen and below **Game Settings** in the
single-player custom game. It opens a screen laid out like Warcraft III's own LAN game list
(`LocalMultiplayerJoin.fdf`, cloned so the LAN screen keeps its frames):

- **Map Name**: words of the map's name. **Search** (or Return in the box) asks the site. The screen opens with the
  site's newest maps.
- **Sort** and **Players** popups beside **Maps:** (the options screen's popup art): *Newest First*, *Most
  Downloaded* or *Best Rated*; *Any Players* or at least 2, 4, 6, 8, 10 or 12 player slots. A change searches again.
- **Maps:** 20 maps a page; **More Maps** adds the next page below (up to 200 rows). A map already on disk is
  green.
- **The info pane**: name, player slots, the site's preview picture, suggested players, map size, tileset; below it
  author, game version, file size, downloads, **On Disk** (green *Yes*, *No*, or *No (the site has a newer
  version)*), and the description.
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
    Footmen Frenzy Forever/                   the map's name without its trailing version
      FootmenFrenzyForever-v7.18.w3x          the site's file name
      FootmenFrenzyForever-v7.14.w3x          another version of the same map
    Lost Temple LV/
      4LostTemple_LV.w3x
      4LostTemple_LV (352913).w3x             a different file with the same name gets the site's id
cache/mapsite/<id>.tga                        preview pictures, decoded once
```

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

## How the site is reached

**epicwar.com** serves plain pages to any client. Its `robots.txt` allows search and map pages and disallows `/api/`,
`/maps/*/download/` and `/maps/*/versions/` to crawlers. It has no terms of use page. The browser is a person's
client, not a crawler; the owner decided on 2026-12-02 to use the site this way:

- Every request is one the player asked for: opening the browser, a search, **More Maps**, a selection that rested
  for 0.4 s (its page and its preview), a download. Nothing is fetched ahead, in bulk or in the background.
- At least one second between two requests, one at a time.
- The User-Agent names the project: `OpenWorkWork/<version> (+https://github.com/saschb2b/open-work-work)`.
- Search and map pages are kept for 10 minutes; previews are kept on disk.
- Only `www.epicwar.com` and its storage `fr-par-1.linodeobjects.com` may be reached, over HTTPS, on every redirect
  (`MS_UrlAllowed`).
- A download uses the link with the one-time token that the map's page hands out, as a browser does; a link older
  than five minutes is read again from the page first.

The site's previews are WebP pictures (named `.jpg`); FFmpeg's decoder, which the game already uses for movies,
turns them into a TGA. A build without `FFMPEG=1` shows no site previews; a map on disk still shows its own.

**wc3maps.com** has a JSON API, but Cloudflare answers every request that is not a browser's with a challenge,
`robots.txt` included. The browser does not try to get past that. `MS_HOST` and the parser are the places a second
site would plug in, once its operator allows a client like this one.

**Hive Workshop** disallows `/resources/*/download` in its `robots.txt` and is not used.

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
| `mapsite_search [-sort newest\|downloads\|rating] [-players N] [words]` | A new search; page 1 replaces the rows |
| `mapsite_more` | The next page, added below |
| `mapsite_select <row>` | Reads the row's page and preview once the selection rests |
| `mapsite_get <row>` | Downloads the row's map, unless it is on disk |
| `mapsite_status` | Prints the search, the rows and where each is on disk |
| `open_maps_folder [subdir]` | Opens `<home>/Maps` (or `<home>/Maps/<subdir>`) in the system file manager |
| `import_map <path>` | Validates and copies an external `.w3m`/`.w3x` file into `<home>/Maps` and selects it |

The screen runs these same commands; `menu_map_browser` opens the online browser, `menu_open_maps_folder` opens the
current map list's folder, and `menu_maps_refresh` rescans local maps.

## Code

| File | Does |
| --- | --- |
| [common/mapsite.c](https://github.com/saschb2b/open-work-work/blob/dev/common/mapsite.c) | Pages, addresses, hosts, folder and file names, the index, the content check; no network or UI |
| [client/cl_mapsite.c](https://github.com/saschb2b/open-work-work/blob/dev/client/cl_mapsite.c) | The commands, the request thread, pacing, the page cache, previews, downloads and duplicates |
| [client/cl_http.c](https://github.com/saschb2b/open-work-work/blob/dev/client/cl_http.c) | HTTPS GET shared with the [updater](updates.md); each request names its allowed hosts |
| [games/warcraft-3/menu/screens/map_browser.c](https://github.com/saschb2b/open-work-work/blob/dev/games/warcraft-3/menu/screens/map_browser.c) | The glue screen and the Online Maps button |

## Testing

- `make test-mapsite`: search and map pages recorded from the site (`tests/resources/mapsite/`, trimmed, with
  signatures and tokens replaced), addresses with sort and players, the allowed hosts, sizes, folder and file names,
  the index, and duplicates by id and by content. No test reaches the network.
  `mapsite.browser_downloads_a_map_larger_than_128_mib` runs `client/cl_mapsite.c` itself, its commands and thread,
  against a feed folder in the test's temporary folder: the recorded pages, rewritten to state 130 MB and 3 GB, and
  a 130 MB map. It downloads the first into the user folder's `Maps\epicwar` and refuses the second.
- **Offline end to end.** `OWW_MAPSITE_FEED=<folder>` answers from files instead of the site: `search-<page>.html`,
  `map-<id>.html`, `map-<id>.webp` and the map files under the names the pages give. A map copied from the feed
  reports its percent and stops at the size bound like a download from the site. With `OPENREALM_UI_TEST=1`
  and `OWW_UI_TEST=1`, `com_cmdfile` drives the screen: `menu_map_browser`, `click PlayerNameEditBox`, `type lost
  temple`, `click LoadButton`, `menu_mapsite_select 2`, `click JoinButton` (Download, then Use Map). `type <text>`
  types into the focused edit box. Give each run its own `XDG_DATA_HOME`.
- **Live.** The same commands without the feed reach the site; keep such runs to a few requests.

## Not covered yet

- Category filters: the site's form has them, but its server ignores them without JavaScript.
- A second site (wc3maps.com) and author search.
- Map names outside ASCII draw as boxes: Warcraft III's font lacks those letters.
- Steam Deck Game Mode with a controller only, and the Windows build's WinHTTP against the site, were not run.
- Protected maps whose MPQ header is found only past the first 1 KB, or behind a fake header smaller than 32 bytes,
  still fail. Maps with junk header fields, oversized tables, decoy entries or junk sizes, such as Castle Fight
  v1.14b, open: see [protected maps](fs-loading-architecture.md#protected-maps).
