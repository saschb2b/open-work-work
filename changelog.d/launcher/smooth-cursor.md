- **Hardware OS cursor and high-refresh-rate pacing in the launcher.** The launcher now bakes the Warcraft III menu
  cursor into a native hardware cursor (`SDL_CreateColorCursor`) and paces active frames to the monitor's native
  refresh rate instead of capping at 60 FPS, so the pointer moves as smoothly as on the desktop across 120–240 Hz
  screens (`docs/first-run-setup.md`).
