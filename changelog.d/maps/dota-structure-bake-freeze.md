- **DotA stalls less when its set-up places and removes buildings.**
  At 1:15 DotA 6.83c creates and removes 34 structures in one tick. Each one rebuilt the whole map's pathing tables,
  which froze the game for a twentieth of a second or more. The tables are now rebuilt once, when pathing next needs
  them, and each building change looks at the map's objects once instead of several times.
