# Test Map options (not built)

Part of the [map editor](../editor.md), milestone [M5: the map script](script.md), whose page has test-play.

Map makers ask for a test run they can shape: the game's speed, no fog of war, no victory or defeat, the players
and computer opponents already set. This page holds what was found when the request was looked at (2026-12-06),
so the work can start from it. Nothing of it is built: Test Map (Ctrl+F9) saves a copy and starts the game on it
with the player's own settings.

## What World Editor 1.29.2 has

File > Preferences, the page Test Map (`WESTRING_PREFTAB_TESTMAP`), laid out by `[PrefsDialog]` and
`[Prefs_TestMap]` in `UI\WorldEditLayout.txt`:

| Control | String | Part |
|---|---|---|
| Difficulty, a drop-down | `WESTRING_PREFS_TESTMAPDIFFICULTY` | `DifficultyLabel`, `DifficultyMenu` |
| Player profile, a text | `WESTRING_PREFS_TESTMAPPROFILE` | `ProfileLabel`, `ProfileEdit` |
| Use fixed random seed, a check box | `WESTRING_PREFS_TESTMAPFIXEDSEED` | `FixedSeedCheck` |
| Copied map file, a text | `WESTRING_PREFS_TESTMAPCOPYFILE` | `CopyFileLabel`, `CopyFileEdit` |
| Reset to defaults | `WESTRING_PREFTAB_TESTMAP_RESET` | |

It has no game speed, fog, victory or player presets for a test; `WESTRING_GAMESPEED_SLOWEST` to `_FASTEST` are the
Map Properties' and the AI Editor's. Those four would go beyond World Editor 1.29.2.

## What is missing

- **The editor has no Preferences dialog.** The page above needs it first; it is also where "Allow negative real
  values in the Object Editor" lives (`WESTRING_PREFS_NEGATIVEVALUES`).
- **The game has no switch a test run could be started with.** `sv_game_speed` is only the lobby's label,
  `r_fogofwar` only the renderer's overlay (units stay hidden by the game's own visibility), there is no cvar that
  holds back victory and defeat, none for the random seed, and no way to give slots a race, a team or a computer
  player from the command line. `name` (the profile) and `sv_cheats` exist.

So the order is: the game module reads new cvars at map start (speed, fog revealed, no victory or defeat, seed,
slot presets), each with its test in `games/warcraft-3/game/tests/`; the editor's test-play passes them
(`ed_ui.c` hands `StartGame` its arguments); then the Preferences page shows World Editor's four controls and,
said to be additions, the others. The game module work is outside `libeditor` and comes first.
