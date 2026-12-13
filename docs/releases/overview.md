# Release Notes

The players' notes of each release, which each GitHub release opens with (`tools/release_notes.py`, called by
`.github/workflows/release.yml`). A release without its own page gets its `CHANGELOG.md` section instead. The
layout follows Cyberworld Endless's release notes.

## How a release's notes are written

- The page is `docs/releases/<tag>.md`. Its `# Open Work Work X.Y.Z` line is the documentation site's title; the
  release drops it and takes its title from the workflow.
- It opens with one picture of the game (the first entry may share it), then a short title line
  (`<h2 align="center">`) and one paragraph of the release's news: what changed for the player, nothing else.
  No "the Nth release".
- Right under that paragraph, one line pointing to GitHub's issues, and, when `BZ_PROTOCOL_VERSION` changed since
  the last release, that every player in a LAN game needs the new one.
- Every `CHANGELOG.md` entry of the release is shown, a `###` each, grouped into player-facing sections with an
  emoji (Start playing, LAN, Custom maps, Big games, Looks, Updates, Fixes). An entry with something to see has its
  own picture; a fix with nothing on screen goes under Fixes with its text only.
- Pictures are whole frames of the game from real runs (the pull request's own shots, or a scripted run:
  [scene workflow](../rendering-scene-workflow.md)), never a sprite cropped out. Look at every picture before the
  tag: the alt text says what is really in it, counters included.
- Pictures live in `docs/images/<tag>/` and are named by paths relative to the page (`../images/vX.Y.Z/...`).
  `tools/release_notes.py` rewrites them to the tag's raw files and links to other pages to the tag's blob view.
- The words are the CHANGELOG's: short, for players who know Warcraft III, never explaining the original's own
  mechanics.
- The title line and the `###` headings are also the launcher's What's New: `tools/update_manifest.py` writes them
  into `update.json` as plain text ([updates](../updates.md#whats-new)), so each heading has to read on its own.

## The releases

- [Open Work Work 0.10.0](v0.10.0.md): Observers and saves for LAN games, custom campaigns, and play in your browser.
- [Open Work Work 0.9.0](v0.9.0.md): Watch your replays, Advanced Options that play, and spells with a cast point.
- [Open Work Work 0.8.0](v0.8.0.md): Korean and Chinese maps you can read, timers and scoreboards as in 1.29.2, and an AI-assisted map editor.
- [Open Work Work 0.7.1](v0.7.1.md): macOS (Apple Silicon) releases, RecompLauncher Easy Setup verification, and Steam Deck LAN polish.
- [Open Work Work 0.7.0](v0.7.0.md): macOS (Apple Silicon) releases, RecompLauncher Easy Setup verification, and Steam Deck LAN polish (unpublished tag; superseded by 0.7.1).
- [Open Work Work 0.6.0](v0.6.0.md): A Modern widescreen HUD, 52–120% higher default FPS, and over 50% lower multiplayer traffic.
- [Open Work Work 0.5.0](v0.5.0.md): A redesigned launcher, Warcraft III 1.29.2 parity, and Reforged-era custom maps.
- [Open Work Work 0.4.1](v0.4.1.md): Footmen Frenzy runs smoothly, and selection works as in Warcraft III.
- [Open Work Work 0.4.0](v0.4.0.md): Internet play, computer opponents that fight back, and battles as in Warcraft III.
- [Open Work Work 0.3.0](v0.3.0.md): A map editor to try, a new launcher, and custom maps that play.
- [Open Work Work 0.2.0](v0.2.0.md): One file to start, on Windows, Linux and the Steam Deck.
- [Open Work Work 0.1.0](v0.1.0.md): Your Warcraft III, on Linux, Windows and the Steam Deck.
