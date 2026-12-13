- **A unit that has finished its order reports no order to map scripts, as in Warcraft III.** `GetUnitCurrentOrder`
  now reads 0 once a unit stands idle after a move, a repair or a build, so maps that look for idle units find them.
