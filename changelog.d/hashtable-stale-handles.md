- **A map script that keeps a removed unit in a hashtable no longer reaches the unit that took its place.** Loading
  a removed unit, item or destructable back from a hashtable gives the removed object, as in Warcraft III 1.29.2, so
  removing or moving it again leaves alone the unit created after it, also after a save is loaded.
