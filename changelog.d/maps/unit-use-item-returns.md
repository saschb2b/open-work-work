- **Scripts that use a hero's item get Warcraft III's answers.** `UnitUseItemPoint` answers false even when the item
  fires, and `UnitUseItem` answers true for an item that needs a target, as 1.29.2 does, so maps that check those
  answers take the same branch.
