- **No more launcher startup freeze from the automatic update check on Windows.** The launcher now defers the
  background update check until after its first frame, controller scan and audio setup finish, moves install-folder
  writability checks off the main thread, and reuses one HTTPS session across redirect hops while enforcing the
  10-second total timeout on Windows.
