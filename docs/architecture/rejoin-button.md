# Rejoin from the disconnect notice

A player whose connection to a running LAN or Internet game was lost lands on the main menu's disconnect notice. When
the client still holds a token for that game, the notice offers **Rejoin** beside **Cancel**; Rejoin runs the same
rejoin connect as the game list's "(in progress - rejoin)" row ([LAN rejoin](network.md#lan-rejoin-protocol-29),
[Internet rejoin](internet-rejoin.md)). Beyond retail, which has no rejoin at all. Issue
[#1237](https://github.com/saschb2b/open-work-work/issues/1237).

## Design

Retail's notice says "You were disconnected from the game." with OK. Getting back in used to mean OK, Local Area
Network (or the Internet list), find the row, Join. The notice now asks once and labels the press with what it does:

- "Respect the player's time" (game-design `references/interface/menus-and-screens.md`): the one action the player
  most likely wants is on the screen they already look at.
- Feedforward and feedback (`references/interface/guidance-and-feedback.md`): the buttons say **Rejoin** and
  **Cancel**, not Yes and No, and after Rejoin the box says "Rejoining the game..." with **Cancel** until the loading
  screen takes over; a rejoin that fails brings the notice back with the reason.
- Accessibility (`references/interface/accessibility.md`): the choice is carried by text labels, not colour or
  sound.

## How it works

| Step | Where | What happens |
| --- | --- | --- |
| The session's game | `client/cl_rejoin.c` `CL_ParseRejoin`, `CL_RejoinSelect` | `cl_rejoin` holds the game this connection rejoins, or plays once the host sent `svc_rejoin`. Every connect resets it. |
| A loss | `client/cl_main.c` `CL_CheckTimeout`, `CL_ResendConnect`, `CL_Frame` (EOS room gone) | Before `CL_Disconnect(..., true)` the client calls `CL_RejoinOffer`: `cl_rejoin_game` is the game's id when its host is this connection's and `rejoin.txt` still holds its token, `""` otherwise. |
| No offer | | The host's own `svc_disconnect` (the game ended, the player was dropped), a refusal (`cl_reject_reason` set), a forgotten Internet game (`CL_RejoinFailed`), the player's own `disconnect`, a session this machine hosted. |
| The notice | `games/warcraft-3/menu/screens/main_menu.c` `MainMenu_ShowDisconnected` | A refusal's reason wins. Otherwise a non-empty `cl_rejoin_game` shows the Yes/No layout of `DialogWar3` relabelled Rejoin (`menu_rejoin`) and Cancel (`menu_main`). |
| Rejoin | `MainMenu_Rejoin` (`menu_rejoin`), `CL_Rejoin_f` (`rejoin`) | The menu runs the client's `rejoin` and shows "Rejoining the game..." with Cancel (`disconnect`, `menu_main`). `rejoin` connects to `rejoin.txt`'s entry for `cl_rejoin_game` with `CL_ConnectRejoin`, as Join on its list row does; a rejoin that cannot start sets `cl_reject_reason` "The game cannot be rejoined now." and runs `menu_disconnected` again. |
| A rejoin nobody answers | `CL_ResendConnect` | A LAN rejoin keeps its token, so the notice offers Rejoin again; an Internet one forgets its game and shows the plain notice. |

`uiDialogWar3Config_t` carries `ok_text`, `yes_text` and `no_text` for the relabelling; a config without them puts
back the labels the FDF gave (`uiDialogWar3_t.labels`, kept at load), so Quit's Yes and No are unchanged.

No message or save changed: the offer is a client cvar and a client command, and the rejoin is protocol 29's.

## Tests

| Command | What it covers |
| --- | --- |
| `tools/oww.py test wc3-engine 'client_session.a_lost_game*'` | A timeout offers the game, the host's `svc_disconnect` does not, `rejoin` connects with the token, an unanswered LAN rejoin offers it again, `rejoin` with nothing offered says so |
| `tools/oww.py test menu 'menu_rejoin.*'` | The notice's Rejoin and Cancel, "Rejoining the game..." and its Cancel, Quit's labels afterwards, the plain notice without a token or with a refusal |
| `tools/lan_pair.py --guest native --rejoin-button` | Live LAN: the host is frozen (SIGSTOP) past the guest's 10 s timeout, the guest's notice offers Rejoin (`Guest1-disconnect-notice.jpg`), the host holds the slot, and Rejoin puts the guest back in its own slot with control of its units |

An Internet game cannot run here without the EOS SDK and credentials; its offer and rejoin share the code above
(`CL_ConnectRejoin` calls `Online_Rejoin` for an `eos:` host).
