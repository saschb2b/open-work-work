# Changelog

Open Work Work's releases, newest first. Bugs and ideas go to
[GitHub's issues](https://github.com/saschb2b/open-work-work/issues). Every pull request adds its entry under
`## Unreleased`; a release renames that heading to `## X.Y.Z (YYYY-MM-DD)`.

## Unreleased

- **Real-time shadows, as an option.** Options → Video → Unit Shadows now offers Off, Classic and Real-time in the
  game's own menu. Classic stays the default and is the original look: each unit, building, tree and item draws its
  shadow texture, and the map's baked shadows of doodads and cliffs now show too (they were loaded but never drawn).
  Real-time casts every model and cliff from the day/night sun, so shadows follow the time of day and fall over
  units and buildings; it replaces the shadow textures instead of adding to them.
  With 2,000 units on a laptop's integrated graphics it draws 171 frames a second, against 163 with classic
  shadows: the crowd's shadow textures go away. It doubles the graphics chip's work, so it costs frames where that
  chip is the limit.
  `r_unit_shadows` holds the choice (`0` off, `1` classic, `2` real-time).
- **Protected custom maps open.** Map makers scramble their maps with protectors that Warcraft III does not mind,
  and Open Work Work refused them. Castle Fight v1.14b from epicwar.com is one: it now shows its name, players,
  description and preview in the map list, and plays. Such maps are now read the way Warcraft III reads them: the
  header fields Warcraft III ignores are ignored, each table is read only as far as the file goes, decoy entries that
  hide each file are skipped, and a file's stored compressed size is no longer trusted. One log line says what was
  read past.
- **The LAN map list no longer reads the selected map from disk on every frame.** It looked up the map's preview 30
  times a second; now it does so when the selection changes.
- **Tomes work as in the original.** A Tome of Strength, Agility or Intelligence raised the Hero's attribute only
  until the Hero's next level, when the point was gone again. It now stays through level-ups, saved games and Heroes
  carried to the next campaign map. A Hero with a full inventory can buy tomes and other items that are used when
  acquired; other items still need a free slot. Saves from earlier builds no longer load (save version 158), and
  campaign caches written by earlier builds are not read.
- **Find and download custom maps without leaving the game.** **Online Maps**, above the map list of LAN Create Game
  and in the single-player custom game, opens a Warcraft III-style browser for epicwar.com: search by name, sort by
  newest, most downloaded or best rated, filter by player count, and see each map's preview, author, game version,
  size, players and description. **Download** stores it in `Maps/epicwar/<map name>/`, and **Use Map** takes you
  back with the map selected. A map you already have, by the site's id or by its exact content anywhere in your
  Maps folders, shows green and is never downloaded twice.
- **Big battles render several times faster.** Units of the same kind are drawn together in one batch, a crowd
  that moves in step is animated once instead of once per unit, and unit shadows and minimap dots no longer cost a
  draw each. With 2,000 units on screen the frame rate went from 36 to 158 on a laptop's integrated graphics, and
  from 36 to 147 while they all walk. Units look the same: team colours, transparent parts, fog of war, selection
  circles and shadows.
  `tools/make_stress_map.py --bench 2000` builds the scene used to measure it.
- **The README compares Open Work Work with the original game**, feature by feature, including where it does less.
- **The list of what differs from the original is current.** It names each known difference from 1.29.2, from
  computer players and spell timing to lobby options and missions not yet played to the end, and drops claims about
  features that were finished long ago.
- **The host's game runs on its own CPU core.** When you host or play alone, the simulation now runs beside the
  drawing instead of taking turns with it, so a big battle no longer makes the picture stutter ten times a second.
  With 2,000 units on a laptop the host draws 277 frames a second instead of 116, and holds a 120 FPS cap instead of
  dropping to 68. `com_server_worker 0` turns it off; dedicated servers, Internet games and the browser
  build keep one thread. Game randomness no longer shares a random number generator with the particle effects.
- **Multiplayer games start for everyone at once.** Whoever finishes loading first waits on the loading screen,
  which says "WAITING FOR OTHER PLAYERS", until every player is in, as in the original. Each player's row on the
  loading screen fills as that player loads. It used to start as soon as the first player had loaded, while the
  others were still loading. A player stuck loading for five minutes is left behind.
- **A LAN player whose game crashes can come back.** When a player's game crashes, their PC dies or they quit by
  mistake, the others keep playing and see that the player lost the connection. The host holds the slot for 10
  minutes (`sv_rejoin_minutes`; 0 gives it up at once, as the original did). The player starts the game again,
  finds the running game in the Local Area Network list marked "in progress - rejoin" and joins it straight into
  their own slot, with their units, gold and buildings and the camera at their base; a missing map is downloaded
  first. Only that player can take the slot back. If nobody comes back in time, the player has left: the map's own
  leave rules apply. A host crash still ends the game. This changes the network protocol to 29, so LAN players need
  the same version, and saves from earlier builds no longer load (save version 157).
- **The game updates itself, so a LAN group stays on one version.** A release looks for a newer one when it starts
  and offers it in the main menu, in Warcraft III's own dialog, with mouse, keyboard or controller (a Steam Deck in
  Game Mode needs no keyboard). Yes downloads it, checks it against the release's SHA-256 and puts it in place at
  the next start, or right away with Restart now. The box says when the new version cannot play LAN games with
  yours. Your Warcraft III files, settings, saves and maps are never touched. Offline, nothing is shown;
  `seta cl_update_check 0` turns the look off, and builds from source never look.
