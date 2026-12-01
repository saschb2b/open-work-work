# Open Work Work

Open Work Work is an open-source reimplementation of the Warcraft III engine in C. It plays **Reign of Chaos** and
**The Frozen Throne** (campaigns, skirmish and LAN) from your own copy of the game, on Linux, Windows, the Steam
Deck and other handhelds.

[![CI](https://github.com/saschb2b/open-work-work/actions/workflows/ci.yml/badge.svg?branch=dev)](https://github.com/saschb2b/open-work-work/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

<p align="center">
  <img src="docs/images/oww-tft-main-menu.jpg" width="49%" alt="The Frozen Throne main menu" />
  <img src="docs/images/oww-lost-temple.jpg" width="49%" alt="A skirmish on Lost Temple" />
</p>

No game data ships with it: the engine reads the original MPQ archives from a Warcraft III installation you own.
Open Work Work is not affiliated with Blizzard Entertainment. It is a Warcraft III–only fork of
[OpenRealm](https://github.com/corepunch/open-realm), whose authors wrote the engine.

## What you need

- Warcraft III data: the **1.29.2 Legacy** install from Battle.net (the reference version) or the original CDs.
  The folder needs `War3.mpq` and `War3Local.mpq`, plus `War3x.mpq` and `War3xLocal.mpq` for The Frozen Throne.
- A graphics driver with OpenGL 3.1 (or OpenGL ES 3.0 on Linux handhelds).

## Build and run

Linux (Ubuntu or Debian; the full package list is [tools/ci/apt-packages.txt](tools/ci/apt-packages.txt)):

```bash
sudo apt-get install build-essential pkg-config libsdl2-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev
git clone https://github.com/saschb2b/open-work-work.git
cd open-work-work
make -j BUILD=release FFMPEG=1 build
build/bin/openwarcraft3
```

On the first start the game looks for your Warcraft III files on its own. It checks the Battle.net folders, Wine,
Lutris, Bottles, Heroic and Steam prefixes, your home folder, SD cards and USB drives, and lists what it finds.
Pick one and press Play. You can also choose the folder yourself or drop it onto the window. It works with mouse,
keyboard or controller, so a Steam Deck needs no keyboard. The folder is remembered; start with `-setup` to
choose another. The Frozen Throne starts when its files are there; pass `-roc` for Reign of Chaos.

`FFMPEG=1` adds the cinematics and music; ordinary sounds and voices work
without it. `MSAA=8` turns on 8× anti-aliasing (run `make clean` after changing build flags). Windows builds use
MSYS2: see [docs/windows-build.md](docs/windows-build.md).

Ready-made builds for Linux (also the Steam Deck's) and Windows are on the
[releases page](https://github.com/saschb2b/open-work-work/releases), each with its SHA-256 in `SHA256SUMS.txt`.
Unpack one anywhere you can write to. A release looks for a newer one at each start and offers it in the main menu;
one press downloads and checks it, and the next start runs it. Your Warcraft III files, settings and saves are
never touched. `seta cl_update_check 0` in the console turns the look off
([docs/updates.md](docs/updates.md)). `openwarcraft3 -version` prints the version.

Settings are saved in `~/.local/share/warcraft-3/config.cfg` (`%APPDATA%\warcraft-3\` on Windows). The in-game
console opens with backtick (`` ` ``). Useful starts:

```bash
build/bin/openwarcraft3 -data "/path/to/Warcraft III" -tft +map 'Maps/(4)LostTemple.w3m'
build/bin/openwarcraft3 -data "/path/to/Warcraft III" -roc +map 'Maps/Campaign/Human01.w3m'
```

## What works

The campaigns of both games load and play. All four races build bases, the abilities and items are in, and LAN games
work between players on the same build. It is still early: AI, pathfinding, some abilities and effects behave
differently from the original, and not every mission has been played to the end. The
[progress report](docs/games/warcraft-3/progress-report.md) lists what plays and what differs.

LAN play needs every player on the same network protocol, so keep everyone on the latest release; the game's update
box says when a release cannot play LAN games with yours.

## Contributing

Bug reports are welcome; please never attach game files. Code changes go through pull requests against `dev`.
[AGENTS.md](AGENTS.md) holds the rules, the build and test commands, and a map of the documentation; it is written
for people and coding agents alike. `make test` runs the test suite and `make lint` runs the repository checks.

## License

MIT, see [LICENSE](LICENSE). Vendored libraries keep their own licenses
([docs/vendored-dependencies.md](docs/vendored-dependencies.md)).
