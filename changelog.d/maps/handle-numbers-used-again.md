- **Random Farm TD no longer fades to black.** The map checks its version by a `GetHandleId` and expects the number
  1.29.2 gives there. A destroyed object's number now goes to the next object once nothing in the script names the old
  one, as in 1.29.2. Before, no number was ever used again.
