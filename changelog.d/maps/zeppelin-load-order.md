- **A map script can load and unload a Goblin Zeppelin.**
  `IssueTargetOrder(zeppelin, "load", unit)` flies the Zeppelin to the unit and takes it in, and `"unload"` lets a
  carried unit out, with the order events of 1.29.2; both orders did nothing before.
