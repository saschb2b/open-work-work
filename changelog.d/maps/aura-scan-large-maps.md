- **Large maps spend less time looking for auras every tick.**
  Each tick the game looked through every object on the map for heroes and units with auras, trees and crates
  included, and cleared room for 32,768 objects whatever the map held. It now skips objects that cannot carry an
  aura and clears only what the map uses, which on DotA 6.83c was most of that scan's cost.
