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
| `iseedeadpeople` | the map revealed; the second time fogged again ([below](#iseedeadpeople)) |
| `hello there` | an ordinary chat line, and the chat trigger fired |

- No cheat line fired the chat trigger, and the code was not shown. The player read a line of its own,
  `name: Cheat enabled!` with the name in its colour and no `[All]` tag, though the map's chat lines had one. A toggle
  going off read `Cheat disabled!` (GlobalStrings `CHEATENABLED`, `CHEATDISABLED`).
- The number is the second word's digits: a minus sign, letters and a decimal point are dropped (`12.5` is 125, past
  the day's last hour). A third word leaves no number.

### iseedeadpeople

Probe maps `ide.j` and `ide2.j` logged, every 0.02 s, `IsVisibleToPlayer`, `IsFoggedToPlayer` and
`IsMaskedToPlayer` at a far point (the engine's natives are stubs: [#762](https://github.com/saschb2b/open-work-work/issues/762)), `IsUnitVisible` of a far enemy and `IsFogEnabled`/`IsFogMaskEnabled`. The typed
lines `fogon` and `fogoff` ran a chat trigger calling `FogEnable` and `FogMaskEnable`.

| Typed, in order | Far point | Far unit | `IsFogEnabled`, `IsFogMaskEnabled` |
|---|---|---|---|
| (start) | masked | hidden | true, true |
| `iseedeadpeople` | visible | seen | false, false |
| `fogon` (script fog on) | fogged | seen | true, true |
| `iseedeadpeople` (off) | fogged | hidden | true, true |
| `fogoff`, `iseedeadpeople`, `iseedeadpeople` (off) | fogged | hidden | true, true |
| `fogoff`, `fogon` without the cheat | masked | hidden | true, true |

- On, the cheat turns fog and mask off as `FogEnable(false)` and `FogMaskEnable(false)` do, and explores the whole
  map: a script's fog off and on alone leaves the far point masked again, after the cheat it is fogged.
- A script's `FogEnable(true)` brings the fog back on the main view, but every unit stays seen. In that state the
  minimap draws no fog at all ([#761](https://github.com/saschb2b/open-work-work/issues/761)).
- Off, fog and mask come back on, though a script had turned them off; the map stays explored.

## In the engine

`G_PlayerChat` (`g_commands.c`) hands each line to `G_ChatCheat` first. In a single-player game (`G_IsSinglePlayer`)
a line whose first word is a code runs it and is consumed: no recipient, no trigger. The message goes out through
`G_ChatDeliver`, which writes a single-player line as `name: text`. In a multiplayer game every line is chat.

| Code | Engine |
|---|---|
| `greedisgood`, `keysersoze`, `leafittome` | `G_AddResource` on the player's gold, lumber or both, clamped as any change |
| `riseandshine`, `lightsout` | `G_SetTimeOfDay` to Misc `DawnTimeGameHours` and `DuskTimeGameHours` |
| `daylightsavings` | `G_SetTimeOfDay(N)`, 0 at or past `GameDayHours`; alone, `G_SuspendTimeOfDay` toggles the script's own flag |
| `iseedeadpeople` | toggles `gameClient_t.cheat_see_all` (saved, version 196); on sets `RDF_NOFOG` and `RDF_NOFOGMASK` and writes the whole map visible once (`G_FowSetStateRect`), which marks it explored; off clears both flags |

While `cheat_see_all` is on, `G_FowPlayerCanSeeEntity` and `G_FowPlayerCanHoverEntity` answer true for every unit not
invisible to the player, as with fog off (`G_FowPlayerSeesUnits` in `g_fow.c`). `G_FowPointIsVisible` follows the
script's fog. The `fog` console cheat (`g_cmd_status.c`) sets the script's flags, not this one.

Not yet taken: `whosyourdaddy`, `thereisnospoon`, `pointbreak`,
`warpten`, `allyourbasearebelongtous`, `somebodysetupusthebomb`, `strengthandhonor`, `itvexesme`, `iocainepowder`,
`motherland`, `thedudeabides`, `sharpandshiny`, `whoisjohngalt`, `synergy`, `tenthleveltaurenchieftain`. Typed now
they are chat.

Tests: `games/warcraft-3/game/tests/t_chat_cheats.c`, `t_iseedeadpeople.c`.
