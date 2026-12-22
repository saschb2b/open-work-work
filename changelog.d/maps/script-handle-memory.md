- **A long game on a busy custom map no longer uses more and more memory.** Each time a map's script asked for a unit,
  a player or a group, a small record stayed behind until the game ended. A script that does this all the time grew
  the game by 2 MB for every second of game time. Now its size stays the same, however long you play.
