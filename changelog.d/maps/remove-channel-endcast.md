- **Removing a channelling hero fires its spell end.** A script that removes a hero mid-channel (Blizzard, Life Drain,
  Tranquility and the like) now runs its "stops casting an ability" triggers before RemoveUnit returns, as 1.29.2 does.
