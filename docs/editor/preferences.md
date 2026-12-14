# Preferences

Part of the [map editor](../editor.md), milestone [M5: the map script](script.md), next to
[Test Map options](test-map-options.md).

File > Preferences... (`WESTRING_MENU_EDITPREFS`) and the Command Palette's Preferences (`file.prefs`) open the
dialog. World Editor 1.29.2 has seven tabs (`WESTRING_PREFTAB_*`: General, Visual, Text Colors, Test Map, Video,
Sound, Debug); the editor builds the one that shapes a test run, Test Map, as `[Prefs_TestMap]` in
`UI\WorldEditLayout.txt` has it (issue #549).

## Layout

A page list on the left, the chosen page on the right, an OK that closes the dialog, and Escape that closes it too.
Decided with the game-design skill, since World Editor's fixed tab dialog is the part the owner's platform decision
replaces:

- **A sidebar, not tabs, listing only built pages.** A page in the list always does something; an empty tab would be
  an "I didn't know I couldn't" usability fault (`references/interface/menus-and-screens.md`, chunk by frequency and
  depth). A new page adds a row to the list.
- **A change applies as it is made, no OK/Cancel question.** The page's own Reset (`WESTRING_PREFTAB_TESTMAP_RESET`,
  as World Editor has one per page) is the way back: an undo beats a confirm
  (`references/interface/guidance-and-feedback.md`, error prevention).
- **They last as archived cvars**, as World Editor keeps them in the registry: `ed_test_difficulty` (0 to 2, default
  1), `ed_test_fixedseed` (default 1), `ed_test_profile` and `ed_test_copyfile` (default empty), in `config.cfg`.

## The Test Map page

| Preference | Strings | What the test game gets |
|---|---|---|
| Difficulty Level | `WESTRING_PREFS_TESTMAPDIFFICULTY`; `WESTRING_GAMEDIFFICULTY_EASY`, `_NORMAL`, `_HARD` | `+set wc3_test_difficulty 0..2`, always: `G_StartDifficulty` (g_custom_campaign.c) returns it ahead of the campaign cvars, so `GetGameDifficulty` answers it |
| Player Profile | `WESTRING_PREFS_TESTMAPPROFILE` | `+set wc3_test_profile <name>` when one is named: the local user's name in `G_InitMapPlayer` (g_spawn.c) instead of the `name` cvar; the field refuses `"` and `;` |
| Use Fixed Random Seed | `WESTRING_PREFS_TESTMAPFIXEDSEED` | on (default): nothing, the game's direct-launch seed `'war3'` and `WC3_MAP_LOCK_RANDOM_SEED`, as 1.29.2's `-loadfile` measured; off: `+set wc3_test_fixedseed 0`, a seed drawn from the clock-seeded stream and logged (`G_GameOptionsInitMap`) |
| Copied Map File | `WESTRING_PREFS_TESTMAPCOPYFILE` | the test copy's name, `Maps\Test\<name><the map's extension>`; empty: the map's own name. The field refuses `\ / : * ? " < > \|` and `;` |

World Editor's own default for the fixed seed is not measured; the editor keeps the game's measured direct-launch
behaviour as the default. The cvar names are in `games/warcraft-3/common/w3_testmap.h` with the other test switches.

## Code and tests

| File | What |
|---|---|
| `games/warcraft-3/editor/ed_prefs.c` | the dialog, the archived cvars, the arguments and the copy's name |
| `games/warcraft-3/game/g_custom_campaign.c`, `g_game_options.c`, `core/g_spawn.c` | the game's side of the three switches |
| `games/warcraft-3/tests/test_editor_prefs.c` | File > Preferences..., a choice of each, the arguments, the cvars, Reset, Escape |
| `games/warcraft-3/game/tests/t_test_map_prefs.c` | the difficulty, a seed that is not fixed, the profile's name |
