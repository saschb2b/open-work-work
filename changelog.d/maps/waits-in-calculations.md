- **Custom maps can wait in the middle of a calculation.** A script that waits in a function called by `set x = f()`,
  `return f()` or `if a and f()` stopped there for good, along with everything that had called it. It now goes on after
  the wait with the right value, as in 1.29.2, and a saved game keeps its place.
- **Messages and effects meant for one player reach only that player.** Many maps leave a function early for everyone but
  one player. Depending on how the map called it, nobody or everybody saw the rest.
