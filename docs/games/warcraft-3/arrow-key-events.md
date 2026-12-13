# Arrow key events

`TriggerRegisterPlayerEvent` with `EVENT_PLAYER_ARROW_LEFT_DOWN` to `EVENT_PLAYER_ARROW_UP_UP` (common.j 261 to 268)
fires when the player presses or releases an arrow key, besides the camera scrolling it does. Maps are steered by them:
Troll And Elves' host picks a map with left and right, racing, snake and maze maps move units (issue #865).

## Measured in 1.29.2

The probe `tools/parity/probes/arrow-keys.j` registers all eight events for Player 1 and logs each with the game time;
its driver `tools/parity/probes/arrow-keys-driver.py` presses the keys through XTest on the run's own display.

| Input | Events |
|---|---|
| Tap (0.2 s) of each key | its DOWN, then its UP 0.2 s later |
| Left held 2 s | one LEFT_DOWN, LEFT_UP 2 s later: no event while it is held |
| Right pressed five times 0.1 s apart without a release, then released | one RIGHT_DOWN, one RIGHT_UP: a repeated key-down fires nothing |
| Left and Up pressed in an open chat box (Enter, keys, Escape) | none |
| Down after the chat box closed | DOWN_DOWN, DOWN_UP |

Game time ran with real time at the probe's speed: each event came at the game second its key was pressed.

```bash
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -script "$D/Maps/(4)LostTemple.w3m" -data "$D/War3.mpq" -data "$D/War3x.mpq" \
    -j tools/parity/probes/arrow-keys.j -save arrow-keys.w3x
python3 tools/oww.py retail arrow-keys.w3x --result arrow-keys.txt --fullscreen --timeout 300 \
    --driver "python3 $PWD/tools/parity/probes/arrow-keys-driver.py"
grep -o 'PR [^"]*' build/retail/arrow-keys.txt
```

`ARROW_SHOTS=DIR` makes the driver save a frame before, during and after the chat box, and the probe's running log.

## How it is done here

- **Client.** The arrow keys are bound to `+camwest`, `+cameast`, `+camnorth` and `+camsouth` (`config.cfg`). Each
  of those tells the game of a change as `camera key <west|east|north|south> <1|0>` (`IN_CamKey` in
  `client/cl_input.c`), once per change: a second key on the same direction adds nothing, and the client drops SDL's
  key repeats in the game before any bind runs. Keys typed into the chat box go to the chat box, never to a bind, so
  they fire nothing, as in 1.29.2. A rebound camera key fires the event of its direction.
- **Game.** `CMD_Camera`'s `key` word goes to `G_CameraKeyCommand` (`games/warcraft-3/game/g_arrow_keys.c`), which
  publishes the direction's DOWN or UP event for that player with `gameEvent_t.player` set, so it reaches that player's
  triggers only and `GetTriggerPlayer()` is the player who pressed.
- **Not measured:** whether 1.29.2 fires the events while a cinematic or the game menu has the keys, and the events'
  order against a click in the same frame.

Tests: `wc3_arrow_key_events.*` (`t_arrow_key_events.c`), `client_input.camera_keys_tell_the_game_each_press_and_release`.
