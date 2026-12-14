- **Units walk round standing units again instead of waiting at them.** A unit on a move order that bumped into a
  standing unit could stop and wait there for seconds; it now steps round it, as in Warcraft III. Units a map
  script places with `SetUnitX`/`SetUnitY` also stay exactly where the script put them, even on top of other units,
  instead of being pushed apart a moment later.
