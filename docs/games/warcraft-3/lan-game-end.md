# The end of a LAN game

How the host and its guests get from a finished game back to their menus, and what used to leave them on a black
screen ([#3240](https://github.com/saschb2b/open-work-work/issues/3240)). The [score screen](score-screen.md) and the
[quit buttons](jass-dialogs.md#events-and-saveload) have their own pages.

## Who leaves when

| Action | Result |
|---|---|
| OK on the score screen, host | the session ends: the host goes to its menu, every guest gets the disconnect notice |
| OK on the score screen, guest | that guest leaves (`G_PlayerQuitGuest`, `SESSION_LEAVE_CLIENT`), the others keep their scores |
| Quit Mission, or OK on its own score screen, by a host whose guests still play | the game goes on at a guest's machine ([host transfer](../../architecture/host-migration.md)); when none can take it over, a second quit ends it for all |
| nobody clicks | everyone keeps the score screen |
| a next level (`SetNextLevel`, `ChangeLevel`) | the host loads it alone, the guests get the disconnect notice |
| the host's machine hangs or its process dies | after 10 seconds (`CL_TIMEOUT_MSEC`) a guest's machine goes on from its last copy of the game; without a copy, or once the game is over, each guest leaves |

Up to 0.21.0 the first OK of any player ended the score screen for all of them.

## What left a black screen

OK fades the machine to black and keeps it black until the host ends the session, so anything that holds or loses that
answer is seen as a black screen.

- **The exit waited for the replay.** Every guest fetches the host's replay behind its score screen, and the host's exit
  was held for as long as any bytes moved. Measured with two guests who pressed OK at once:

  | Replay | Link | Black on all three machines |
  |---|---|---|
  | 3.3 MB, a 60 s game | 10 ms round trip, 0.5 % loss | 6 s |
  | 8.5 MB, a 3 min game | 30 ms round trip, 1 % loss | 27 s |

  The time grows with the length of the game. It is 2 seconds at most now
  ([the host's copy](../../architecture/replays.md#the-hosts-copy-on-the-guest)).
- **A dialog behind the scores took the input.** In a multiplayer game the map's script runs on behind the score screen.
  A dialog it opens then is a window under the presentation, which isn't drawn. As the topmost modal window it took the
  mouse and keyboard all the same, so OK was dead and only Alt+F4 got out. `CL_WindowModal` passes over windows that a
  presentation hides.
- **The next level was missing.** `ChangeLevel` did nothing when it couldn't find its map, but the victory dialog that had
  called it was gone, so the host sat behind the map's black fade. `G_LeaveForLevel` logs `there is no map NAME` and ends
  the game as `EndGame` does, with the same `doScoreScreen`. What 1.29.2 does there is not measured.
- **One lost packet.** The score screen, a guest's OK and the host's goodbye were each sent once
  ([the end of a game over a lossy link](../../architecture/lossy-start.md#the-end-of-a-game)).

## Tests

- `oww test wc3-engine`: `wc3_score_guest_leaves.*`, `wc3_change_level_missing.*`
- `oww test core 'client_window_scores.*'`: the hidden dialog
- `make test-server-net`: `test_server_client_local_replay.c`, how long an exit waits
- `make test-wc3-map-launch`: `process_map_launch.lan_end_survives_the_loss_of_any_one_packet`
