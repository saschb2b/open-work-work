- **Large armies settle cleanly around rally and move points.** Armies of 64–500+ units ordered to one point now
  propagate arrival outward in O(1) with hysteresis instead of orbiting indefinitely and triggering detour A* storms;
  plain Move and rally orders park outer rings at ease, while Attack-Move stays alert for enemies and re-engages
  immediately when combat starts or gaps open (docs/games/warcraft-3/move-crowd-arrival.md).
