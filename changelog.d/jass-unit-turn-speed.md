- **Map scripts can change how fast a unit turns.** `SetUnitTurnSpeed` had no effect and the turn speed getters
  returned 0, so cinematics that slow or speed up a unit's turning played at the normal speed and maps that tell
  buildings apart by their default turn speed (Skibi's Castle TD) never matched. `GetUnitDefaultMoveSpeed` now
  returns the unit type's speed instead of a speed a script had set. Saves from earlier versions do not load.
