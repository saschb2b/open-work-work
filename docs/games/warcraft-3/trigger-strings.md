# Map Trigger Strings in Authored Names

## Contract

`TRIGSTR_<id>` is a map-local reference, not a displayable unit name. The
authoritative text is the matching `STRING <id>` entry in the active map's
`war3map.wts`. `G_LevelString()` gives the text for a code through
`level.mapinfo`, `G_MapString()` through another map's list. Both read the code
as 1.29.2 does:

| Code | Text |
|---|---|
| `TRIGSTR_001`, `TRIGSTR_1` | number 1 |
| `TRIGSTR_001 x`, `TRIGSTR_001TRIGSTR_002` | number 1; what follows the digits is dropped |
| `TRIGSTR_bad`, `TRIGSTR_` | number 0 |
| `TRIGSTR_99999`, which the map does not have | empty |
| `TRIGSTR_-1`, `trigstr_001`, `x TRIGSTR_001` | no code, the text as it stands |

## Script Functions That Take a Code

A script gets the text for a code from 44 natives of 1.29.2. Each asks for the
number (`0x708dc0`) and the text (`0x708d70`) itself or through `0x4afe80`:

- **Text to work with:** `GetLocalizedString`, `StringLength`, `StringCase`
- **Messages:** `DisplayTextToPlayer`, `DisplayTimedTextToPlayer`,
  `DisplayTimedTextFromPlayer`, `SetCinematicScene`, `SetTextTagText`,
  `TimerDialogSetTitle`, `SetIntroShotText`
- **Boards:** `LeaderboardSetLabel`, `LeaderboardAddItem`,
  `LeaderboardSetItemLabel`, `MultiboardSetTitleText`,
  `MultiboardSetItem(s)Value`, `MultiboardSetItem(s)Icon`
- **Dialogs and quests:** `DialogSetMessage`, `DialogAddButton`,
  `DialogAddQuitButton`, `QuestSetTitle`, `QuestSetDescription`,
  `QuestItemSetDescription`, `DefeatConditionSetDescription`
- **Names:** `SetPlayerName`, `BlzSetUnitName`, `BlzSetHeroProperName`,
  `SetMapName`, `SetMapDescription`, `SetAltMinimapIcon`
- **Abilities:** the six `BlzSetAbility...Tooltip` and the two
  `BlzSetAbility...Icon`
- **Chat and saves:** `TriggerRegisterPlayerChatEvent`, `SaveGameExists`,
  `CopySaveGame`, `RenameSaveDirectory`, `RemoveSaveDirectory`

Here they read the argument with `api_checkmaptext` (`api/api_map_text.h`) or
hand it to `G_LevelString`. Every other native gets the code as the script wrote
it, so `SubString("TRIGSTR_001", 0, 7)` is `TRIGSTR`, and `StringHash`,
`StoreString` and `SaveStr` keep the code.

World Editor writes `StringIdentity("TRIGSTR_1854")` where a text is joined with
something else, and Blizzard.j's `StringIdentity` is `GetLocalizedString`. While
that function knew only the game's own texts, the joined text kept the code and
nobody could translate it any more: Bomber Command's board and Blizzard TD's
welcome text were full of codes, as were four more stock scenario maps
([#3472](https://github.com/saschb2b/open-work-work/issues/3472)). A name given by
`SetPlayerName` had the same fault, so a line such as `GetPlayerName(p) + " wins"`
began with the code.

Measured with `tools/parity/probes/map-text-codes.j` on Lost Temple's own eight
texts, 2026-12-26. Tests: `wc3_map_text_codes.*`.

## Data Flow

Map archive data flows through these owners:

```text
war3map.wts
  -> CM_ReadMapInfo / MAPINFO.strings
  -> G_MapString / G_LevelString
  -> WC3 unit, player, HUD, JASS, and entity snapshot consumers
```

Unit object overrides are a separate step. `war3map.w3u` can replace a
profile's `UnitProfile.Name` with a `TRIGSTR_` token while the profile row still
correctly retains that authored token. Consumers must call `G_UnitName()` (or
`G_LevelString()` for non-unit fields) at the presentation boundary.

The entity snapshot path is especially important: `G_CustomizeEntity()` packs
the resolved name into `CS_GENERAL`. The client receives that packed string,
but does not receive the server's `MAPINFO.strings`, so publishing the raw
token leaves `TRIGSTR_*` visible in the client UI.

## Human06 Evidence

In the configured Warcraft III campaign archive, `Maps/Campaign/Human06.w3m`
contains these authored references:

| Token | Map source | `war3map.wts` text |
|---|---|---|
| `TRIGSTR_028` | `war3map.w3u` unit name | `Plagued Male Villager` |
| `TRIGSTR_029` | `war3map.w3u` unit name | `Plagued Female Villager` |
| `TRIGSTR_241` | `war3map.w3i` player name | `Undead Elite Guard` |
| `TRIGSTR_242` | `war3map.w3i` player/force name | `Alliance Forces` |

These values are map-local. Do not add them to a global string table or replace
them with hardcoded names.

## Known Pitfalls

- A profile lookup returning `TRIGSTR_028` is correct raw data; resolving it
  while building display state is the required behavior.
- The renderer cannot resolve these tokens after the server has packed a raw
  value into `CS_GENERAL`; resolution must happen in the WC3 game module.
- Do not use installed retail archives in tests. The in-engine regression uses
  an in-memory profile row, map unit override, and WTS entry.
- A localized map's string file may begin with UTF-8's byte order mark encoded
  once more through a Windows code page: `C3 AF C2 BB C2 BF` in 80 maps of the
  German game, `C4 8F C2 BB C5 BC` in Polish ones. The first `STRING` line stands
  right behind it. In 39 of the 80 that is the map's own name, and 1.29.2 reads
  it: its map list says "Der Gletscher taut" for `(2)GlacialThaw.w3x`.
  `MapStrings_Text` (`common/mapinfo.h`) steps over the mark for both readers,
  the menu's `UI_ParseTrigStrings` and the game's `CM_ParseStrings`; tests
  `menu_fdf.map_strings_survive_mangled_bom` and `wc3_trigstr_lines.*`.

## Verification

The `wc3_slk.map_unit_name_resolves_wts_override` test verifies both the raw
profile value and the resolved `G_UnitName()` value, then drives
`globals.CustomizeEntity` and checks the packed configstring entry:

```sh
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_slk.map_unit_name_resolves_wts_override'
make test-wc3-engine WC3_PATTERN='wc3_slk.*'
```

Run the WC3 engine suite in both ROC and TFT modes through the normal
`make test-wc3-engine` target.

See also [WC3 trigger-string syntax](file-docs/readme.md#trigstr_-strings),
[loading and asset resolution](loading-and-assets.md), and
[server-authored UI payloads](../../architecture/ui-payloads.md).
