- **Recording the replay costs the host less.** The replay's two views of each player reuse what the player's own
  snapshot already worked out instead of asking the game everything again, so snapshots cost the server noticeably
  less CPU each tick; the replay file is the same.
