- **A map's script can aim Flame Strike at a unit.** `IssueTargetOrder` with a spell that takes a point now casts it
  where the unit stands, as in 1.29.2. It was refused, so traps and bosses that cast such spells did nothing.
- **Scripted spells ask for the right target.** Frenzy and Replenish need none, Dark Conversion takes villagers only,
  and Devour leaves creeps above level 5 alone, whoever owns them.
