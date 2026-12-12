- **Map scripts can order every stock spell by name, and casting from the command card counts as an order.**
  `IssueImmediateOrder(u, "berserk")`, `"slow"`, `"heal"`, `"cloudoffog"` and some 150 other stock spell orders cast
  their spell instead of being refused. Clicking a spell now fires "a unit is issued an order" triggers before the
  cast, with the spell's order, target and point, so maps that catch a cast by its order see clicks too.
