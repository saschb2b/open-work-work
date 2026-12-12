- **Maps that spin the camera round a point no longer stop their own triggers.** `SetCameraRotateMode` was missing,
  so a trigger that called it ended there: Angel Arena Allstars' duel never announced its fighters or started its
  timer. The camera now turns round the point as the map asks.
