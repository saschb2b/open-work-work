- **A guest's save code no longer empties the host's.**
  Maps that write each player's save code under `GetLocalPlayer()` keep the host's code in the host's file instead of
  clearing it when a guest's turn comes.
