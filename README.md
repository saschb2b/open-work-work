# Open Work Work

Open Work Work is an open-source reimplementation of the Warcraft III engine in C. It plays **Reign of Chaos** and
**The Frozen Throne** (campaigns, skirmish, custom maps and LAN) from your own copy of the game, on Linux, Windows,
the Steam Deck and other handhelds.

[![CI](https://github.com/saschb2b/open-work-work/actions/workflows/ci.yml/badge.svg?branch=dev)](https://github.com/saschb2b/open-work-work/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

<p align="center">
  <img src="docs/images/oww-tft-main-menu.jpg" width="49%" alt="The Frozen Throne main menu" />
  <img src="docs/images/oww-lost-temple.jpg" width="49%" alt="A skirmish on Lost Temple" />
</p>

No game data ships with it: the engine reads the original MPQ archives from a Warcraft III installation you own.
Open Work Work is not affiliated with Blizzard Entertainment. It is a Warcraft III–only fork of
[OpenRealm](https://github.com/corepunch/open-realm), whose authors wrote the engine.

## Compared with the original

The reference is Warcraft III 1.29.2, the last classic patch. Where Open Work Work does less, the table says so.

| | Warcraft III 1.29.2 | Open Work Work |
|---|---|---|
| Platforms | Windows, macOS | Linux, Windows, Steam Deck and other Linux handhelds |
| First start | Installer | Finds your Warcraft III files by itself (Battle.net, Wine and Proton prefixes, SD cards); a launcher with Warcraft III's art, music and sounds opens every start with the edition, Play, the Editor, updates and the latest release's news ([the launcher](docs/first-run-setup.md)) |
| Input | Mouse and keyboard | Mouse, keyboard or controller; Steam Deck Game Mode needs no keyboard |
| Campaigns and skirmish | Complete | Both campaigns load and play. Computer AI, pathfinding, some abilities and effects behave differently ([what differs](docs/games/warcraft-3/progress-report.md)) |
| Custom maps | Maps up to 1.29 | The same, plus maps saved by the Reforged World Editor, played on 1.29.2 data. Reforged-only units, abilities and frame UI are missing ([Reforged maps](docs/games/warcraft-3/reforged-maps.md)) |
| LAN | Windows and macOS on the same patch, map download in the lobby | Linux, Windows and Steam Deck in one game, map download in the lobby, Start waits until everyone has the map |
| Game start | Everyone starts together | The same; each player's row on the loading screen fills as that player loads |
| A player's game crashes | That player is out | The host holds the slot for 10 minutes; the player restarts and rejoins into their own slot with units, gold and buildings ([LAN rejoin](docs/architecture/network.md#lan-rejoin-protocol-29)) |
| Long spawn maps (Footmen Frenzy, Line Tower Wars) | Slow down over the game as leaks and units pile up | The limits that stopped long games (record pools, timers, triggers, leaked effects) are gone; thousands of units stay playable ([long spawn games](docs/games/warcraft-3/long-spawn-games.md)) |
| CPU use | One core | The host runs the simulation and the drawing on separate cores ([threads](docs/architecture/threads.md)) |
| Internet play | Battle.net | Epic Online Services: list, host and join internet games, no Epic account needed; maps download from the host ([the game list](docs/internet-game-list.md)) |
| Updates | Battle.net patcher | The launcher offers new releases and checks them against their SHA-256 ([updates](docs/updates.md)) |
| Map editor | World Editor | A preview of its own, from the launcher's Editor button: open, edit and save maps, test-play them ([the editor](docs/editor.md)); maps made with Blizzard's World Editor play too |

## What you need

- Warcraft III data: the **1.29.2 Legacy** install from Battle.net (the reference version) or the original CDs.
  The folder needs `War3.mpq` and `War3Local.mpq`, plus `War3x.mpq` and `War3xLocal.mpq` for The Frozen Throne.
- A graphics driver with OpenGL 3.1 (or OpenGL ES 3.0 on Linux handhelds).

## Get it

Download one file from the [releases page](https://github.com/saschb2b/open-work-work/releases) and start it:

- **Windows:** `Open-Work-Work-Setup.exe`. It installs for you alone, without an administrator prompt, puts Open Work
  Work in the Start menu and on the desktop, and starts it. Windows may first say it protected your PC: choose
  **More info**, then **Run anyway**. Uninstall it in Settings > Apps.
- **Linux and the Steam Deck:** `Open-Work-Work-x86_64.AppImage`. Make it executable (Properties > Permissions, or
  `chmod +x`) and start it; everything it needs is inside. On the Deck, add it to Steam as a non-Steam game to play
  in Game Mode.

Both update themselves when a new release is out. Each file's SHA-256 is in `SHA256SUMS.txt`; the `.zip` and
`.tar.gz` are the same game for copies unpacked from them.

Every start opens the launcher: your Warcraft III files (found by itself on the first start, **Change** for another
folder), Reign of Chaos or The Frozen Throne, **Play**, updates and what the newest release brings. Its settings can
start the game directly instead; `-play` does the same once, and `-launcher` brings the page back.

## Build it

Linux (Ubuntu or Debian; the full package list is [tools/ci/apt-packages.txt](tools/ci/apt-packages.txt)):

```bash
sudo apt-get install build-essential pkg-config libsdl2-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev
git clone https://github.com/saschb2b/open-work-work.git
cd open-work-work
make -j BUILD=release FFMPEG=1 build
build/bin/openwarcraft3
```

`FFMPEG=1` adds the cinematics and music. Windows builds use MSYS2: see [docs/windows-build.md](docs/windows-build.md).

## Playing

Settings live in `~/.local/share/warcraft-3/` (`%APPDATA%\warcraft-3\` on Windows), and maps you add go in its `Maps`
folder. LAN games need every player on the same release; the launcher says when yours cannot play with theirs.
Command-line options and cvars are listed in [docs/architecture/runtime.md](docs/architecture/runtime.md).

## Contributing

Bug reports and feature ideas are welcome: the [issue forms](https://github.com/saschb2b/open-work-work/issues/new/choose)
ask for what helps. Please never attach game files. Pull requests go against `dev`.
[AGENTS.md](AGENTS.md) has the rules, the build and test commands, and a map of the documentation.

## License

MIT, see [LICENSE](LICENSE). Vendored libraries keep their own licenses
([docs/vendored-dependencies.md](docs/vendored-dependencies.md)).
