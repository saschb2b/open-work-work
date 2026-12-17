# Lobby picks: each player sets its own slot (protocol 46)

In a LAN lobby every player picks its own race, team, colour and handicap, as in retail 1.29.2 (issue #572). The
host's game decides what each slot's player may change. A guest asks the host's server for its pick, and the server
checks it before every player sees it. The rest of the lobby (connection, slots, map transfer, leaving) is in
[the network page](network.md#lan-lobby-and-startup); the countdown that locks the choices is in
[the lobby start countdown](lobby-start-countdown.md).

## What retail does

Measured on 2026-12-12: two retail instances under Wine on one machine, a host and a guest, on Adrenaline (a melee map)
and on WarChasers (W3I flags `0x1feb`: Fixed Player Settings and custom forces).

| In the lobby | Retail 1.29.2 |
|---|---|
| A guest's own row | race, team, colour and handicap popups enabled; the name is a plain field |
| Every other row, for a guest | disabled, open slots too |
| A human guest's row, for the host | only the name popup (open, close, kick); race, team, colour and handicap disabled |
| A computer on a free map, for the host | every popup, including handicap |
| A guest picks Orc, team 1, teal, 50% | the host sees each at once; Lock Teams (on by default) does not stop it |
| A colour another slot shows (a player's or a computer's) | refused without a message, for the guest and the host alike |
| Fixed Player Settings (WarChasers) | only human players can pick their own handicap. Colour is disabled for everyone |
| The Heroes (#1028, #1052) | the host can replace Computer (Easy) and change its race. Closed has no race arrow. Both show a plain 100% |
| Dungeon Denizens (#1010) | the host can pick the computer's race. Computer (Normal) and 100% have no arrow |
| Custom forces (WarChasers) | the team popup lists the forces; a force without an open slot is refused |
| A popup the player cannot change (#827) | a plain box without its arrow: the guest's own name, every other row and Open slot on a guest's screen, every row of a saved game's lobby |
| An Open or a Closed row (#930, 2026-12-13) | nobody picks for it, the host neither; on a free map (Booty Bay, Full Observers or not) only its name popup shows, on the host's screen and a guest's; under Fixed Player Settings (WarChasers) also the race, team, colour and handicap the map gives the slot, each a plain box |
| A computer under Fixed Player Settings (WarChasers, #927's and #930's pictures) | its race where the map makes it selectable; team, colour and handicap plain; the map's own computer (Dungeon Denizens) also a plain name (not matched yet: [#1028](https://github.com/saschb2b/open-work-work/issues/1028)) |

Retail's two instances need separate network namespaces: the LAN list always listens on UDP 6112, so setting
`netgameport` alone leaves the second instance with "Could not connect to the network". Each instance runs in its own
unprivileged namespace (`unshare -rn`, then a nested `unshare -n`), joined by a veth pair.

## How it works here

The host's lobby screen works out, per slot, what that slot's own player may change (`GameSetup_SlotPicks` in
`games/warcraft-3/menu/screens/game_setup.c`) and how many teams there are, and publishes both after the slots:

```
lobby_picks <teams> <picks of slot 0> <picks of slot 1> ...
```

Each `picks` is a `LOBBY_PICK_*` mask (`common/shared.h`): race `0x1`, team `0x2`, colour `0x4`, handicap `0x8`,
observe `0x10` ([observers](../games/warcraft-3/observers.md)), seat `0x20` ([moving between forces](#moving-between-forces)). A
free map gives the first four. Under Fixed Player Settings, distinguish the W3I Computer type from a host adding
a computer to a User slot. Only the former locks the name. Both lock the handicap. WarChasers' fifth row is map player 11
(`maptool -scenario`), whose W3I flags are 1. Its `config` calls `InitCustomPlayerSlots`, which explicitly enables
the race for player 11. For fixed maps the lobby reads literal `SetPlayerRaceSelectable(Player(n), true/false)`
calls in these two functions in call order. This covers World Editor output without executing JASS in the menu.
The lobby reads `war3map.j`, then `scripts\war3map.j` if absent. Folder browsing skips this read.
The reader skips branches and loops and stops at a top-level return. Otherwise even a call under `if false`
could undo a choice. Computed arguments and other helpers remain outside this reader (#1019).
Unspecified choices keep the W3I bit. W3I still supplies the initial race.
An open User row shows the choice once occupied. Test with `menu_lobby_fixed_cpu.*`.
The lobby's Random Races ([lobby options](../games/warcraft-3/lobby-options.md))
takes the race away from everyone. Custom forces keep the team, which the force decides.

Across 187 shipped 1.29.2 maps, 11 use fixed settings. Comparing `maptool -scenario` with
`mpqtool -mpq <map> cat war3map.j` gave 97 players. The eight disagreements were all five in WarChasers
(players 0, 1, 5, 6 and 11) and all three in TheDeathSheep, both version 18. The other nine maps use version 25
and agree for every player.

A guest's popups send its pick as a client command, `lobby_pick <race> <team> <color> <handicap>`, with its slot's
other choices as they are. The screen does not change until the server's `svc_lobby_setup` comes back.
`SV_LobbyPick` (`server/sv_lobby_picks.c`) refuses the pick, logs why and leaves the slot as it is when:

- the server is not in a lobby, or the sender has no human slot of its own;
- a changed field is not in the slot's `picks`;
- the race is not 0 to 4 (Random to Night Elf), the team is not below `teams`, or the colour is not one of the 24
  player colours;
- another playing slot shows the colour;
- the start countdown has locked the field: everything at Start, the race from line 2.

A disabled popup, and the team and colour buttons when disabled, hide their arrow (`GameSetup_UpdateArrow`), as do the
race popups under Random Races and an observer's race. Nobody picks for an Open or a Closed slot
(`GameSetup_ChoosesFor`: each player its own slot, the host also the computers'); its `picks` are published for whoever
takes it. Without Fixed Player Settings such a row hides its race, team, colour and handicap (`GameSetup_DrawSlotConfig`).
Every 1.29.2 map with Fixed Player Settings also has custom forces and none has forces alone, so retail cannot say which
of the two shows them; the code keys on Fixed Player Settings, which give the slot the race and colour it shows. The host's screen leaves a guest's choices to the guest. Its own colour button also skips the colours other slots
show. `svc_lobby_setup` carries `[byte teams]` after the countdown and each slot's `picks` byte after its handicap, so
a guest's screen enables the same popups the server will accept.

The host publishes `lobby_picks` when setting up the lobby. Changing a User slot to a computer or reopening it
sends only `lobby_slot`, so the mask must keep the handicap bit for a future human. `GameSetup_MayPick` checks
the current occupant for both the arrow and the command. Under fixed settings, Open and Closed allow neither
race nor handicap, and a computer can pick a race if the map permits it. Test with `menu_lobby_computer.*`
and `menu_lobby_fixed_cpu.*`.

## Tests

- `server_lobby_picks.a_guest_sets_its_own_slot_and_every_player_sees_it` and
  `server_lobby_picks.forbidden_picks_are_refused` (`make test-server-net`) run a UDP lobby with two guests and
  send `lobby_pick` through `SV_ParseClientMessage`.
- `menu_lobby_picks.a_guest_picks_for_its_own_slot_through_the_server` and
  `menu_lobby_picks.the_host_leaves_a_guests_choices_to_the_guest_and_publishes_them` (`make test-menu`) check
  which popups each side enables, what a guest's clicks send and what the host publishes for
  `Maps\Transport.w3m` and `Maps\FixedSettings.w3m`.
- `menu_lobby_arrows.*` (`make test-menu`) checks which arrows a guest, the host and a saved game's lobby show.
- `menu_lobby_open_rows.*` (`make test-menu`) checks that an Open or Closed row shows its name alone on a free map and
  plain picks under Fixed Player Settings.
- `menu_lobby_races.*` loads the same W3I with and without script overrides, checking the published masks,
  the computer's arrow and the host's race commands.
- `tools/lan_pair.py --guest native` has the first guest pick Orc, then another team (on a map's forces its own
  force, see below), on its own slot and checks that the host's lobby shows each (`client lobby slot N: ... race=orc
  team=...` in the host's log).

## A new player's colour and team

Retail (Adrenaline, the #572 run): the host on red, a joining guest got blue and Team 2; after the guest moved to teal,
a computer added in the fourth slot got the freed blue and Team 4. So a new player takes the first colour no playing
slot shows, and the team of the slot it takes (Team 2 and Team 4 are those slots' own; a "next free team" would have
given the computer Team 2).

Here an open slot shows a colour another player may have taken meanwhile (the host may pick it: an open slot holds
none). When a client takes an open slot, `SV_LobbyAssignClientToSlot` (`server/sv_lobby.c`) gives it
`SV_LobbyFreeColor`, the first colour `SV_LobbyColorHeld` does not find; the host's `GameSetup_SetSlotType` does the
same for a computer seated in an open or closed slot (`GameSetup_FreeColor`). A slot without `LOBBY_PICK_COLOR`
(Fixed Player Settings) keeps its map player's colour, and an observer row has none. Tests:
`server_lobby_join.*` (`make test-server-net`), `menu_lobby_join.*` (`make test-menu`).

## The team popup

PlayerSlot.fdf's `TeamButton` is a `BUTTON`, not a `POPUPMENU`, yet 1.29.2 opens a list of the teams under it
("Team 1", "Team 2", ..., then Observer where the player may watch). Here the button owns a menu made at run time: a
copy of the row's `NamePopupMenuMenu` named `TeamPopupMenuMenu`, set as the button's `Popup.MenuFrame`
(`GameSetup_SetupSlotRow`). The click runs `menu_game_setup_slot_team_menu <slot>` (`GameSetup_OpenTeamMenu`: fill
the rows, place the menu under the button, `UI_TogglePopup`); a row runs `menu_game_setup_slot_team <slot> <team>`
(`GameSetup_SetSlotTeam`), the team being the row's value (`LOBBY_TEAM_OBSERVER` for Observer). The menu library
shows a `BUTTON`'s menu while it is the active popup (`UI_UpdatePopupVisibility`). The list holds every team, a full
force too: picking one the server refuses changes nothing. Until #1204 the button stepped to the next team on each
click, which could not pick the player's own force while another had room.

## Moving between forces

Protocol 50 added the seat pick, protocol 66 `lobby_seat`. On a map with custom forces the lobby lists each force's slots under its name, and a slot's team is its force. The
host marks every slot there `LOBBY_PICK_SEAT` (`0x20`) with `LOBBY_PICK_TEAM`, and `lobby_picks` counts the forces as
the teams. A team popup row asks the server with `lobby_seat <team>`, from the host as well, since a move changes two
slots and the player's seat: the host is the server's client 0. `SV_LobbySeat` (`server/sv_lobby_picks.c`) checks
the player holds its slot, the slot has `LOBBY_PICK_SEAT`, the team is one of the lobby's (or the observers' with
`LOBBY_PICK_OBSERVE`), and that Start has not locked the lobby; a saved game's lobby has no picks, so nobody moves.
`SV_LobbyMoveSeat` then seats the player and opens its old slot:

- **another force**: its first open slot;
- **its own force**: the next open slot after its own, wrapping;
- Closed, computer and taken slots are never open; a force without one is refused.

The new slot keeps the race, colour and handicap the host set for it. A computer's and an open slot's team button
stay disabled: nobody is there to move. A move is its own command so that a `lobby_pick` of the slot's own team (a
race, a handicap, the same settings again, or a repeated setup) never moves anyone; a `lobby_pick` of another force
still moves as in protocol 50.

What retail showed (1.29.2, `tools/oww.py retail`, the host's own Team popup in a LAN lobby, 2026-12-13, #1204):

- WarChasers (The Heroes: four User slots; Dungeon Denizens: one computer): the popup lists Team 1 and Team 2.
  Team 1 (its own) moved the host 1->2->3->4->1; with slot 2 Closed, 1->3; with slot 4 a computer, 3->1. The new
  seat kept its fixed race and colour and the old one reopened. Team 2 was refused.
- Extreme Candy War 2004 (The Horde and The Alliance: five User slots and a computer each): Team 2 moved the host
  from slot 1 to 7, its first open slot; Team 2 again moved it to 8; with slot 1 Closed, Team 1 put it in slot 2.
- The Open rows' name popup is the host's slot-type menu (Open, Closed, the computers): there is no "move here"
  gesture on another row, and no arrows.

Not observed: a guest's own popup. The managed retail run cannot host a second retail client
(`kernel.apparmor_restrict_unprivileged_userns = 1` blocks the LAN namespace), so the guest side rests on the earlier
measurement (2026-12-12: a guest's other rows are disabled, its team popup lists the forces, a full force is refused)
and on the same rule holding for the host, which retail runs as any other player's pick. Also not measured: whether a
player's race and handicap travel with it to the new slot, and whether the host can move a computer to another force.

Tests: `server_lobby_seats.*` and `server_lobby_seat_cycle.*` (`make test-server-net`), `menu_lobby_seats.*` and
`menu_lobby_team_popup.*` (`make test-menu`), on `Maps\SlotList-forces.w3m`; `tools/lan_pair.py --guest native
--forces` hosts TFT's `(10)ExtremeCandyWar2004` and has the guest pick the other force, then that force again
(`client lobby slot N: occupied=1 ... team=M ... name="Guest1"` in the host's log), and `--map "(4)WarChasers.w3m"`
has the guest pick its own force, which moves it to the next open slot of The Heroes.

Under Full Observers or Referees the observers are a seat too, as in 1.29.2 on WarChasers (measured 2026-12-13, a
fixed-settings map): the observer rows follow the forces under GlobalStrings' `COLON_OBSERVERS` ("Observers:"),
whatever force the W3I's masks give their map players (`GameSetup_BuildLines`); a player's popup lists the forces,
then Observer, which moves it to the first open observer row, and that row's popup lists the forces again. The host
marks a force's slot `LOBBY_PICK_OBSERVE` as well, and an observer row `LOBBY_PICK_TEAM | LOBBY_PICK_SEAT |
LOBBY_PICK_OBSERVE`; the popup lists the forces and then Observer, and the server moves the player there as for a
force (`lobby_seat 255`). A free map's
observer row still offers nothing. Tests: `server_lobby_observer_seats.*` (`make test-server-net`) and
`menu_lobby_start.a_forces_map_*` (`make test-menu`).

### Clicking force and observer headers

Measured in 1.29.2 (`tools/oww.py retail`, 2026-12-17, issue #2766) on `(10)ExtremeCandyWar2004`, `(4)WarChasers`
(with and without Full Observers) and Single Player Custom Game (`(4)WarChasers`):

- Hovering a force header (`The Horde`, `The Alliance`, `The Heroes`, `Dungeon Denizens`) or `Observers:` over its
  text turns the gold label (`StandardLabelTextTemplate`) white (`FontHighlightColor 1.0 1.0 1.0 1.0`); empty space
  to the right of the text does not highlight or accept clicks.
- Clicking another force's header moves the player to that force's first open slot; clicking the player's own force
  header cycles to the next open slot in that force (wrapping around, skipping occupied, computer and closed slots).
- Under Full Observers, clicking `Observers:` moves the player to the first open observer row, clicking `Observers:`
  again cycles open observer rows, and clicking a force header returns to that force's first open slot.
- A full force (`Dungeon Denizens`, computer only) still highlights white on hover and refuses clicks silently. Start
  countdown locks moves (`Game starting in 5 ...`), and Lock Teams and Fixed Player Settings do not prevent clicking
  headers. Single-player Custom Game behaves the same way locally.

Here `GameSetup_DrawHeader` sizes each `CreateGameForce%u` `FT_TEXT` frame to its measured text width (clamped clear
of `TeamSetupScrollBar`), sets `menu_game_setup_force <team>` (`LOBBY_TEAM_OBSERVER` for the observer header) and
enables it while the local player holds a `LOBBY_PICK_SEAT` pick not locked by countdown or a saved lobby.
`UI_FrameText` draws hovered clickable `FT_TEXT` frames in `Font.HighlightColor`. Clicking calls
`GameSetup_SelectForce` -> `GameSetup_SetSlotTeam`, sending `lobby_seat <team>` in network lobbies or moving
`setup.local_slot` locally in single-player Custom Game (`GameSetup_MoveLocalSeat`). `SV_LobbyPickRefusal` skips the
free-map observer-rejoin colour check for `LOBBY_PICK_SEAT` slots so returning from an observer row whose colour
matches a playing slot still moves into the target force slot. Tests: `menu_lobby_force_header.*` (`make test-menu`),
`server_lobby_seat_cycle.*` and `server_lobby_observer_seats.*` (`make test-server-net`).

## Start

A LAN or Internet host's Start is refused with a box (red icon, OK) until the lobby can play, as 1.29.2's is
(measured 2026-12-13 on Booty Bay): with fewer than two rows a player or a computer holds, GlobalStrings'
`NEED_MORE_THAN_ONE` ("You must have an opponent in order to start the game."); with fewer than two of them off the
observers' team, `NEED_AT_LEAST_TWO`; on a map whose players pick their teams, with all of them on one team,
`NEED_MORE_TEAMS`. OK only closes the box and the lobby stays as it was. A single-player Custom Game starts with the
player alone, and a saved game's lobby seats whom its save holds. `GameSetup_StartRefusal`
(`games/warcraft-3/menu/screens/game_setup_start.c`) decides, `GameSetup_StartGame` asks it before the countdown, and
the lobby draws the box as one of its roots (`GameSetup_StartBox`). Not measured: whether 1.29.2 refuses a map whose
forces seat every player together (WarChasers and Azure Tower Defense each keep a computer force); here such a game
starts. Tests: `menu_lobby_start.*` (`make test-menu`).

## Kicking a displaced guest

In retail 1.29.2 a host kicks a joined guest by changing the guest's occupied slot (player or observer row) to
`Open`, `Closed`, or `Computer (Easy/Normal/Insane)` from its name popup; the guest is disconnected immediately and
remaining players see the updated slot.

Previously `SV_LobbySetSlot` (`server/sv_lobby.c`) only called `SV_LobbyClearClientAssignment(old.client)` when a
human slot changed type, leaving the guest connected with `lobby_slot == MAX_PLAYERS` and stranded on a dead lobby
screen (#2817). `SV_LobbySetSlot` now:

- refuses overwriting or hiding the listen server's own local loopback host client (`SV_LobbyIsLocalClient`),
  regardless of which slot the host occupies;
- writes the new slot state (keeping `LOBBY_SLOT_COMPUTER`, `LOBBY_SLOT_OPEN`, or `LOBBY_SLOT_CLOSED` and any
  observer team), clears the displaced guest's assignment, and drops the guest with `SV_DropClient` (sending
  `svc_disconnect` over the existing wire protocol without changing `BZ_PROTOCOL_VERSION`) followed by
  `SV_LobbyUpdateWaiting` so Start unblocks if the kicked guest was downloading the map;
- leaves non-displacing updates (occupied `LOBBY_SLOT_HUMAN` edits, seat moves via `SV_LobbyMoveSeat`, unoccupied
  slot edits, and countdown-locked calls) untouched.

On the client, `CL_ParseServerMessage` handles `svc_disconnect` via `CL_Disconnect(..., true)` -> `menu_disconnected`.
`UI_MenuDisconnected_f` (`games/warcraft-3/menu/menu_main.c`) routes kicked LAN guests to `lanJoinScreen` with
`LAN_ShowLobbyClosed` (which clears `connect` even if kicked mid-transition and shows a removal/cancellation notice)
and Internet guests (`GameSetup_IsLobbyGuest`) to `onlineBrowserScreen`. `GameSetup_SetSlotType`
(`games/warcraft-3/menu/screens/game_setup.c`) mirrors `GameSetup_UpdateSlotControlState` by refusing changes on
`setup.local_slot`, during the start countdown (`setup.starting`), or in a loaded-save lobby (`setload.name`).

Tests: `server_lobby_kick.*` (`make test-server-net`),
`client_drop.svc_disconnect_disconnects_client_and_stops_parsing` (`make test-core`), and `menu_lobby_kick.*`
(`make test-menu`).
