- **Custom map scripts now continue past SetPlayerUnitsOwner.**
  Existing units keep their owners, as in the 1.29.2 tests. A direct SetUnitOwner still transfers a unit
  and runs its ownership triggers.
