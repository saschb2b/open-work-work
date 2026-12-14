- **Map scripts can tell whether a sound is still playing.**
  `GetSoundIsPlaying` is true while a started sound runs and false once it ends or is stopped, as in 1.29.2, so
  maps that wait for a sound to finish wait for it.
