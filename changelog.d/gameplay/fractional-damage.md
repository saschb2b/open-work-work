- **Damage keeps its fractions, as in 1.29.2.** Armor-reduced hits and reduced spell damage no longer drop the part
  after the point (a Footman's 12 against 2 armor lands 10.7, Thunder Clap on a Hero 45.5), so units die on the hit
  that adds up to their life, and `GetEventDamage` answers the fraction too.
