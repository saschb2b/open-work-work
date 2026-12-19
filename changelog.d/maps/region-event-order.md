- **Overlapping regions answer in the original order.** Where regions overlap, the trigger of the region that was added
  last runs first, and one trigger handles all units of the moment before the next one starts. Custom maps that pass
  units from region to region count on it.
- **`GetFilterUnit` is empty outside a filter.** It gave a trigger's unit where the original gives none.
