- **Spells cast in a very crowded game no longer crash it.** With every entity slot in use, Flame Strike, Dark
  Portal, Inferno, Rain of Chaos, Flare, Far Sight, Chemical Rage and Metamorphosis, Incinerate's explosion, a
  delayed `UnitDamagePoint` and a Reincarnation or Ankh used to crash the game; now the effect is skipped and logged,
  a morph does not start without the timer that ends it, and a hero that cannot be brought back dies as usual and
  can be revived at an altar.
