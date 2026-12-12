- **Map scripts can switch toggles on and off by order, and toggle clicks count as orders.**
  `IssueImmediateOrder(u, "immolation")` and `"unimmolation"`, `"defend"`/`"undefend"`, `"magicdefense"`, and the
  arrows' `"flamingarrows"`, `"blackarrowon"`, `"incineratearrowon"` and `"poisonarrows"` now turn their ability on
  or off instead of being refused; an order that finds it that way already leaves it so. Clicking a toggle or
  right-clicking an autocast fires "a unit is issued an order" triggers with the matching on or off order.
