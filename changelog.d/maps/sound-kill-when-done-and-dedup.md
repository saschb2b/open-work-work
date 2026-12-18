- **Scripted `KillSoundWhenDone` and same-frame 2D sound deduplication now match 1.29.2.** Calling
  `KillSoundWhenDone` on a started sound lets the audio finish while immediately ending `GetSoundIsPlaying` and
  preventing restarts, and same-frame file deduplication and active-handle repeat refusal now apply across label,
  looping, and mixed-case 2D sounds as well as raw one-shots.
