- **More of a map's orders and buff checks get the answers of 1.29.2.** Rain of Chaos and a few other spells take their
  script order, an arrow order works on a unit that fights hand to hand, and Kaboom! gives up at a place where another
  unit stands. `UnitCountBuffsEx` and `UnitRemoveBuffsEx` tell buffs apart by side and kind, and Heal and Healing Spray
  leave a buff to find.
- **A custom unit with several Phoenix Fires fires all of them.** Only the first one shot before.
