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
| A single-player game | Enter opens "Message:", the line has no tag |

## Data flow

| Step | Where |
|---|---|
| Enter runs `messagemode`, Shift+Enter `messagemode2` (`bind SHIFT+ENTER`, `CTRL+ENTER` in `config.cfg`); each opens the client's line editor, which sends `say` or `say_all` | `CL_ChatOpen`, `CL_ChatClose` in `client/cl_input.c` |
| The game authors one prompt per line editor: two `UI_STAT_CLIENT_MESSAGE_TEXT` strings, frame value 0 for `messagemode`, 1 for `messagemode2`; the client draws the open editor's | `UI_WriteMessageInputLayout` in `game/hud/hud_multiboard.c`, `SCR_GetStringValue` in `client/cl_layout.c` |
| `say` goes to the player's target, `say_all` to everyone; an observer's both go to the observers | `CMD_Say`, `CMD_SayAll` in `g_commands.c`, `G_ChatTarget` in `g_chat.c` |
| The target starts unset and resolves on use: Allies when another playing player is allied (passive), else All; All in a single-player game | `G_ChatDefault`, `G_ChatTarget` |
| `chatto all\|allies\|observers\|player N` sets the target, as the Messaging dialog will, and authors the prompts again | `G_ChatToCommand` |
| The line (tag from `CHAT_RECIPIENT_*`, the name in its player colour) goes to each connected recipient's message area only | `G_ChatLine`, `G_ChatDeliver` |
| Chat triggers (`TriggerRegisterPlayerChatEvent`) fire for every target | `G_PlayerChat` |
| The target is saved with the client (`gameClient_t.chat`, save version 191) | `g_save.c` |

A lobby observer makes the game multiplayer (`G_IsSinglePlayer` counts it), as the host beside an observer chatted
"To Allies:" in 1.29.2.

The prompts and tags are GlobalStrings texts (`COLON_MESSAGE_ALL`, `_ALLIES`, `_OBSERVERS`, `_PLAYER` with its `%s`,
`COLON_MESSAGE_SINGLEPLAYER`; `CHAT_RECIPIENT_*`). `COLON_MESSAGE_PLAYER` is spliced at its `%s`, never used as a
format string.

## Tests

- `wc3_chat_targets.*` in `game/tests/t_chat_targets.c`: who receives each target's line, the prompts each key gets,
  an observer's chat, and an observer making the game multiplayer.
- `wc3_save.chat_target_round_trips`: a private target survives a save.
- `client_input.message_mode_two_has_its_own_prompt_and_command`: Shift+Enter's editor draws its own prompt and sends
  `say_all`.
- `tools/lan_pair.py --chat`: a 2v2 on LAN; the host chats to its allies, to everyone and privately to an enemy, and
  the host's replay (what the server sent each client, recorded at the netchan) shows which client was sent which line.

## Not done

- The Messaging dialog (F12, the Chat button): its radio buttons, player popup and Chat History. Until then `chatto`
  is the way to pick a target.
- The name's colour comes from the default palette; a viewer with Ally Color Mode on sees it in that palette in
  retail.
- Squelch.
