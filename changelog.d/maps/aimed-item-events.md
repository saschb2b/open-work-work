- **Triggers see an item used on a unit or at a point as in 1.29.2.** The spell and item events all read the slot's order,
  the charge goes after the last spell event, and an order given at the spell's effect ends the use and keeps the charge.
  `UnitUseItem` on an item that needs a target stops the Hero, and answers false when they cannot pay the mana.
