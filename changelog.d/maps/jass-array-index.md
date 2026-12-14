- **Map scripts that fill large arrays no longer stall the game.**
  Reading or writing one array element walked every element written before it, so DotA 6.83c's terrain scan
  in its first second took up to a quarter of a second a tick. Each element is now found in one step.
