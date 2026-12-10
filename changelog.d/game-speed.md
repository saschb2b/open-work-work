- **Game speed now scales the simulation as in Warcraft III 1.29.2.** Slow (0.6x), Normal (0.8x), and Fast (1.0x)
  from the lobby slider, `sv_game_speed`, and JASS `SetGameSpeed` (honoring `MAP_LOCK_SPEED`) now pace simulation ticks
  and client interpolation immediately.
