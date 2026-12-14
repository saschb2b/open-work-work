- **A map script can unload a whole Goblin Zeppelin at a point.**
  `IssuePointOrder(zeppelin, "unloadall", x, y)` flies the Zeppelin there and lets its units out one by one, with
  the order events of 1.29.2; the order did nothing before.
