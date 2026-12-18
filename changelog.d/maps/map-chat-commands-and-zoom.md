- **Map chat commands like `-tip off` and `-zoom` now work reliably in custom maps.** Chat triggers with empty
  exact-match patterns (`""`, World Editor's default) now fire on every message, multiple matching triggers keep their
  own `GetEventPlayerChatString*` values across actions and waits, raw chat text preserves spaces, quotes, `//`, and
  trailing words, and zero-duration `SetCameraField` updates read back immediately in `GetCameraField`
  ([docs/games/warcraft-3/chat.md](docs/games/warcraft-3/chat.md)).
