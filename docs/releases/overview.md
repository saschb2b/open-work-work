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
- Then the page follows the version's `CHANGELOG.md` section, whose `### ` headings are its areas
  (`changelog.d/README.md`), in three parts, so a release of a hundred changes still reads in a minute:
    - **`## ✨ Highlights`**: the section's `### Highlights` entries, 8 to 12, each a `###` with its lead sentence,
      its own picture and its text.
    - **`## 🧭 Everything else`**: one folded block per area, its title and entry count in the summary, each entry
      one line, its lead sentence without the bold. Most of these bring the game closer to 1.29.2; one sentence
      above the blocks says so and links the [parity report](https://saschb2b.github.io/open-work-work/parity/).
    - **`## 🔧 Fixes`**: the Fixes area as plain lines, not folded.
- Only the Highlights are `###` headings. The launcher pairs each with its paragraph, gives each folded block
  a topic of its own and collects the final bullets under Fixes. A folded block
  is HTML that GitHub and the site both render; keep the blank lines, which let Markdown work inside it:

  ```html
  <details markdown>
  <summary><b>Computer players and creeps</b> (11)</summary>

  - A computer's new units gather at its town, as in 1.29.2.
  - Computer guards return to their posts as in 1.29.2.

  </details>
  ```
- Pictures are whole frames of the game from real runs (the pull request's own shots, or a scripted run:
  [scene workflow](../rendering-scene-workflow.md)), never a sprite cropped out. Look at every picture before the
  tag: the alt text says what is really in it, counters included.
- Pictures live in `docs/images/<tag>/` and are named by paths relative to the page (`../images/vX.Y.Z/...`).
  `tools/release_notes.py` rewrites them to the tag's raw files and links to other pages to the tag's blob view.
  On the site a page is one folder deeper than its source, and MkDocs leaves the paths of raw HTML as they are, so
  `tools/mkdocs_raw_paths.py` corrects them. The strict docs build fails on a picture that is missing.
- The words are the CHANGELOG's: short, for players who know Warcraft III, never explaining the original's own
  mechanics.
- Write the title and each highlight heading to stand alone. Older launchers read just those lines from
  [the feed](../updates.md#whats-new). The installed launcher also shows the first local `.jpg` in each
  highlight. If the first highlight has no picture, it uses the opening picture.
- Keep a highlight to about 450 characters under a heading of one line, 350 under one of two. The launcher at
  1280 × 720 has no room for the picture beside a longer text and leaves it out, as it did for four of 0.24.0's ten
  before they were cut.
- Pages before 0.11.0 show every entry as a `###` with its picture; they stay as published.

## The releases

- [Open Work Work 0.24.0](v0.24.0.md) covers LAN games that go on without their host, automatic saves, faster multiplayer starts, LAN games of another version, replays by double click, whom units and creeps attack, the computers' spells and items, buildings in the fog, pictures on the ground and Blight.
- [Open Work Work 0.23.0](v0.23.0.md) covers the computer opponents Hard and Master, armies that set out together, the replay search, whose chat you see, building sites, scoreboards, closing scenes for every player and LAN orders on a weak link.
- [Open Work Work 0.22.0](v0.22.0.md) covers computer armies that fight as one, allies' plans, health bars by side, army and item keys, the new Options pages, Zeppelins, Blight, Random Farm TD and game files copied over the network.
- [Open Work Work 0.21.1](v0.21.1.md) fixes creep camps and their opening spells, the end of LAN games, revive buttons on full command cards, custom Hero skills, walking buildings and old key bindings.
- [Open Work Work 0.21.0](v0.21.0.md) covers lightning, splashes and shadows in water, flat model parts that face the camera, summons, and rescues, corpses and animations in custom maps.
- [Open Work Work 0.20.0](v0.20.0.md) covers towers that aim, clicks on items and behind trees, LAN games over a VPN, a forgiving map search, Frozen Throne models and custom-map orders.
- [Open Work Work 0.19.1](v0.19.1.md) fixes rally points during building upgrades, custom-map ending cinematics, multiplayer quit dialogs, custom object overrides, custom unit skills and consecutive script handle IDs.
- [Open Work Work 0.19.0](v0.19.0.md) adds PortMaster support and improves bridge targeting, custom Heroes, large armies and launcher audio.
- [Open Work Work 0.18.0](v0.18.0.md) covers Spell Books, building selling, active item abilities, Engineering Upgrade swaps, 3D portraits, shop ordering, lobby headers and chat, flying builders and a responsive Windows launcher.
- [Open Work Work 0.17.2](v0.17.2.md) covers multi-building upgrades and shops, custom hotkeys, Shift-queued builds, Hero skills and Scroll of Town Portal.
- [Open Work Work 0.17.1](v0.17.1.md) fixes the Windows update that stopped at `4.jpg`.
- [Open Work Work 0.17.0](v0.17.0.md) covers controller aiming, tower defense, Linux HDR and following editor changes.
- [Open Work Work 0.16.0](v0.16.0.md) covers Hero inventories, shared building orders and tower defense.
- [Open Work Work 0.15.0](v0.15.0.md) covers ten-passenger ships, computer replays and shopping.
- [Open Work Work 0.14.0](v0.14.0.md) covers the block Trigger Editor, group selection and the classic Hero display.
- [Open Work Work 0.13.0](v0.13.0.md) covers per-ability Quick Cast, widescreen menus and larger custom inventories.
- [Open Work Work 0.12.0](v0.12.0.md): Campaign missions with a friend from the campaign screen, map search, and Online Maps previews.
- [Open Work Work 0.11.0](v0.11.0.md): Campaign missions together on LAN, rejoin after a dropped connection, and a hotkey editor.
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
