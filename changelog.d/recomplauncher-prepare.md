- **RecompLauncher setup step verifies Warcraft III archives before first Play.** Easy Setup now runs a windowless
  `-prepare` step (`docs/recomplauncher.md`) that checks every classic MPQ archive end-to-end, flags Reforged,
  truncated, missing-locale, or corrupt folders directly in the picker, pre-creates the `Maps` and `saves` folders, and
  ships `recomplauncher.json` in the Windows zip and Linux tarball as well as the AppImage.
