# Lobby start countdown (protocol 44)

The host's Start Game in a LAN lobby does not load the map at once. Retail 1.29.2 first counts down in every
player's chat, and Open Work Work does the same (issue #517). The rest of the lobby (connection, slots, map transfer,
leaving) is in [the network page](network.md#lan-lobby-and-startup).

## What retail does

Measured on 2026-12-12 under Wine, with a host, a Computer (Easy) slot and Booty Bay, sampled every 0.25 s:

| Time after Start | Retail 1.29.2 |
|---|---|
| 0 s | Start Game and every slot's name, team, color and handicap popup are disabled; races stay open |
| about 1 s | the chat area shows `Game starting in 5 ...` (`TIMER_COUNTDOWN` in `UI\FrameDef\GlobalStrings.fdf`: red text, white number), with the `ChatroomTimerTick` sound (UISounds.slk, `BattleNetTick.wav`) |
| 2, 3, 4, 5 s | the lines 4, 3, 2 and 1 follow, one second apart, each with a tick |
| from line 3 | Cancel is disabled |
| from line 2 | the race popups are disabled too |
| about 6 s | the loading screen, about a second after line 1 |

Not measured, but taken from the W3GS protocol (retail sends `W3GS_COUNTDOWN_START` and `W3GS_COUNTDOWN_END` and
nothing per line):

- a guest who leaves during the count only opens its slot, and the count goes on;
- the game leaves the LAN lists, and a join is refused;
- the host leaving ends the lobby, as it does at any other time.

## Wire format

`svc_lobby_setup` carries `[byte starting] [byte countdown]` after the revision, which is why protocol 43 became 44.
`countdown` is 0 between Start and the first line, then 5, 4, 3, 2, 1. The message is the lobby's ordinary
unreliable full state, so a lost packet is corrected by the next one; the screen draws a line only when the number
changes, so a repeated message adds nothing.

`CL_ParseLobbySetup` reads the count into a local before clamping it: `MAX(MSG_ReadByte(msg), 0)` reads a nonzero
byte twice (the macro evaluates its argument twice), which showed every line as 1 and shifted the slot table a byte.

## Server

`server/sv_lobby_countdown.c` runs the count:

- **Start.** The host's Start sends `lobby_countdown` (skirmish keeps its direct `map`). `SV_LobbyStartCountdown`
  refuses while a player still lacks the map (`SV_LobbyMapsReady`) or a count already runs.
- **Steps.** `SV_LobbyCountdownFrame`, called from the lobby branch of `SV_FrameInternal`, steps every
  `BZ_LOBBY_COUNTDOWN_STEP_MSEC`, and a step after line 1 queues the same `map` command Start used to run.
- **Locks.** While the count runs, `SV_LobbySetSlot` accepts only a race change, and none from line
  `BZ_LOBBY_COUNTDOWN_RACE_LOCK` on. `SV_LobbySetConfig` is refused.
- **Joins.** `SV_DirectConnect` answers a join with a `client_reject`, and `SV_LanInfo` stops answering the LAN list.

## Setup screen

`games/warcraft-3/menu/screens/game_setup.c` only draws what the message says:

- a `TIMER_COUNTDOWN` line and a tick for each new number;
- the slot popups disabled;
- Cancel and Escape disabled from line `BZ_LOBBY_COUNTDOWN_CANCEL_LOCK`, and Race from line
  `BZ_LOBBY_COUNTDOWN_RACE_LOCK`.

The map command's menu shutdown takes the screen away; Start no longer clears it itself.

The chat's base color is white (a `TEXTAREA`'s default), not gold. Every line carries its own `|c`, and `|R` returns
to the frame's base color, not to the line's outer `|c`, so a gold base drew the number gold where retail draws it
white. The chat is `ChatTextArea` itself, which keeps the newest line at the bottom of its box and scrolls the older
ones ([Glue TEXTAREA](ui-system.md#glue-textarea)).

## Tests

- `server_lobby_countdown.*` (test-server-net) drives the count with real UDP guests on ephemeral ports: the same
  steps for each guest, the locks, a guest leaving, refused joins and LAN queries, the map gate, and the host
  leaving.
- `menu_lobby_countdown.*` (test-menu) checks the screen's lines, ticks and locks.
- `process_map_launch.lobby*` (test-wc3-map-launch) sends a count through the client's own parser.
- `tools/lan_pair.py` checks that the host and every guest count 5..1, and keeps a `-countdown` screenshot from each.

## Driving retail under Wine for such a measurement

Mouse clicks land wrongly outside the top of the window; glue hotkeys are more reliable.

- Use a 1024x1024 Xvfb, with `reswidth` 1024 and `resheight` 768 under the `Video` registry key.
- `l` opens LAN; type the name, then Tab; `c` opens Create Game, and `c` again creates it.
- In the lobby, a click outside the chat box takes the focus off it, and then `s` starts the game.
