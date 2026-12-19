- **Maps hear where a player sends units.** A map's triggers were never told of a right click on the ground, a click on
  the minimap or the Move button, and read the units' current order as none. They now get the order and the clicked
  point as in the original game, so maps that react to such clicks work.
- **Move and Patrol follow a unit you click.** After pressing Move or Patrol, a click on a unit sent yours to the ground
  behind it. They now follow it, and a Patrol given with Shift waits its turn.
