# Open Work Work

Warcraft III, Reign of Chaos and The Frozen Throne, on an open-source engine. It runs on Linux, Windows, macOS
(Apple Silicon), the Steam Deck, Android (ARM64) and PortMaster Linux handhelds, plays the campaigns, skirmish, custom maps, LAN and internet games
from your own copy of the game, and stays fast with thousands of units on screen.

[![CI](https://github.com/saschb2b/open-work-work/actions/workflows/ci.yml/badge.svg?branch=dev)](https://github.com/saschb2b/open-work-work/actions/workflows/ci.yml)
[![Latest release](https://img.shields.io/github/v/release/saschb2b/open-work-work)](https://github.com/saschb2b/open-work-work/releases/latest)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

<p align="center">
  <img src="docs/images/oww-tft-main-menu.jpg" width="49%" alt="The Frozen Throne's main menu" />
  <img src="docs/images/v0.4.0/pr-215-roc-melee-start-after.jpg" width="49%" alt="A Human melee start with a Town Hall, five Peasants and a Gold Mine" />
</p>

**[Download the One More Game trailer](https://github.com/saschb2b/open-work-work/releases/download/v0.21.1/Open-Work-Work-One-More-Game-1080p.mp4)** (1080p MP4, 2:35, 283 MiB) · [English captions and chapter guide](docs/trailer.md)

Open Work Work ships no game data: it reads the archives of a Warcraft III you own. It is not affiliated with
Blizzard Entertainment. It started as a fork of [OpenRealm](https://github.com/corepunch/open-realm).

<p align="center"><sub>
Free, and it stays free. If you like it, a ★ on this repository helps other Warcraft III players find it,
and <a href="https://buymeacoffee.com/saschb2b">a coffee</a> supports the work on it.
</sub></p>

## Start playing

1. **Have Warcraft III.** It needs the 1.29.2 Legacy version from Battle.net; the launcher refuses older
   patches (1.28 and before, the original CDs).
   The folder needs `War3.mpq` and `War3Local.mpq`, and `War3x.mpq` and `War3xLocal.mpq` for The Frozen
   Throne.
2. **Download Open Work Work** from the [latest release](https://github.com/saschb2b/open-work-work/releases/latest).
   - **Windows:** `Open-Work-Work-X.Y.Z-Setup.exe` installs for your user without an administrator prompt and adds Start
     menu and desktop shortcuts. If Windows says it protected your PC, choose **More info**, then **Run anyway**.
   - **Linux and Steam Deck:** `Open-Work-Work-X.Y.Z-x86_64.AppImage`. Make it executable (Properties > Permissions, or
     `chmod +x`) and start it. On the Deck, add it to Steam as a non-Steam game to play in Game Mode.
   - **macOS (Apple Silicon, macOS 13+):** `Open-Work-Work-X.Y.Z-macos-arm64.dmg`. Drag **Open Work Work.app** into
     **Applications**. If macOS warns that the app is not notarized, allow it under **System Settings > Privacy &
     Security > Open Anyway** (or install via [RecompLauncher](docs/recomplauncher.md), which uses the `.zip`).
   - **Android (ARM64, Android 8+):** `Open-Work-Work-X.Y.Z-android-arm64.apk`. Install the APK on Android gaming
     handhelds, tablets or phones and select your 1.29.2 Warcraft III folder on first launch ([Android](docs/android.md)).
   - **PortMaster (`aarch64` Linux handhelds):** `Open-Work-Work-X.Y.Z-portmaster-aarch64.zip`. Extract into your
     PortMaster `ports/` folder, copy your 1.29.2 MPQs into `open-work-work/gamefiles/warcraft-3/` (or original ISOs
     into `open-work-work/gamefiles/`), and launch from PortMaster ([PortMaster](docs/portmaster.md)).
3. **Start it and press Play.** The launcher finds your Warcraft III folder by itself, also in Wine and Proton
   prefixes and on SD cards. If it does not, press **Change Folder** and pick it. Choose Reign of Chaos or The Frozen
   Throne, then **Play**.

<p align="center">
  <img src="web/assets/launcher-tft.jpg" width="640" alt="The launcher with The Frozen Throne selected, the blue Play button, the Editor and Change Folder buttons, and the news of version 0.24.0" />
</p>

To try it without installing anything, the experimental [browser build](https://saschb2b.github.io/open-work-work/play/)
plays a single-player custom game from your own 1.29.2 files in Chrome or Edge; LAN games need the desktop game.

The launcher also offers each new release when it is out and checks the download against its SHA-256. Everyone in a
LAN game needs the same network protocol, and the list of LAN games says who has to update. You need OpenGL 3.1 on
Linux/Windows, OpenGL 3.2 on macOS, or OpenGL ES 3.0 on Linux handhelds.

If the Windows launcher stopped at `cannot unpack share/warcraft-3/release/4.jpg`, press **F5** in the launcher.
Once What's New shows 0.17.1 or later, choose **Update** or **Try Again**, then **Restart** when ready.

## Add custom maps

- **Download them in the game.** Single Player > Custom Game (below Game Settings) and Local Area Network > Create
  Game (above the map list) have an **Online Maps** button. It searches [epicwar.com](https://www.epicwar.com/),
  downloads a map with one click and selects it for your game ([the map browser](docs/map-browser.md)).
- **Find one you have.** The same map lists have a search box that finds a map in every folder from a word of its
  name, author, folder or description, typos included
  ([finding a map](docs/map-browser.md#finding-a-map-on-disk)).
- **Copy or drag the file yourself.** Press **Maps Folder** in Custom Game or LAN Create Game to open your writable
  `Maps` folder (`~/.local/share/warcraft-3/Maps/` on Linux and the Steam Deck, `%APPDATA%\warcraft-3\Maps\` on
  Windows), or drag `.w3x` / `.w3m` files directly onto the menu window to import and select them. Subfolders show as
  folders in the map list, and maps in your Warcraft III folder's `Maps` are listed too.
- **Join a game that uses it.** In LAN and internet games a map you do not have downloads from the host before the
  game starts.

## What is different from Warcraft III 1.29.2

### Built for big games

<p align="center">
  <img src="docs/images/bench-2000-units.jpg" width="640" alt="The 2,000-unit test: a plaza packed with units, drawn at 157 frames per second on a laptop" />
</p>

Spawn maps, tower defenses and huge battles are where Warcraft III games slow down and stop. Open Work Work was
rebuilt to keep them fast:

| | Before | Now |
|---|---|---|
| 2,000 units on screen, laptop with integrated graphics | 36 FPS | 158 FPS, 147 while they all walk |
| Hosting a game with 2,000 units | 116 FPS, a 120 FPS cap dropped to 68 | 277 FPS, the 120 cap holds |
| Units in one game | Stopped at about 2,000 | No fixed limit below 32,768 entities, doodads included |
| Timers, waits and triggers | Ran out at 4,096 | No longer run out |
| Effects a map never cleans up | After about 10,000 deaths no unit spawned any more | Freed by themselves |
| A LAN guest in a game with hundreds of units | Froze on updates too large to send | Gets them in small pieces |

Units of one kind are drawn together, a crowd that moves in step is animated once, and the simulation runs on its
own CPU core beside the drawing. The figures are this engine's own, before and after that work
([long spawn games](docs/games/warcraft-3/long-spawn-games.md)).

### At a glance

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/images/v0.4.0/pr-213-list-after.jpg" alt="The Internet Games list with Players, Game, Host and Age columns and the selected game's map" /><br>
      <b>Internet play without an account.</b> List, host and join internet games; a missing map downloads from the
      host.
    </td>
    <td width="50%" valign="top">
      <img src="docs/images/v0.4.0/pr-235-orc03-16x9-after.jpg" alt="A 16:9 screen with the 4:3 console in the middle and the map beside it" /><br>
      <b>Wide screens.</b> On 16:9, 21:9 and 32:9 the map fills the screen beside the 4:3 console without stretching,
      or tick Modern HUD in Options → Interface, whose parts sit at the edges of the full width.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <img src="docs/images/v0.4.0/pr-290-water-after.jpg" alt="Enhanced water on a coast, mirroring the sky and foaming at the beach" /><br>
      <b>Enhanced lighting, water and sound.</b> Optional per-pixel lighting and reflective water, FPS limit, FSR 1
      upscaling, FXAA and sharpening, and separate volumes for music, effects, voice and ambience.
      Compatible Linux displays also support <a href="docs/video-and-graphics-options.md#hdr-calibration">HDR calibration</a>.
    </td>
    <td valign="top">
      <img src="docs/images/v0.4.0/pr-200-toolbar-after.jpg" alt="The map editor on Meadows with its toolbar and terrain palette" /><br>
      <b>A map editor of its own (preview).</b> World Editor's palettes, brushes, Object Editor and dialogs, read from
      your game files. Build rules with clickable blocks in the Trigger Editor, then test-play your map.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <img src="docs/images/v0.3.0/pr-104-lobby-after.jpg" alt="The lobby of Footman Frenzy 8v8 with sixteen player slots" /><br>
      <b>Big custom games.</b> 24 players as in 1.29, and spawn maps such as Footmen Frenzy and Line Tower Wars run to
      the end.
    </td>
    <td valign="top">
      <img src="docs/images/v0.4.0/pr-213-download-after.jpg" alt="The Internet Games list showing that DotA Allstars downloads from the host on join" /><br>
      <b>Old and new maps.</b> Maps up to 1.29 play, pre-1.24 maps such as DotA Allstars 6.61c too, and maps saved by
      the Reforged World Editor play on 1.29.2 data.
    </td>
  </tr>
</table>

It also does what the original never did:

- Linux, Windows and Steam Deck players join the same LAN game.
- A player whose game crashes or whose connection drops rejoins into their own slot, with their units, gold and
  buildings, in LAN and internet games alike; the disconnect notice has a Rejoin button, and the host holds the slot
  for ten minutes ([LAN rejoin](docs/architecture/network.md#lan-rejoin-protocol-29),
  [internet rejoin](docs/architecture/internet-rejoin.md)).
- A LAN game goes on when the host's game crashes: another player's computer takes it over within seconds
  ([host transfer](docs/architecture/host-migration.md)).
- A game you play alone saves itself every five minutes and as a campaign mission begins
  ([automatic saves](docs/games/warcraft-3/automatic-saves.md)).
- A friend can play your campaign missions with you on LAN, hosted from the campaign screen, and follows you into
  the next mission ([co-op campaign](docs/games/warcraft-3/coop-campaign.md)).
- Two more computer opponents wait in the lobby. Hard gathers what you gather, and Master won 14 of 16 test games
  against Insane ([how they play](docs/games/warcraft-3/master-computer.md)).
- Every LAN player keeps the game's replay, and a replay can be watched from each computer player's view. A search
  finds replays by map, player, race or day ([the replay list](docs/replay-list.md)).
- In a team game you see your allies' cursors, next orders, planned buildings and selections
  ([ally plans](docs/games/warcraft-3/ally-plans.md)). You choose whose chat you see, and `/mute` hides a player for
  good ([chat](docs/games/warcraft-3/chat.md#whose-chat-is-shown)).
- Reforged 2.0's game timer, gold mine worker counts and Deny Indicator are on from the start. Options turns each of
  them off, and has health bars by side, a drag box without workers, Quick Cast, and a hotkey editor with a Grid
  layout, item keys and a key for the whole army ([hotkey editor](docs/games/warcraft-3/hotkey-editor.md)).
- The launcher copies Warcraft III's files from another computer at home that shares them
  ([sharing on the network](docs/launcher-lan-share.md)).
- Play with a mouse and keyboard or [aim with a controller](docs/games/warcraft-3/gamepad-controls.md#free-cursor-and-command-shortcuts).
  Hold LT or L2 in free cursor mode to see command shortcuts. Steam Deck Game Mode needs no keyboard.
- An observer who joins a LAN game as Projector directs it on a big screen: Cinema follows the fighting, and
  Tournament shows live statistics, production and armies. A host can hold observers who join late a minute or more
  behind the game.

Not everything matches the original yet. Computer players, pathfinding and some abilities behave differently, and
Reforged-only units and UI are missing. [What plays and what differs](docs/games/warcraft-3/progress-report.md) says
what plays, and every known difference is an issue labelled
[parity](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity).

## Build from source

On Ubuntu or Debian (the full package list is [tools/ci/apt-packages.txt](tools/ci/apt-packages.txt)):

```bash
sudo apt-get install build-essential pkg-config libsdl2-dev \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev
git clone https://github.com/saschb2b/open-work-work.git
cd open-work-work
make -j BUILD=release FFMPEG=1 build
build/bin/openwarcraft3
```

`FFMPEG=1` adds the cinematics and music. Windows builds use MSYS2 ([docs/windows-build.md](docs/windows-build.md)).
Command-line options and settings are in [docs/architecture/runtime.md](docs/architecture/runtime.md).

## Contributing

Report bugs and ideas through the [issue forms](https://github.com/saschb2b/open-work-work/issues/new/choose), and
never attach game files. Pull requests go against `dev`; [AGENTS.md](AGENTS.md) has the rules, the build and test
commands and a map of the documentation. How menus, settings and everything else on the screen look and behave is in
the [design system](docs/design/index.md).

## License

MIT, see [LICENSE](LICENSE). Vendored libraries keep their own licenses
([docs/vendored-dependencies.md](docs/vendored-dependencies.md)).

<p align="center">
<a href="https://github.com/saschb2b/open-work-work/releases/latest">Download</a>
&nbsp;·&nbsp;
<a href="CHANGELOG.md">Changelog</a>
&nbsp;·&nbsp;
<a href="https://github.com/saschb2b/open-work-work/issues/new/choose">Report a bug</a>
&nbsp;·&nbsp;
<a href="AGENTS.md">For developers</a>
&nbsp;·&nbsp;
<a href="https://buymeacoffee.com/saschb2b">Buy me a coffee</a>
</p>
