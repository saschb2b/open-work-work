# W3N custom campaign archive

A custom campaign is one `.w3n` file in a `Campaigns\` folder: an MPQ archive (the same container as a map, header
and all, see [W3M / W3X](w3x-w3m.md)) that holds the campaign's maps and what they share. World Editor's Campaign
Editor writes it. The reader is `games/warcraft-3/common/w3_campaign.c` (`W3N_DecodeInfo`, `W3N_EncodeInfo`), tested
by `games/warcraft-3/game/tests/t_w3n_info.c`.

## Files in the archive

| File | What it holds |
|---|---|
| `war3campaign.w3f` | The campaign screen: name, author, difficulty, buttons and the maps they start (below) |
| `war3campaign.wts` | Trigger strings of the campaign: `TRIGSTR_` texts of `war3campaign.w3f` and of its object data ([wts](readme.md#trigstr_-strings)) |
| `war3campaign.w3u`, `.w3t`, `.w3a`, `.w3b`, `.w3d`, `.w3h`, `.w3q` | Object data every map of the campaign plays with, in the map files' format (`war3map.w3u` and so on) |
| Imported files | Models, textures and sounds from the Campaign Editor's Imports pane, at the paths it gave them |
| `*.w3m`, `*.w3x` | The maps, each a whole map archive stored as one file of the campaign |
| `(listfile)`, `(attributes)` | MPQ bookkeeping |

## war3campaign.w3f, version 1

Little-endian; `string` is NUL-terminated. The field order is wc3libs' reader
(`net/moonlightflower/wc3libs/bin/app/W3F.java`), which knows version 1 only; the field names in the Campaign
Editor's strings (`WESTRING_CE_*`, `WESTRING_CAMPAIGNBUTTON_DLG_*`) match it. No `.w3n` saved by 1.29.2's World Editor
has been compared byte for byte yet.

| Type | Field | Meaning |
|---|---|---|
| int | version | 1 |
| int | saves | Times the campaign was saved |
| int | editor | Editor version that saved it |
| string | name | Campaign name |
| string | difficulty | Difficulty text shown on the custom campaign screen |
| string | author | Author |
| string | description | Description |
| int | flags | Bit 0: variable difficulty (the player picks it); bit 1: holds expansion maps (`.w3x`) |
| int | background | Campaign screen background preset, `-1` for none or the custom path |
| string | bgpath | Custom background, or empty |
| string | minimap | Picture on the custom campaign screen, or empty |
| int | ambient | `-1` the imported sound, otherwise the zero-based `[AmbientSounds]` row of `UI\WorldEditData.txt` (`00` Tutorial through `07` Expansion Undead, [measured in 1.29.2](../campaign-ambient.md#custom-campaigns-in-1292)) |
| string | sound | Imported ambient sound, or empty |
| int | fog | Fog style of the campaign screen's scene: `0` and `3` linear, `1` and `2` exponential ([measured](#the-w3fs-fog-in-1292)); no value turns it off |
| float × 2 | fogz | Fog start and end distance |
| float | density | Fog density |
| byte × 4 | fogcolor | Blue, green, red, alpha ([measured](#the-w3fs-fog-in-1292)) |
| int | race | Cursor and interface race: 0 Human, 1 Orc, 2 Undead, 3 Night Elf |
| int | buttons | Number of campaign screen buttons, then that many button records |
| int | maps | Number of entries of the Map Files list, then that many map records |

Button record (World Editor: Campaign Screen Buttons):

| Type | Field | Meaning |
|---|---|---|
| int | visible | `1`: the button shows the first time the campaign is loaded (`WESTRING_CAMPAIGNBUTTON_DLG_INITVIS`) |
| string | chapter | Chapter text |
| string | title | Mission title |
| string | path | The map the button starts, a file of the campaign archive |

Map record (World Editor: Map Files):

| Type | Field | Meaning |
|---|---|---|
| string | unknown | Written empty |
| string | path | A map the campaign holds |

## How the game uses it

`Warcraft III.exe` 1.29.2 names `war3campaign` with the extensions `.w3u`, `.w3t`, `.w3a`, `.w3b`, `.w3d`, `.w3h`,
`.w3q` and `.wts`, and keeps a profile file `%s/Campaigns.w3p` beside `Campaigns.w3v` (`strings` on the executable).

- A script shows or hides a button with `SetCustomCampaignButtonVisible(button, visible)` (0-based; Blizzard.j's
  `ShowCustomCampaignButton(show, button)` counts from 1) and reads it with `GetCustomCampaignButtonVisible`. That is
  how a mission unlocks the next one; the buttons' `visible` flags only give the state of a campaign never played.
- The retail screens are `UI\FrameDef\Glue\CustomCampaignMenu.fdf` (the list of `.w3n` files with the campaign's
  name, author, difficulty, mission count, description and minimap picture, and a difficulty pop-up when the
  campaign allows it) and the campaign screen built from the buttons.

## How Open Work Work plays it

A campaign's map is started by its nested path, `Campaigns\Duo.w3n\One.w3m`, which the filesystem opens as the
inner archive of the loose `.w3n` (`.w3n` is an archive extension beside `.mpq`, `.w3m` and `.w3x` in
`common/common.c` and `common/mpq.c`).

| What | Where | How |
|---|---|---|
| The campaign's files while one of its maps plays | `FS_SetMapContainer` (`common/common.c`), called by `SV_Map`; `SESSION_MENU` closes it | The `.w3n` is searched after the map's own archive and before the data archives, so `war3campaign.*` and the campaign's imports are found ([FS loading](../../../fs-loading-architecture.md)) |
| Object data | `CM_ReadObjectDataWithSkin` (`games/warcraft-3/common/world_objects.inc`) | `war3campaign.w3u` (and `.w3t` ... `.w3q`) first, the map's `war3map.*` over it, the map's skin file over both; `TRIGSTR_` texts of the campaign's files resolve against `war3campaign.wts` |
| Buttons a script showed or hid | `games/warcraft-3/game/g_custom_campaign.c`, file format in `games/warcraft-3/common/w3_campaign.c` | `campaign-<file>.txt` in the user folder (`campaign-Duo.w3n.txt`), one `<button> <0/1>` line per button a script changed under the header `OWW custom campaign buttons 1`; a button nobody changed shows as `war3campaign.w3f`'s `visible` flag says. Read and written on every native call, so the next map and the next start see it |
| The next level | `G_CustomCampaignLevel`, from `G_RequestChangeLevel` | A bare name (`ChangeLevel("Two.w3m", ...)`) is looked up in the current map's campaign first, so the campaign stays mounted |
| Reading `war3campaign.w3f` | `W3N_DecodeInfo` / `W3N_EncodeInfo` (`games/warcraft-3/common/w3_campaign.c`) | The map-file codec grammar of the table above; writing back gives the same bytes |
| The Custom Campaign screen | `games/warcraft-3/menu/screens/custom_campaign.c` on `UI\FrameDef\Glue\CustomCampaignMenu.fdf`, opened by Single Player's Custom Campaign button (bound by name: `single_player_menu.h` predates it) | The `.w3n` files of every `Campaigns` folder (`FS_GetFileList`) in a MapListBox cloned into the empty `FileListFrame`, each under its HM3W header's name (`mi.MapHeaderName`, `FS_MapHeaderName` in `common/common.c`) with `icon-file.blp`, sorted by that name; a `.w3n` without the header is left out, logged. The pane shows the selected campaign's name with `Icon-Map-Authenticated.blp` beside it, its picture (`Minimap-Unknown.blp` without one), author, difficulty ("Variable", `VARIABLE`, for a campaign with variable difficulty), mission count and description, `TRIGSTR_` resolved through its `war3campaign.wts`. Only a campaign with variable difficulty shows the difficulty pop-up, the screen's own (`menu_custom_campaign_difficulty`), at Normal whenever the screen opens; OK opens its missions at that pick, or at Normal for a fixed campaign (`wc3_custom_campaign_difficulty`, [difficulty](../game-difficulty.md#custom-campaigns-in-1292)), Cancel goes back |
| Its missions | `SinglePlayerMenu_ShowCustomCampaign` (`menu/screens/single_player.c`) | The campaign screen's mission list with one mission per `war3campaign.w3f` button, shown as the button file or else the w3f says, before the scene `CustomCampaign_Scene` (`custom_campaign.c`) reads: the model World Editor's `[CampaignScreens]` row of the w3f's background names in `UI\WorldEditData.txt`, or `bgpath` at -1; a mission starts `map "Campaigns\X.w3n\<path>"`; Back returns to the list of campaigns |
| The end of a mission | `G_CampaignMenuTarget` and `G_RequestQuitGame` (`game/core/g_main.c`) | Victory, defeat and Quit Mission go to `menu_single_player_custom_campaign_missions`, which reopens the campaign of the `map` cvar with what the map unlocked |
| Game caches | `G_GameCachePath` (`game/script/g_gamecache.c`) | In the user folder, as a retail campaign's: `campaign-<file>-gamecache-<cache>.orcgc` (`W3N_UserFile`), so they last from one mission to the next started from the campaign screen and stay apart from the retail campaigns' `Campaigns.w3v` and every other custom campaign's |

Outside a campaign the two natives do nothing and `GetCustomCampaignButtonVisible` answers `false`: what 1.29.2 does
there is not measured, nor where 1.29.2 keeps a custom campaign's game caches.

### The Custom Campaigns screen in 1.29.2

Measured with `tools/oww.py retail` at 800x600 (2026-12-13) on two probe campaigns in the user's `Campaigns` folder:
`ProbeH.w3n` (header name and w3f name "Probe Campaign", variable difficulty, background 2, minimap
`UI\Widgets\Glues\Minimap-CustomCampaign-Orc`) and `Zeta.w3n` (header "Header Alpha", w3f name "Info Alpha", fixed
difficulty "Fixed Text", background 1, no minimap), each a one-map archive behind a 512-byte HM3W header.

| What | 1.29.2 |
|---|---|
| A `.w3n` without the HM3W header | Not listed (the list stayed empty with only such a file) |
| List rows | The header's name, not the w3f's or the file's, with `icon-file.blp`; sorted by that name ("Header Alpha" before "Probe Campaign", though `Zeta.w3n` was the newer file and sorts after `ProbeH.w3n`); the first row selected |
| Name in the pane | The w3f's name, centred with the AuthIcon as one row 0.0075 below the pane's top; the icon is `Icon-Map-Authenticated.blp` (the plain scroll), not the FDF's `bnet-blizzard.blp` |
| Picture | The w3f's minimap path, written without `.blp`; `Minimap-Unknown.blp` (a "?") without one |
| Difficulty | "Variable" for a campaign with variable difficulty (w3f flag bit 0), else the w3f's difficulty text |
| Difficulty pop-up | Shown, at Normal, with Easy, Normal and Hard, only for a campaign with variable difficulty; hidden for a fixed one. Its own setting, apart from the Campaign screen's; the missions play at it, a fixed campaign's at Normal (#859) |
| Play Campaign | The campaign screen on the scene of World Editor's `[CampaignScreens]` row the w3f's background names (1 the Human campaign's, 2 the Orc campaign's), the w3f's name at the bottom, the buttons' chapter and title |

Tests: `games/warcraft-3/game/tests/t_w3n_info.c` (the codec), `t_campaign_objects.c` (the object-data layers) and
`games/warcraft-3/tests/test_custom_campaign.c`, which plays the generated `Campaigns/Duo.w3n`
(`tools/wc3fixturegen.py`, kind `campaign`) through `SV_Map`: its first map with the campaign's Footman, the button
its script shows kept for the second map, which `ChangeLevel("Two.w3m")` starts from inside the campaign
(`make test-wc3-map-launch`). The menu side is `games/warcraft-3/tests/test_menu_custom_campaign.c` (the list, the pane, the
missions before and after a script shows a button, Back and the return route, `make test-menu`) and
`test_menu_custom_campaign_screen.c` (the measured screen above, its difficulty, the scene and `FS_MapHeaderName`),
`test_menu_custom_campaign_fog.c` (the scene's fog);
the game side's return route, caches and start difficulty are `t_custom_campaign_return.c`,
`t_custom_campaign_cache.c` and `t_custom_campaign_difficulty.c`.

### The w3f's fog in 1.29.2

Measured with `tools/oww.py retail` (2026-12-13): campaigns on the Human scene (background 1) whose w3f differs only
in its fog, each opened with Play Campaign (#857).

| w3f fog | Scene |
|---|---|
| Style 0, 1, 2 or 3, start 0, end 1000, bytes 255,0,0,255 | Everything past the arch fully blue: the colour bytes are blue, green, red, alpha (0,255,0,255 gives green, not the magenta A,R,G,B would) |
| Style 0, end 6000, density 0.5 or 0.05 | The town tinted more with distance, the same at either density: linear from start to end |
| Style 3, end 6000 | As style 0 |
| Style 1 or 2, end 6000, density 0.5 or 0.05 | The town fully fogged: exponential, saturated at either density |

No style value turns the fog off; a w3f with an end at its start fogs nothing. Open Work Work gives the scene the w3f's
fog in `SinglePlayerMenu_ShowCustomCampaign` (`menu/screens/single_player.c`), styles 1 and 2 as exp(-density x depth)
and exp(-(density x depth)^2), the curves `SetTerrainFogEx` measured in game
([environmental fog](../environmental-fog.md#exponential-styles-in-1292)): at the table's densities 0.05 and 0.5,
anything 100 or more away is fogged to within 1 %, the saturation the table shows. Not measured: the alpha byte.

