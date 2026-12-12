- **Map scripts can fire a single arrow at a target, and Incinerate Arrow's button works.**
  `IssueTargetOrder(u, "blackarrow", t)`, `"flamingarrowstarg"`, `"incineratearrow"` and `"poisonarrowstarg"` now
  attack once with the arrow instead of being refused, and clicking any arrow fires "a unit is issued a target order"
  triggers. Clicking Incinerate Arrow used to do nothing; Poison Arrows now autocasts and costs mana per shot like
  Searing Arrows, as in the game's data.
