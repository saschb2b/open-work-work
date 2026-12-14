- **A repeating timer reports its full time when it fires.**
  Inside a periodic timer's callback, `TimerGetElapsed` reads the timer's timeout, as in 1.29.2, instead of 0.
