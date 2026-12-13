- **A script's spell order without a target answers as in 1.29.2.** `IssueImmediateOrder(unit, "slow")` and the other
  target spells now return true and stop the unit when the spell could be cast, and false before its research, on
  cooldown or without mana.
