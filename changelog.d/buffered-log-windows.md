- **The game no longer hitches on Windows when it writes to its log.** Every line in the log cost the game a pause
  while it was written, one character at a time; a warning repeated every game tick made units stutter. The log is
  now written in blocks, at most a tenth of a second behind, and what the game wrote before a crash still reaches
  the file.
