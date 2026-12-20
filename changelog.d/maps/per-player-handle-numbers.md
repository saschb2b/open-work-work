- **A camera location takes one handle number, as in 1.29.2.** `GetCameraTargetPositionLoc` and a location or rect made
  from a camera coordinate took one number per player, so every later `GetHandleId` was off by up to 15 for each call.
