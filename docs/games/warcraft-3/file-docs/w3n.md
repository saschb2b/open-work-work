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
| int | ambient | `0` none, `-1` the imported sound, above 0 a preset (Tutorial, Human, Orc, Undead, Night Elf, Expansion Night Elf, Expansion Human, Expansion Undead in `WorldEditStrings.txt` order) |
| string | sound | Imported ambient sound, or empty |
| int | fog | `0` no terrain fog, else the fog style |
| float × 2 | fogz | Fog start and end height |
| float | density | Fog density |
| byte × 4 | fogcolor | Red, green, blue, alpha |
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
| Object data | `CM_ReadObjectDataWithSkin` (`common/world.c`) | `war3campaign.w3u` (and `.w3t` ... `.w3q`) first, the map's `war3map.*` over it, the map's skin file over both; `TRIGSTR_` texts of the campaign's files resolve against `war3campaign.wts` |
| Buttons a script showed or hid | `games/warcraft-3/game/g_custom_campaign.c`, file format in `games/warcraft-3/common/w3_campaign.c` | `campaign-<file>.txt` in the user folder (`campaign-Duo.w3n.txt`), one `<button> <0/1>` line per button a script changed under the header `OWW custom campaign buttons 1`; a button nobody changed shows as `war3campaign.w3f`'s `visible` flag says. Read and written on every native call, so the next map and the next start see it |
| The next level | `G_CustomCampaignLevel`, from `G_RequestChangeLevel` | A bare name (`ChangeLevel("Two.w3m", ...)`) is looked up in the current map's campaign first, so the campaign stays mounted |
| Reading `war3campaign.w3f` | `W3N_DecodeInfo` / `W3N_EncodeInfo` (`games/warcraft-3/common/w3_campaign.c`) | The map-file codec grammar of the table above; writing back gives the same bytes |
| The Custom Campaign screen | `games/warcraft-3/menu/screens/custom_campaign.c` on `UI\FrameDef\Glue\CustomCampaignMenu.fdf`, opened by Single Player's Custom Campaign button (bound by name: `single_player_menu.h` predates it) | The `.w3n` files of every `Campaigns` folder (`FS_GetFileList`) in a MapListBox cloned into the empty `FileListFrame`; the pane shows the selected campaign's name, author, difficulty, mission count and description, `TRIGSTR_` resolved through its `war3campaign.wts`; OK opens its missions, Cancel goes back |
| Its missions | `SinglePlayerMenu_ShowCustomCampaign` (`menu/screens/single_player.c`) | The campaign screen's mission list with one mission per `war3campaign.w3f` button, shown as the button file or else the w3f says; a mission starts `map "Campaigns\X.w3n\<path>"`; Back returns to the list of campaigns |
| The end of a mission | `G_CampaignMenuTarget` and `G_RequestQuitGame` (`game/g_main.c`) | Victory, defeat and Quit Mission go to `menu_single_player_custom_campaign_missions`, which reopens the campaign of the `map` cvar with what the map unlocked |
| Game caches | `G_GameCachePath` (`game/g_gamecache.c`) | In the user folder, as a retail campaign's: `campaign-<file>-gamecache-<cache>.orcgc` (`W3N_UserFile`), so they last from one mission to the next started from the campaign screen and stay apart from the retail campaigns' `Campaigns.w3v` and every other custom campaign's |

Outside a campaign the two natives do nothing and `GetCustomCampaignButtonVisible` answers `false`: what 1.29.2 does
there is not measured, nor where 1.29.2 keeps a custom campaign's game caches. Not yet done (#659): the campaign
screen's scene, minimap, ambient sound and fog from `war3campaign.w3f` (it shows the first retail campaign's scene,
logged), and the difficulty pop-up of a campaign with variable difficulty (hidden).

Tests: `games/warcraft-3/game/tests/t_w3n_info.c` (the codec), `t_campaign_objects.c` (the object-data layers) and
`games/warcraft-3/tests/test_custom_campaign.c`, which plays the generated `Campaigns/Duo.w3n`
(`tools/wc3fixturegen.py`, kind `campaign`) through `SV_Map`: its first map with the campaign's Footman, the button
its script shows kept for the second map, which `ChangeLevel("Two.w3m")` starts from inside the campaign
(`make test-wc3-map-launch`). The menu side is `games/warcraft-3/tests/test_menu_custom_campaign.c` (the list, the pane, the
missions before and after a script shows a button, Back and the return route, `make test-menu`); the game side's
return route and caches are `t_custom_campaign_return.c` and `t_custom_campaign_cache.c`.
