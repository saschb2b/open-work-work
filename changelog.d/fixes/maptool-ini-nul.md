- **maptool no longer reads past World Editor's string and data tables.** Its `-scenario` and `-jassgen` runs now end
  each table with a terminator before parsing it, and an empty map search sorts nothing instead of handing `qsort` a
  missing list.
