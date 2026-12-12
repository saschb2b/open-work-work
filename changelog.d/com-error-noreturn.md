- **Errors now stop what they are about instead of running on.** A broken server message or a map the game cannot
  read drops you back to the menu's disconnect screen and ends the local game, as in Quake 2, and a fatal error ends
  the game with a failure status; before, the game printed the error and went on with the state it had just refused,
  which could crash later ([runtime: errors](docs/architecture/runtime.md#errors)).
