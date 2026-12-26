# Games of another version in a LAN

Two programs play together only when they speak the same network protocol (`BZ_PROTOCOL_VERSION`, `common/net.h`),
whatever their releases are called. Up to 0.23 nobody was told when they did not: a host dropped the other's `connect`
with a line in its own log, Join did nothing for ten seconds, and then the guest read "You were disconnected from the
game." A LAN party with 0.19 and a newer release on its computers met that from both sides. Issue
[#3457](https://github.com/saschb2b/open-work-work/issues/3457).

## What each side reads

| Who joins whom | The guest | The host |
|---|---|---|
| Newer guest, older host | The row is orange and ends with "(version 0.24.0)" instead of the slots. Join opens a box: "This game runs on Open Work Work 0.24.0 and you have 0.25.0. The host has to update before you can join." | Nothing: the guest does not ask it |
| Newer guest, host of 0.23 or older | The same with "(older version)" and "This game runs on an older version of Open Work Work ...", because those hosts do not name theirs | Nothing |
| Older guest that has this change, newer host | The orange row, and Join says "Update your game before you join." | Nothing |
| Guest of 0.23 or older, newer host | A row like any other. Join lands on the main menu's box at once: "The host plays Open Work Work 0.24.0, a newer version than yours. Update your game to join." | In the lobby's chat: "Anna could not join with an older version of the game. That computer has to update to 0.24.0." |
| Any guest, a full host | "The game is full." | Nothing |
| Newer guest, a host that does not answer at all | After ten seconds: "The host did not answer. The game may be over, or the host plays an older version." | Nothing |

Another release with the same protocol is an ordinary game and is joined. A build that is no release calls itself "dev".

## How it works

| Step | Where | What happens |
|---|---|---|
| The host names itself | `server/sv_lan.c` `SV_LanInfoText` | The `info` reply carries `version` (`BZ_VERSION`) and `protocol`. A browser skips keys it does not know, so this needed no new protocol. |
| The browser compares | `client/cl_main.c` `CL_AddLANServer` | `menuLanGame_t.net` is `MENU_GAME_NET_SAME`, `_OLDER` or `_NEWER`. A reply without the key comes from a release that speaks an older protocol. |
| The row and the box | `games/warcraft-3/menu/lan_version.c`, `screens/lan_join.c` | `LanVersion_Tag` ends the row, `LanVersion_Reason` is what Join shows. Nothing is sent. |
| The refusal | `server/sv_lan.c` `SV_LanRefuseVersion` | A `connect` of another protocol gets `client_reject PROTOCOL ATTEMPT` and the reason. It names the guest's protocol, because a client reads only a refusal with its own. That form is as old as 0.14, so the released versions show it. |
| The lobby hears it | `SV_LanVersionNote` | One line per guest in 15 seconds and at most eight guests at a time, so that nobody can fill the chat. The log has them all. |

## Protocols by release

| Releases | Protocol |
|---|---|
| 0.15 to 0.19 | 80 |
| 0.20 and 0.21 | 81 |
| 0.22 and 0.23 | 82 |
| after 0.23 | 83 |

## The decision

What 1.29.2 does with a game of another version was not measured. Leaving such games out of the list would not help: a
LAN party stands around the computers and would see that the game is missing, but not why. So the row stays and says
it, with who has to do something about it. That follows the design system's "a line with the reason when something went
wrong, in the player's words, and the way to try again" ([menu screens](../design/patterns/menu-screens.md)), and error
prevention before error messages (game-design `references/interface/guidance-and-feedback.md`): the list tells it before
anybody presses Join. The color is the one the Internet list has for a game that Join cannot take, and the words say the
same without it.

## Limits

- A host of 0.23 or older names no version, so its row can only say that it is older.
- A guest who types the address of such a host (`connect ADDRESS`) still waits ten seconds for "The host did not
  answer."
- Internet games of another protocol are not listed at all: the protocol is part of the service's search
  (`online.bucket`, `common/online_eos.c`).
- The launcher asks for an update "required for LAN play" when the newest release speaks another protocol
  ([updates](../updates.md)). It needs the Internet for that, which a LAN party may not have.

## Tests

`server_lan_version.*` (`make test-server-net`), `menu_lan_version.*` (`make test-menu`) and
`client_session.a_lan_reply_says_whose_version_is_older` (engine suite). On 2026-12-26 this program and release 0.19.0
were run against each other in both directions, and the texts above were read in the pictures.
