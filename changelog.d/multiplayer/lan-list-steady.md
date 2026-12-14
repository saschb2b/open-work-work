- **A game on the LAN list stays listed while its host is up.** The list asked for games on every frame instead of
  every two seconds, and a host that took a moment to answer dropped off and came back, so Join Game could find its
  row gone; Join now joins only the game still listed and selected, and says so otherwise.
