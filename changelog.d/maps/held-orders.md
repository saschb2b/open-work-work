- **Orders to stunned and paused units.** A script's order to a stunned unit now waits for the stun to end and is
  carried out then, as in 1.29.2; before, walks and spells were lost and the rest happened at once. A paused unit
  refuses every order but "stop", which comes after the unpause, and goes on with its own order. Both read order 851973.
