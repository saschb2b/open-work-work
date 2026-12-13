# Chat cheat codes

A single-player game of 1.29.2 takes cheat codes typed into chat: Enter, the code, Enter. Open Work Work reads them in
`games/warcraft-3/game/g_chat_cheats.c` (issue [#623](https://github.com/saschb2b/open-work-work/issues/623)). The
developer's console cheats behind `sv_cheats 1` are another thing ([cheat commands](../../cheat-commands.md)).

## Measured in 1.29.2

Probe maps (`ch1.j` to `ch3.j` in the spells workers' notes) logged gold, lumber and `GAME_STATE_TIME_OF_DAY` every
0.02 s and an `EVENT_PLAYER_CHAT` trigger for every line. The lines were typed into the game's window on its Xvfb
display by a small XTest program, and the window was captured after each line.

| Typed | 1.29.2 |
|---|---|
| `greedisgood 500` | +500 gold and +500 lumber |
| `keysersoze 100`, `leafittome 50` | +100 gold; +50 lumber |
| `greedisgood`, `keysersoze`, `leafittome` without a number | +500 |
| `GreedIsGood 7`, `  greedisgood 3`, `greedisgood  4` | +7, +3, +4: any case, any spaces |
| `greedisgood -100`, `greedisgood 12abc` | +100, +12 |
| `greedisgood 1000000` | +1000000 |
| `greedisgood 1 2` | nothing given, "Cheat enabled!" shown |
| `riseandshine`, `lightsout` | the clock at 6:00, at 18:00 |
| `daylightsavings 3` | the clock at 3:00 |
| `daylightsavings 25`, `30`, `12.5`, `abc` | the clock at 0:00 |
| `daylightsavings` | the clock stops; the second time it runs again |
| `iseedeadpeople` | the map revealed; the second time hidden again |
| `hello there` | an ordinary chat line, and the chat trigger fired |

- No cheat line fired the chat trigger, and the code was not shown. The player read a line of its own,
  `name: Cheat enabled!` with the name in its colour and no `[All]` tag, though the map's chat lines had one. A toggle
  going off read `Cheat disabled!` (GlobalStrings `CHEATENABLED`, `CHEATDISABLED`).
- The number is the second word's digits: a minus sign, letters and a decimal point are dropped (`12.5` is 125, past
  the day's last hour). A third word leaves no number.

## In the engine

`G_PlayerChat` (`g_commands.c`) hands each line to `G_ChatCheat` first. In a single-player game (`G_IsSinglePlayer`)
a line whose first word is a code runs it and is consumed: no recipient, no trigger. The message goes out through
`G_ChatDeliver`, which writes a single-player line as `name: text`. In a multiplayer game every line is chat.

| Code | Engine |
|---|---|
| `greedisgood`, `keysersoze`, `leafittome` | `G_AddResource` on the player's gold, lumber or both, clamped as any change |
| `riseandshine`, `lightsout` | `G_SetTimeOfDay` to Misc `DawnTimeGameHours` and `DuskTimeGameHours` |
| `daylightsavings` | `G_SetTimeOfDay(N)`, 0 at or past `GameDayHours`; alone, `G_SuspendTimeOfDay` toggles the script's own flag |

Not yet taken: `iseedeadpeople` (it keeps a flag of its own that a script's `FogEnable(true)` does not undo; the
`fog` console cheat in `g_cmd_status.c` sets the script's), `whosyourdaddy`, `thereisnospoon`, `pointbreak`,
`warpten`, `allyourbasearebelongtous`, `somebodysetupusthebomb`, `strengthandhonor`, `itvexesme`, `iocainepowder`,
`motherland`, `thedudeabides`, `sharpandshiny`, `whoisjohngalt`, `synergy`, `tenthleveltaurenchieftain`. Typed now
they are chat.

Tests: `games/warcraft-3/game/tests/t_chat_cheats.c`.
