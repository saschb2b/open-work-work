- **Windows launcher stays responsive while checking for updates.** Startup now staggers controller, audio, update,
  and statistics initialization across frames, switches WinHTTP to asynchronous mode with immediate cancellation and
  per-user automatic proxy support, and bounds statistics shutdown so closing or refreshing the launcher never freezes.