- **Releases for Linux, the Steam Deck and Windows carry their version and checksums.** Each release has
  `open-work-work-linux-x86_64.tar.gz`, `open-work-work-windows-x64.zip`, `update.json` and `SHA256SUMS.txt`, and
  `openwarcraft3 -version` prints which one you have.
- **Long spawn games keep going.** Footmen Frenzy-style maps no longer stop after about two thousand units, after
  4,096 game-time waits or timers, or after 4,096 triggers, and units ordered in big waves walk to the right place.
  The host's simulation is about twice as fast with thousands of units, and `wc3_frame_profile 10` shows where
  each frame goes. `tools/make_stress_map.py` builds a stress map from your own copy of the game.
- **LAN games with many units no longer freeze a joined player.** Big snapshots, such as a spawn map with hundreds
  of units, are split into small packets and put back together on arrival, instead of going out as one packet too
  large to send. This changes the network protocol to 28, so LAN players need the same version.
- **Maps made with the Reforged World Editor load and play on your 1.29.2 data.** Footmen Frenzy Solo 1.7 now
  starts with its terrain, buildings, units and setup dialogs, and spawns, bounties and hero stats follow the map's
  script. Reforged frame UI, skins and the abilities and units only newer data has stay missing; the map's
  observer slots cannot be taken. Saves from earlier builds no longer load (save version 156).
- **No terminal needed to start.** On the first start the game finds your Warcraft III files by itself: Battle.net
  installs, Wine, Lutris, Bottles, Heroic and Steam prefixes, your home folder, SD cards and USB drives. Pick the
  one you want and press Play. You can also choose a folder or drop it onto the window, or browse to it inside
  the game, which is how Steam Deck Game Mode does it. It looks like Warcraft III's own menus, drawn with the art of
  the install it found. It works with mouse, keyboard or controller. If you point it at Reforged, a folder without
  the game files or a damaged copy, it says exactly what's missing. Your choice is remembered, and The Frozen
  Throne starts when it's there.
- **LAN games work across Linux, Windows and the Steam Deck, like the original.** A player who joins without the
  host's map downloads it in the lobby, and the lobby chat shows the progress. The host's Start button stays off
  until everyone has the map. Downloaded maps go to your own `Maps/Download` folder, and maps you put in
  `Maps` (in `~/.local/share/warcraft-3/` or `%APPDATA%\warcraft-3\`) show up in the game lists. This changes the
  network protocol to 27, so every player in a LAN game needs this version.
- **Open Work Work is a Warcraft III–only fork of OpenRealm.** Reign of Chaos and The Frozen Throne are the one
  game now: the World of Warcraft and StarCraft II targets, their tools and the Galaxy script dialect are gone,
  which makes the engine smaller and every change easier to test. Network protocol 26: LAN games need every player
  on this build.
- **Builds are checked on Linux and Windows for every change.** Warnings fail the build, the whole test suite runs,
  and `make lint` guards file and function size, self-contained headers, documentation links and committed game
  data. Windows builds bundle their DLLs.
- **Agents can build, test and look at the game in one step.** `tools/oww.py` and the project MCP server
  (`.mcp.json`) build, run the tests or lint and answer with only the complaints, or start a menu or map with your
  own data and return a screenshot.
- **The LAN map browser no longer truncates long folder paths.** A folder whose path would not fit is left out of the
  list instead of being shown under a cut-off name.
- **The repository's files use the Open Work Work name.** Environment variables start with `OWW_` instead of
  `OPENREALM_` (`OWW_UI_TEST`, `OWW_EOS_CONFIG` and the other EOS keys). The Flatpak is
  `io.github.saschb2b.OpenWorkWork`, the PortMaster port installs to `ports/open-work-work/`, the Android package is
  `io.github.saschb2b.openworkwork`, the browser build runs from `/open-work-work/play/` and keeps its files under
  `oww/`, and the parity launcher takes `oww` where it took `openrealm`.
