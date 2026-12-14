- **Large custom maps spend less time on each game tick.** Reading a unit's ability list cleared a whole buffer for
  every entry, many times per unit per tick; on DotA 6.83c that took 8–10% of the game's own work, now 3–4%.
