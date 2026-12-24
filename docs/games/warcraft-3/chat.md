# Chat targets (protocol 48)

A multiplayer game's chat has a target: Enter chats to the player's allies, Shift+Enter to everyone, and a line can
go to the observers or to one player. The game sends each line only to the clients of the players it is for, so an
enemy's client never receives ally chat (issue #571).

## Measured in 1.29.2

Method: two retail 1.29.2 instances on one machine in network namespaces joined by a veth pair (the method in
[lobby picks](../../architecture/lobby-picks.md#what-retail-does)), a LAN game on `(2)BootyBay.w3m` with the host, a
guest and computers, then with the guest on the Observer team ([observers](observers.md)). Measured on 2026-12-13.

| What | 1.29.2 |
|---|---|
| Enter, with an ally (a computer ally counts) | opens "To Allies:" |
| Enter, with no ally | opens "To All:" |
| Shift+Enter | always "To All:" |
| Ctrl+Enter | as Enter |
| Alt+Enter | toggles windowed mode (not chat) |
| A line to allies | `[Allies] name: text` on the sender's and each ally's screen, the name in the sender's colour |
| A line to everyone | `[All] name: text` on every player's and observer's screen |
| A private line | `[Private] name: text`, the same line on the sender's and the receiver's screen |
| The Messaging dialog (F12, the Chat button) | radio buttons Send to Player (a player popup), Send to Allies, Send to Observers, Send to Everyone; Chat History; a squelch hint; OK |
| After the dialog | its choice is Enter's target ("To aguest:", "To Observers:", "To All:"); Shift+Enter stays "To All:" |
| The dialog's default | Allies with an ally, Everyone without |
| An observer's Enter and Shift+Enter | both "To Observers:"; the line reads `[Observers] name: text` and reaches the observers only |
| Ally chat and an observer | an observer never sees `[Allies]` lines; it sees `[All]` lines |
| The Send to Player popup | lists the other players, never an observer |
| The dialog with no other human playing (the host against a computer, an observer watching; the [pause](pause-and-modal-ui.md#multiplayer-pause) measurement's game) | Send to Player and its empty popup greyed; Allies, Observers and Everyone enabled, Everyone checked |
| A single-player game | Enter and Shift+Enter open "Message:"; the line reads `[All] name: text` all the same (a cheat's confirmation alone has no tag, [chat cheats](chat-cheats.md)) |

### Ally Color Mode and the name's colour

Method: one retail instance through `tools/oww.py retail --fullscreen --size 800x600 --driver`, the probe map's
player in green with two footmen, the mode set by `SetAllyColorFilterState` from `-mini` and `-ally` chat triggers
(Alt+A sent by XTest did not reach the game). Then Single Player, Custom Game, `(2)BootyBay.w3m` against a computer
for the single-player rows above. Measured on 2026-12-13.

| What | 1.29.2 |
|---|---|
| A line arriving with ally colours in the world (mode 2) | the player's own name blue, as its footmen turned: `TeamColorFilter`'s `ColorIndexPlayer` (MiscData: Player 1, Ally 2, Enemy 0) |
| A line arriving with ally colours on the minimap only (mode 1) | the name in its player colour (green), the footmen green |
| A line already on screen when the mode changes | keeps its colour |
| The single-player Message Log (F12) | the game's text (`DisplayTextToPlayer`), never a chat line |

One instance has no other player to chat, so an ally's and an enemy's names (teal and red by the same filter) were
not seen; their units were ([team colours](team-colors.md#ally-color-mode-in-the-world)).

## Data flow

| Step | Where |
|---|---|
| Enter runs `messagemode`, Shift+Enter `messagemode2` (`bind SHIFT+ENTER`, `CTRL+ENTER` in `config.cfg`); each opens the client's line editor, which sends `say` or `say_all` | `CL_ChatOpen`, `CL_ChatClose` in `client/cl_input.c` |
| The game authors one prompt per line editor: two `UI_STAT_CLIENT_MESSAGE_TEXT` strings, frame value 0 for `messagemode`, 1 for `messagemode2`; the client draws the open editor's | `UI_WriteMessageInputLayout` in `game/hud/hud_multiboard.c`, `SCR_GetStringValue` in `client/cl_layout.c` |
| `say` goes to the player's target, `say_all` to everyone; an observer's both go to the observers | `CMD_Say`, `CMD_SayAll` in `player/g_commands.c`, `G_ChatTarget` in `player/g_chat.c` |
| The target starts unset and resolves on use: Allies when another playing player is allied (passive), else All; All in a single-player game | `G_ChatDefault`, `G_ChatTarget` |
| `chatto all\|allies\|observers\|player N` sets the target, as the Messaging dialog does, and authors the prompts and the open Messaging dialog again | `G_ChatToCommand` |
| F12 and the Chat button run `log`: a single-player game's Message Log, a multiplayer game's Messaging dialog | `CMD_Log` in `g_commands.c` |
| The Messaging dialog (`ChatDialog.fdf`): a radio button per target, Enter's checked, each running `chatto`; Send to Player's names the player its popup shows | `UI_WriteChatDialog` in `game/hud/hud_chat.c`, `G_ChatChoices` |
| The Send to Player popup: the other humans who play, rows `name<TAB>number`, action `command_popup chatto player` (the client sends `chatto player N`); its title is the private target while Enter chats to it, else the first player | `ChatPlayerPopup`, [command popups](../../architecture/client-windows.md#server-authored-cvar-controls) |
| The history is the player's message log, a line each, in the Log too: 1.29.2 puts no blank line between entries, after a wrapped entry or one with a `\|n` inside either (probe of four lines, #814); OK closes | `UI_MessageLogText` in `game/hud/hud_log.c`; test `t_message_log_spacing.c` |
| A chat line enters that log in a multiplayer game only: a single-player game's log is the Message Log, which 1.29.2 kept for the game's text (#786) | `G_ChatDeliver` and `UI_ShowChatLine`; test `t_message_log_chat.c` |
| An observer's dialog takes only Send to Observers; the other buttons and the popup are disabled | `UI_WriteChatDialog` |
| `chatto` authors the dialog again with `UI_WINDOW_REFRESH`, so a client without it open drops the window | `UI_WriteChatDialog(ent, true)` |
| The line (tag from `CHAT_RECIPIENT_*`) goes to each connected recipient's message area only, written for that recipient: the name in the colour it sees the sender in. A recipient who hides the sender gets it in the history alone | `G_ChatDeliver`, `G_ChatHiddenMachines` in `player/chat_squelch.c` |
| That colour: the player colour, or with the viewer's Ally Color Mode in the world MiscData's `TeamColorFilter` index for itself, an ally (passive) or an enemy; an observer keeps player colours (not measured) | `G_PlayerColorName` in `g_pause.c`, `G_ViewedTeamColor` in `g_teamcolor.c` |
| Chat triggers (`TriggerRegisterPlayerChatEvent`) fire synchronously per registration for every target, with per-event `GetEventPlayerChatString*` context | `G_PlayerChat` in `player/g_chat.c`, `jass_callchattrigger_now` in `jass/jdo.c` |
| The target is saved with the client (`gameClient_t.chat`, save version 193) | `g_save.c` |

A lobby observer makes the game multiplayer (`G_IsSinglePlayer` counts it), as the host beside an observer chatted
"To Allies:" in 1.29.2.

The prompts and tags are GlobalStrings texts (`COLON_MESSAGE_ALL`, `_ALLIES`, `_OBSERVERS`, `_PLAYER` with its `%s`,
`COLON_MESSAGE_SINGLEPLAYER`; `CHAT_RECIPIENT_*`). `COLON_MESSAGE_PLAYER` is spliced at its `%s`, never used as a
format string.

## Squelch

`/squelch NAME` hides a player for the rest of the game (#2969, `player/chat_squelch.c`). It went out as a chat line
here. Measured on 2026-12-24 in a LAN game of two 1.29.2 machines (`tools/oww.py retail --lan`, players "Anna" and
"Ben Two" on a map that logs its chat events) and read from the program: the table of commands at `0xe92640`, its
handler at `0x5f1900`, the test before a line is shown at `0x5ee27f` and the one before a signal at `0x4d60f8`.

| What | 1.29.2 |
|---|---|
| Commands | `/squelch` and `/ignore`, `/unsquelch` and `/unignore`, `/hideminimapsignals`, `/showminimapsignals`, small letters only: `/SQUELCH anna` went out as a line |
| When they are read | as the line is entered, so nobody gets it and no chat event fires |
| The name | the first word after the command, compared whole and without case: `/squelch anna and more` took Anna, `/squelch ann` nobody |
| An unknown name, or one squelched already | swallowed without a word |
| The notice | `SQUELCH_PLAYER_NOTIFY`, "Ignoring chat from Anna.", and `UNSQUELCH_PLAYER_NOTIFY`, in white among the chat lines for as long as one, on this screen alone and not in the Chat History |
| The other player | is told nothing |
| Its lines | of every kind stay off the screen, and stand in the Chat History all the same |
| A map's chat triggers | run as before |
| Its minimap signals | are hidden too. `/hideminimapsignals` hides everybody's but one's own |
| How long | a flag of the running game |

Ours does the same, with two additions. The whole rest of the line counts as the name before its first word does,
because "Ben Two" could not be squelched in 1.29.2. The squelch is saved with the player (save version 345).

The same table holds `/mapname`, `/fps`, `/apm` and `/ping`, which go out as chat lines here.

Whether a replay of 1.29.2 shows the hidden lines was not tried. A replay of ours holds what its player was sent, so
they are missing from it.

The next two sections are ours. 1.29.2 has nothing like them.

## Whose chat is shown

Options, Multiplayer, "Chat From:" (`cl_chat_from`, #2970) says whose chat lines a game shows.

| Choice | Shows |
|---|---|
| All (0, from the start) | every line this player is sent |
| Allied Only (1) | the lines allies wrote. An observer's allies are the observers |
| None (2) | nobody's |

- **Who wrote a line decides, not how it was sent.** An ally's private line shows under Allied Only and an enemy's does
  not, because a private line is the shortest way to an insult. None hides a friend's as well: a player who picks it
  asks for silence. One's own lines always show, and a co-op partner's on the same map player.
- **Only chat is hidden.** The game's messages, a map's texts, pause lines and minimap signals stay. A map's chat
  triggers hear every line. A hidden line stands in the Chat History, as a squelched one does.
- **Each machine chooses for itself.** The cvar is `CVAR_USERINFO`, so the game hears it before begin and at each
  change, and keeps it by machine (`chat_from` in `player/chat_squelch.c`). If two co-op players on one map player
  choose differently, a line is written for one of them only (`chatLine_t.hidden`). Nothing of it is saved.

## Mute

`/mute NAME` hides a player for good, until `/unmute NAME` (#2970). Both work in the chat of a game and of a lobby, and
as `mute NAME` and `unmute NAME` at the console. Options, Multiplayer, "Muted Players:" in the main menu lists the names,
and a pick there unmutes one. `/squelch` stays what it is in 1.29.2, for one game.

- **It goes by the name alone.** On a LAN nothing else tells players apart. Whoever takes a muted name is muted, and a
  muted player who takes another is heard again. So the answer says so: "Anyone called Foe is muted until you type
  /unmute Foe." It stands among the chat lines when the name is muted and at the start of each game the name plays in.
- **The name** is all that was typed, or its first word if nobody has that, compared whole and without case, as
  `/squelch` reads one. In a lobby or a game somebody has to have it, or it has to be on the list: a name with a wrong
  letter would stay on the list unseen.
- **The list stays on the player's machine**, in `cl_muted_players`: a backslash between two names, since no name can hold
  one, at most 32 names in 255 bytes (`common/mute_list.h`). A full list drops the name muted first and logs it.
- **In a game it is the squelch**, set anew in each: the same bit (`chat.squelched`), so minimap signals go too, the Chat
  History keeps the lines, chat triggers hear them, and `/unsquelch` lifts it for one game.
- **In a lobby** the client leaves out the lines that begin with a muted name (`CL_MutedLobbyLine`).

### What the game is told

The client sends a `mute` command before begin, for each player of the lobby whose name is on the list, and one for each
name typed in a game (`client/cl_mute.c`, `G_ChatMuteCommand`). It is an ordinary client command, no change to the
protocol, and goes on the reliable stream.

| Command | When |
|---|---|
| `mute 3 1 "Foe"` | the lobby has the name: the map player's number, as a map's script may have renamed that player. 1 mutes, 0 unmutes |
| `mute - 0 "Foe"` | the name is on the list and nobody in the lobby has it |
| `mute ? 1 "Foe"` | neither. A map may have given somebody the name: then the game takes it as `/squelch` does, for this game alone. Otherwise it answers "Nobody called Foe is here or muted." |

So the server learns a name of the list only if somebody of that name plays there, or if it is typed in the game.

**Why the client does not hide the lines by itself.** That would keep even those names from the server, but the client does
not know who wrote a line. The game writes the chat as finished text, in one message layer with its own messages, and a
map may rename players. The client would have to read names out of "[All] Foe: ..." in every language, or the sender
would have to go over the wire, and the rules for allies, observers and co-op partners would exist twice. In a lobby the
client does get each line as "NAME: text", so there it hides them and the server hears nothing.

## In-game chat lines

In `input-hud.j` stage 11 at 1024×768, 1.29.2 shows the game text at x 67 and four chat lines starting at x 8.
The newest chat line sits on the bottom row, with the older lines moving up in arrival order. In a separate Lost
Temple control `ClearTextMessages` removed the game text and left all five chat lines visible, including the line
that triggered the clear. A short chat line held for about 10 seconds, then faded over about 3 seconds. A long
line wrapped near the right edge. The font height comes from `MiscUI.txt` (`WorldFrameChatMessage`, stock 0.013).

`hud/hud_chat_lines.c` authors these frames in the existing message layer alongside the game's text or an active
gameplay transmission. Each recipient has a live chat stack that ages during gameplay and pause. It clears with
HUD and successful-load resets and when that viewer disconnects. The message log, saved chat target, and script
text keep their existing storage. The sender is the in-game player name, initialized from the single-player profile
when configured and overridable by a map, or the connection name for a guest typing from a shared seat.

The chat clip anchors to the existing full-width message-layer root in either HUD mode. Game text keeps its HUD
anchor. With the same stage 11 input, the first bright pixel of the last chat tag is x 10 in both engines at
1024×768. At 1280×720 it is x 9 here and x 11 in 1.29.2.

The right edge tracks the centre of the screen. On Lost Temple, send eight groups of `WWWWWW` followed by
the alphabet with a space between letters. Retail wraps before `g` at 1024×768 and before `u` at 1280×720.
The last visible letters end near x 987 and x 1086. A right anchor 0.375 UI units from centre gives x 992
and x 1090, within one letter of both breaks. The former fixed 4:3 width ended near x 953 on widescreen.
The clip spans these anchors and each row fills the clip. The client measures at that resolved width before
stacking the previous message, so a reply stays below all wrapped lines.
For a second control, send `WWWW10` through `WWWW27` separated by spaces, then `ShortAfter`. The last
first-row suffix at 1280×720 moved from 18 to 20 (retail 21). At 1024×768 it moved from 19 to 18
(retail 19). The text widths still differ, so the geometry does not guarantee identical word breaks.

## Map chat triggers (1.29.2 measured)

Measured on retail 1.29.2 with synthetic TFT probe maps (`build/chat-probe.w3x` and `build/chat-probe2.w3x`, #2760)
driving Enter → typed chat → Enter through XTest (`tools/oww.py retail --driver`):

| Rule | Retail 1.29.2 |
|---|---|
| `""` or `null` with `exactMatchOnly = true` (World Editor's default) or `false` | Matches every chat line; `GetEventPlayerChatStringMatched()` returns `""` |
| Non-empty pattern, `exactMatchOnly = true` | Case-insensitive whole-line match (`"-TIP OFF"` matches `"-tip off"`); leading, trailing, or doubled spaces do not match |
| Non-empty pattern, `exactMatchOnly = false` | Case-insensitive substring anywhere in the line (`"hey -zoom 2200"` matches `"-zoom "`) |
| `GetEventPlayerChatString()` / `GetEventPlayerChatStringMatched()` | Exact typed string (preserving case, spaces, `"` and `//`) and the registered pattern (`"-zoom "` for `"-ZOOM 3500"`) |
| Multiple matching triggers or multiple matching events on one trigger | Run synchronously in registration order; each keeps its own `GetEventPlayerChatStringMatched()`; disabling a later trigger in an earlier action suppresses it |
| `TriggerSleepAction` with intervening chat | The sleeping thread keeps its original `GetEventPlayerChatString()` and `GetEventPlayerChatStringMatched()` after resuming |
| Outside a chat event (e.g. a timer callback) | Both getters return `null` |

Root causes fixed in #2760:

- `CL_ChatTextInput` (`client/cl_input.c`) previously dropped `"`, `SV_ExecuteUserCommand` (`server/sv_user.c`) ran
  `say`/`say_all` through `ParserGetToken` (collapsing spaces, stripping `"`, and eating `//` comments), and
  `G_ClientCommand` (`player/g_commands.c`) stripped trailing `"subgroup"` and `"formation"` words from chat lines.
  `SV_ExecuteUserCommand` now passes raw `say`/`say_all` payloads directly (bounded to `TOKEN_LEN`), and
  `G_ClientCommand` skips order-modifier stripping for chat commands.
- `G_ChatMatches` (`player/g_chat.c`) rejected `""`/`null` when `exactMatchOnly` was `true`. It now matches empty
  patterns regardless of `exactMatchOnly`.
- `G_PlayerChat` previously queued actions (`jass_calltriggerevent`) while overwriting global `g_chat_text` /
  `g_chat_match`, clobbering `GetEventPlayerChatStringMatched()` whenever a map also registered a catch-all `""` or
  `"-"` trigger (breaking `-tip off` checks and `-zoom <value>` argument slicing) and clobbering concurrent players or
  sleeping threads. `G_PlayerChat` now snapshots matching `(slot, generation)` registrations and dispatches each
  synchronously via `jass_callchattrigger_now` with VM-interned per-context strings (`jassContext_t.chatString` /
  `chatMatched`). Note: those transient context strings are not serialized into JASS snapshots, so a game saved while
  a chat trigger is mid-`TriggerSleepAction` does not retain them after load.

## Tests

- `wc3_chat_commands.*` in `game/tests/t_chat_commands.c`: empty/`null` exact matching, Tower Wars `-tip off` and
  `-zoom` alongside catch-all triggers, duplicate events on one trigger, synchronous `DisableTrigger`, retention across
  `TriggerSleepAction` and `null` outside chat, permuted non-slot-0 multiplayer cameras, immediate zero-duration vs.
  timed `GetCameraField`, and preserving `"subgroup"`/`"formation"`.
- `server_net.chat_stringcmd_preserves_spacing_quotes_and_slashes` in `games/warcraft-3/tests/test_server_net.c` and
  `client_input.chat_input_preserves_quotes_and_spacing` in `client/cl_input.c`.

- `wc3_chat_wrap.*` checks both right anchors. `client_layout.stretched_text_grows_at_its_resolved_width`
  checks the same row at two widths with a left inset.
- `wc3_chat_targets.*` in `game/tests/t_chat_targets.c`: who receives each target's line, the prompts each key gets,
  an observer's chat, and an observer making the game multiplayer.
- `wc3_chat_ally_colors.*` in `game/tests/t_chat_ally_colors.c`: the name as self, ally or enemy in mode 2, the
  filter's indices from MiscData, mode 1 and a shown line keeping player colours.
- `wc3_chat_cheats.other_lines_stay_chat`: a single-player chat line is tagged `[All]`.
- `wc3_chat_message_stack.*`: separate authored frames, chat after a script clear, placement, pause and fade,
  transmission, readback after a save/load, and viewer/HUD reset.
- `wc3_chat_squelch.*` in `game/tests/t_chat_squelch.c`: each kind of line, the name, the words that are no command, a
  map's trigger, signals and the way back. `wc3_save.a_squelch_round_trips`: it survives a save.
- `wc3_chat_from.*` in the same file: each choice against each kind of line, an observer, two co-op players who choose
  differently, and that the history and triggers have every line.
- `wc3_chat_mute.*` there: the game's side of `mute`, with a number, `-` and `?`. `client_mute.*` in
  `client/cl_mute.c`: the list, what the server is sent, a muted player who comes back in another slot, the lobby's
  chat and a full list.
- `menu_lobby_chat.a_mute_is_no_line_for_the_lobby`: host and guest. `menu_options_cancel.muted_players_*`: the list in
  Options, and that Cancel puts a name back. `commands.the_game_is_told_whose_chat_*`: which of the two cvars goes out.
- `wc3_save.chat_target_round_trips`: a private target survives a save.
- `client_input.message_mode_two_has_its_own_prompt_and_command`: Shift+Enter's editor draws its own prompt and sends
  `say_all`.
- `wc3_chat_dialog.*` in `game/tests/t_chat_dialog.c`: the Chat button opens the Messaging dialog with Enter's target
  checked, the popup lists the other humans who play, a pick refreshes the open dialog, an observer may only pick the
  observers, Send to Player greyed with no other human, the history, and a single-player game's Log. The fixture
  `games/warcraft-3/tests/resources-src/TestUI/FrameDef/UI/ChatDialog.fdf` names and nests the frames as 1.29.2's
  does.
- `net.window_command_popup_sends_the_picked_rows_value`: the client side of the player popup.
- `tools/lan_pair.py --chat`: a 2v2 on LAN; the host chats to its allies, to everyone and privately to an enemy, and
  the host's replay (what the server sent each client, recorded at the netchan) shows which client was sent which line.

## Not done

- Not measured in 1.29.2, so the dialog does what its controls say: a radio button takes effect at its click (retail
  has no Cancel, only OK, and Escape was not tried); a pick in the popup also checks Send to Player; whether the Chat
  History lists the game's text messages (`DisplayTextToPlayer`) besides chat lines, as the single-player Log does; and
  an observer's own dialog (only Send to Observers enabled here, as its chat reaches only the observers).
- The name's colour is the default palette's RGB, so a player on `r_player_colors` Classic sees Reforged's shade of
  it (1.29.2 has one palette). The pause lines keep player colours in every mode (not measured).
- 1.29.2 colours the colon behind the name along with it, and writes every name in the Chat History in gold
  (`fed312`), not in its player's colour (LAN game of 2026-12-24).
