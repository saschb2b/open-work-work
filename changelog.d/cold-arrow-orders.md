- **Map scripts can order Cold Arrows, and its button fires one arrow.** `IssueImmediateOrder(u, "coldarrows")` and
  `"uncoldarrows"` turn the autocast on and off, and `IssueTargetOrder(u, "coldarrowstarg", t)` fires one cold arrow,
  by name or id, for the hero, creep and Sea Witch versions alike, instead of being refused. Clicking or
  right-clicking Cold Arrows now fires "a unit is issued an order" triggers, and its button opens target mode like the
  other arrows.
