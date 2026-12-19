- **A script's `move`, `attack`, `harvest` or `repair` without a target stops the unit, as in 1.29.2.** The order was
  refused and the unit went on with what it did. Its order event fires too, so triggers that wait for it run.
- **Orders by number that have no name now work**: 851970 (attack), 851988 (follow), 851973, 851987 and the rest of the
  order table. Cancelling a unit, research or upgrade raises its order event.
- **A script's `replenishlifeoff` no longer casts Replenish Life**, and a Wisp answers `renewon` instead of `repairon`.
- **A script's `autoharvestgold` and `autoharvestlumber` look 2000 around the worker, for what its player sees.** A
  worker with no mine or tree near stands still instead of crossing the map.
