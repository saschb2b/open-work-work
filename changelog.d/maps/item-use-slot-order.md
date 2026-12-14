- **Using an item issues its inventory slot's order, as in 1.29.2.** A map's issued-order triggers now see
  `useslot1` to `useslot6` (852008 and on) as a point, target or immediate order, and `GetUnitCurrentOrder` reads it
  until the item's effect.
