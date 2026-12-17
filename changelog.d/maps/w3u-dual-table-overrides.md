- **Building-derived custom units now obey `Is a Building = False` (`ubdg=0`) and other RoC/TFT object edits.**
  Custom units based on TFT buildings (such as Graveyard-based units in Lego Wars) now move and behave as regular
  units when `ubdg=0`, builders can still construct them when listed in `Builds`, and dual-table unit overrides like
  projectile launch offsets (`ulpx`/`ulpy`/`ulpz`) now apply in both Reign of Chaos and The Frozen Throne.
