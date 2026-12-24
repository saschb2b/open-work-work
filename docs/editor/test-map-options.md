# Test Map options and the Play tab

Part of the [map editor](../editor.md), milestone [M5: the map script](script.md), whose page has test-play.

Test Map (Ctrl+F9, the green button at the toolbar's centre) saves a copy of the map as `Maps\Test\<name>` in the
user's folder and starts the game on it as a process of its own. The arrow beside the button opens its options; the
Play tab of the bottom dock shows what the test game writes while it runs, as Unreal's Output Log follows Play in
Editor (issue #549).

## The options

World Editor 1.29.2 has two places that shape a test run. File > Preferences > Test Map (`[Prefs_TestMap]` in
`UI\WorldEditLayout.txt`) holds the difficulty, the player profile, a fixed random seed and the copied file's name.
The AI Editor's Test Configuration (`WESTRING_AITAB_TESTCONFIG`, `[AIPaneTestConfig]`) sets up a whole test game:
a Players table (Slot, Control, Race, Team, Color, Handicap, AI, AI Difficulty), Game Speed, and the Game Options
Disable Fog of War and Disable Victory/Defeat Conditions. The editor's pop-over is the second one's, for the map that
is open, with its strings:

| Option | Strings | What the game does |
|---|---|---|
| A slot's Control: User, Computer, None | `WESTRING_AIE_TC_PLAYERS`, `_TC_P_SLOT`, `_TC_P_CONTROL`, `WESTRING_AIE_CONTROL_*` | the user plays that slot, a computer (Normal) plays it, or it stays empty |
| A slot's Race | `_TC_P_RACE`, `WESTRING_AIE_RACE_RANDOM`, `WESTRING_RACE_*` | the race, Random drawn at the start |
| A slot's Team | `_TC_P_TEAM`, `WESTRING_AIE_TEAM` ("Team %d") | the team, its teammates allied, as a lobby's teams |
| A slot's Color | `_TC_P_COLOR`, `WESTRING_UNITCOLOR_00` to `_23` | the player colour |
| A slot's Handicap: 50% to 100% | `_TC_P_HANDICAP` | its units' hit points, `GetPlayerHandicap` |
| A slot's AI Difficulty: Easy, Normal, Hard, Insane, Master | `_TC_P_AIDIFF`, `WESTRING_AIE_AIDIFF_EASY`, `_NORMAL` and, for Insane, `_HARD`; Hard and Master are ours, Hard with `WESTRING_GAMEDIFFICULTY_HARD` | `GetAIDifficulty`, a computer's only; [our own computer](../games/warcraft-3/master-computer.md) plays Hard and Master |
| Game Speed: Slow, Normal, Fast | `WESTRING_AIE_TC_GAMESPEED`, `WESTRING_GAMESPEED_SLOW`, `_NORMAL`, `_FAST` | `sv_game_speed` 0 to 2 (`g_game_speed.c`) |
| Disable Fog of War | `WESTRING_AIE_TC_SHOWMAP` | the user's `iseedeadpeople`, after `main()` |
| Disable Victory/Defeat Conditions | `WESTRING_AIE_TC_NOVICDEF` | the user's `itvexesme` and `strengthandhonor` |

The slots list the map's User and Computer players. They come up as the game seats a test without options
(`G_ResolveMapPlayers`): the first User slot is the user and, on a map without Fixed Player Settings, the next slot
that can play is a Random computer; under Fixed Player Settings the authored computers keep their races. Left as they
come up, Test Map plays as it always did. Exactly one slot is the user, so the pop-over offers no test the game would
refuse (`WESTRING_ERROR_TESTAI_NOUSER`, `_TOOMANYUSERS` are World Editor's answers to that): stepping another slot
to User makes the old user a computer, and the user's own Control is greyed.

Team, Color, Handicap and AI Difficulty come up as the lobby seats the slots (`GameSetup_DefaultTeamForSlot`): each
slot its own team in order, unless the map groups its slots by its forces (custom forces on a map that is not melee,
`G_LobbyChoosesTeams`), when Team shows the slot's force greyed; the colour of the slot's own number, 100% and
Normal. AI Difficulty steps only on a computer. World Editor's AI column (Standard, Current, Custom and its AI
script) is left out: the test game plays the map's own AI.

Each value is a stepper: the arrows step back and on, a click on the value steps on. The pop-over closes on Escape,
on a press outside it (which the map does not get, as with a drop-down) and on the arrow again; the Command Palette
opens it as Test Map Options. The options last the editor's session; the slots follow the map that is open.

These choices come from the `game-design` skill's interface references: the button keeps its one click with the last
options (respect the player's time, `menus-and-screens.md`), and error prevention beats a refusal message
(`guidance-and-feedback.md`).

## How the game gets them

The editor passes them as `+set` arguments after `+map` (`Cbuf_AddEarlyCommands` applies every `+set` before the
map loads, wherever it stands). The names are in `games/warcraft-3/common/w3_testmap.h`; none is archived, so a test
never changes the player's own settings:

| Cvar | Value | Read by |
|---|---|---|
| `wc3_test_players` | one word per map player, comma-separated: a control letter (`n`one, `c`omputer, `u`ser) and the race digit of `playerRace_t` (0 Random to 4 Night Elf), `u0,c2,n0`; only once a slot was changed. Once a Team, Color, Handicap or AI Difficulty changed, each slot's word is long: `u0:1:2:80:1` adds the team and colour from 0, the handicap in percent and `wc3AiDifficulty_t`'s number | `G_TestMapPlayers`, from `G_ResolveMapPlayers` when no lobby seated the game |
| `sv_game_speed` | 0, 1 or 2; only when not Fast | `G_GameSpeedInitMap` |
| `wc3_test_reveal` | 1 | `G_TestMapStart`, after `main()` |
| `wc3_test_novicdef` | 1 | `G_TestMapStart` |
| `wc3_test_log` | 1, always | `G_TestMapText`, from `DisplayTextToPlayer`, `DisplayTimedTextToPlayer`, `DisplayTimedTextFromPlayer` |

A `wc3_test_players` with a word that is not a letter and a digit, a long word out of range (team or colour past 23,
handicap 0 or over 100, difficulty past Master), or with no user or two, is refused whole and logged; the game then
seats the test its own way. A User slot past the last word is left out, so no second user appears.

A long word seats its slot as a lobby slot does (`SV_ApplyLobbySettings`): the colour, the handicap and the
difficulty go into the map player, and the team through the lobby's own team move, which the game reaches as
`gi.MovePlayerToTeam` (game import 36). Its nonzero handicap, which no other start without a lobby sets, makes
`G_ApplyLobbyTeams` take the slot's team and ally teammates both ways. Short words keep the game's own teams: the
user's force and the computer on Team 2.

## The Play tab

`StartGame` starts the test game with its stdout and stderr in a pipe (`CL_StartSelfLogged`, `client/cl_process.c`:
`posix_spawn` with the write end on 1 and 2, `CreateProcessW` with `STARTF_USESTDHANDLES` on Windows). The editor
reads it every frame without waiting (`editorImport_t.GameLog`, `EDITOR_API_VERSION` 11), at most 16 reads of 4 KiB
a frame, and echoes it to its own stderr, so the terminal still shows the game's lines. The editor ignores `SIGPIPE`
before the start, which the game inherits: once the editor closes, the game's writes fail instead of killing it.

A test empties the tab and brings it to the front. Each line is a row, sorted by the first mark it holds
(`ed_play_marks` in `ed_playlog.c`):

| Tag | Line |
|---|---|
| TEXT | `DisplayText: <text> (in <function>)`, the map script's text, shown without the mark |
| JASS | `JASS runtime error` (the VM's), `JASS test FAILED`, `Parser Error` |
| ERR, WARN | the words error and warning |
| LOG | the rest |

A row whose line names a trigger's function (`Trig_<name>_Actions`, `InitTrig_<name>`, as World Editor's script
names them, through `W3_VarName`) opens that trigger in the Trigger Editor when clicked. A JASS VM error names its
function when the VM knows it (`invalid native argument ... (KillUnit in Trig_Spawn_Actions)`); one that does not is
a row without a link. When the game ends the tab says so. All and Errors filter the rows; Clear empties them.

## Trying it for real

A real run starts a game window, so run the editor on an X server of its own: `Xvfb :93`, then the editor with
`DISPLAY=:93 SDL_VIDEODRIVER=x11` and no `WAYLAND_DISPLAY` (the test game inherits them and opens there too), on a
copy of a map in a scratch home (`tools/oww_editor.py`'s `launch(..., home=build/tm-home)`). Over the bridge,
`ed_key F9` presses Test Map ([scripted control](scripted-control.md)) and `screenshot` captures the Play tab. Stop
the test game (`pgrep -f Maps.Test.<name>`), the editor and the Xvfb afterwards.

## Preferences

World Editor's first place, File > Preferences > Test Map (difficulty, player profile, fixed random seed, copied file
name), is the editor's [Preferences](preferences.md) dialog; its switches `wc3_test_difficulty`, `wc3_test_fixedseed`
and `wc3_test_profile` follow the ones above in the same arguments.

The trigger-to-text dump for readable diffs, the third part of issue #549, is [`maptool -trigtext`](trigger-text.md).

## Code and tests

| File | What |
|---|---|
| `games/warcraft-3/editor/ed_testmap.c` | the options, the pop-over, the arguments |
| `games/warcraft-3/editor/ed_playlog.c` | the Play tab |
| `games/warcraft-3/game/g_test_map.c` | the game's side of the switches and the DisplayText lines |
| `client/cl_process.c` | the logged start and its non-blocking read |
| `games/warcraft-3/tests/test_editor_testslots.c` | Team, Color, Handicap and AI Difficulty step and become long words; a map's forces grey Team |
| `games/warcraft-3/tests/test_editor_testmap.c` | the pop-over seats the slots and gives the arguments; a fake game's output in the Play tab, JASS marked and linked |
| `games/warcraft-3/game/tests/t_test_map_slots.c` | long words seat team, colour, handicap and difficulty, teammates allied; out of range refused |
| `games/warcraft-3/game/tests/t_test_map.c` | the players switch, its refusal, reveal and no victory or defeat, the DisplayText line |
