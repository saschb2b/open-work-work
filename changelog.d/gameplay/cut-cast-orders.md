- **Ordering a spell twice no longer starts it over.** A second click on the spell a unit is already casting is ignored, as
  in 1.29.2, where it used to restart the cast. In custom maps, an order that interrupts a cast now raises the "stops
  casting" event before the order's own, with the spell's order still current.
