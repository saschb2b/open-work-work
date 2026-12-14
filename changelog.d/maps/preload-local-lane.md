- **A map's Preload file holds only the host's own lines.**
  Save-code maps and scripts that write a file per player through `GetLocalPlayer()` no longer fill the host's file
  with every player's lines.
