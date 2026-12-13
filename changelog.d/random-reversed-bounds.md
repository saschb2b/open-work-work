- **Map scripts that ask for a random number between reversed bounds get retail's result.** `GetRandomInt(10,0)` now
  gives a value from 10 to 20 and uses up one draw, as in 1.29.2, so later random choices in such maps match the
  original's.
