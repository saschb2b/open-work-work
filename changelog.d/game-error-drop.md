- **A game error now ends the game cleanly instead of carrying on.** When the game refuses a save it cannot restore,
  a map it cannot read or a record it has run out of, you go back to the menu with a "Game Error" message, as in
  Quake 2. Before, the game printed the error and played on in a broken state, or quit outright when it ran out of
  records ([runtime: errors](docs/architecture/runtime.md#errors)).
