# Changelog

Open Work Work's releases, newest first. Bugs and ideas go to
[GitHub's issues](https://github.com/saschb2b/open-work-work/issues). Every pull request adds its entry as its own
file in [changelog.d/](changelog.d/README.md); a release folds those files, and what is still under `## Unreleased`,
into `## X.Y.Z (YYYY-MM-DD)`.

## Unreleased

- **24 players, as in Warcraft III 1.29.** Maps made for 1.29 and later can fill all 24 player slots: the lobby
  scrolls through them with the mouse wheel and offers 24 colours, and players 13 to 24 own units, join teams and
  ally like everyone else. Older 12-player maps play as before, and their hostile creeps now wear the neutral colour
  instead of maroon. Every LAN player needs this version, and saves from earlier versions don't load.
- **Spyglasses widen sight and the Ankh of Reincarnation brings its hero back.** Items with a sight range bonus
  (BattleShips' spyglass) let their holder see farther while carried, and an Ankh revives the hero after its delay
  with the life and mana the item gives, used up at that death.
- **Sobi Mask works.** Carrying one makes a hero's mana come back half again as fast, and a second mask adds as
  much again. Maps' own versions of the mask (Burbenog TD sells one) work the same way. Before, it did nothing.
- **A worker's tree chop is no longer shown as a second attack.** A selected Peasant, Peon, Ghoul or other worker showed
  a second "Damage: 1 - 1" beside its attack, and siege units a copy of their attack against buildings; the info panel
  now shows their one attack as Warcraft III does. Gryphon Riders, dragons and other units with a real second attack
  keep both.
- **The console's centre sits level again.** With a unit without inventory selected, the lion head and emblem
  between the info panel and the command card stood higher than the wall around them, with a step at the info panel's
  arch; they now line up with the wall as in Warcraft III, and the console covers no more of the battlefield there.
- **Trigger damage respects attack and damage types.** Damage that map scripts deal, as tower defense, hero siege
  and BattleShips maps do, now goes through the armor table: pierce hurts small units more than fortified ones,
  armor reduces only normal damage, spell immunity stops magic damage, and banished units take no physical damage
  but extra magic damage. Before, every hit dealt its full amount.
- **Heroes and units keep the life, mana and armor a map gives them.** A map's own Hit Points and Mana for a hero, and
  its Armor for a unit, were read from the wrong column: BattleShips' ships sailed with 100 life instead of 200, and
  custom units kept the armor of the unit they were copied from.
- **Gloves of Haste, Boots of Speed and Mask of Death work.** Gloves make a hero attack faster and add up when
  carried twice; Boots add 60 movement speed once, however many pairs you carry; Mask of Death heals by half the
  damage a hit does, ranged or melee. Map shops' versions of these items (X Hero Siege sells several) work the same
  way, and books of permanent damage add to a hero's damage. Before, all of them did nothing.

- **Maps can rename units and Heroes, and take research back.** A map's script that names a boss or its Heroes
  (`BlzSetUnitName`, `BlzSetHeroProperName`, umlauts included) now shows those names in the info panel, the hover
  name and the Hero bar, for that one unit only. A round reset that lowers research (`BlzDecPlayerTechResearched`)
  takes its bonuses away and offers it again at its price. Before, the map's start-up stopped at the first of these.
  Saves from earlier versions don't load.
- **The map editor can be driven by a script.** A command file clicks, types, presses keys, pastes a whole file into a
  field and paints strokes at map coordinates, and `ed_state` reports what the editor shows, so tools and agents can
  work in the editor without a screen ([how](docs/editor.md#scripted-control)). Pasting text with accented letters
  into the editor's fields no longer garbles it, and the Trigger Editor shows a newly opened map's script from its
  first line.
- **Everyone reads who was defeated.** When a custom map defeats a player, every player now reads "Name has been
  defeated." in their own language, where before only the defeated player saw it, with "%s" in place of the name.
- **Intros and cinematics started from a timer reach every player.** A map that hides the interface, takes control
  and pans the camera from a timer or for all players (KGS TD's intro, `CinematicModeBJ` with all players) now does
  so on every player's screen; before, the interface stayed up, the camera stayed at the base and no speaker
  appeared. Camera and display queries in such code answer each player for their own screen.
- **Script dialogs show their whole title.** A dialog whose title has several lines (`|n`, as in KGS TD's shop, meta
  research and lane vote) or is long enough to wrap now shows every line above its first button and grows to fit,
  instead of hiding the second line behind the first button.
- **UltiFootsSE's kill board fills in.** Maps that set every cell of a multiboard at once (value, colour or icon)
  no longer stop their script there.
- **DotA Allstars 6.61c and JDay keep their pre-1.24 tricks.** Maps made before patch 1.24 that turn a unit or
  group into a number and back get the same thing back, so DotA's triggers no longer stop and it runs several times
  faster. Saves from earlier versions don't load.
- **Hero siege maps let you pick a hero.** Double-clicking one of X Hero Siege's heroes picks it, as in
  Warcraft III; before, the click did nothing because the heroes belong to another player. Map triggers that wait for
  a player to select a unit now see who clicked, and a second click on a selected unit counts.
- **Long custom-map scripts keep up.** Legend of the Dragon gets past its start instead of stalling there, its
  Heroes keep the levels the map gives them, and the thousands of events Dark Deeds, JDay and Legend raise at once
  all reach their triggers instead of being dropped.
- **The map editor draws and edits regions and cameras.** Layer > Regions (R) and Cameras (C) open World Editor's
  Region and Camera palettes: drag out a region, move it, pull its sides, give it a name, colour, weather and ambient
  sound; make a camera from the view, drag it, or set its values with a live preview. Each change is one Ctrl+Z, and
  new ones are named and coloured as World Editor 1.29.2 makes them.
- **"All players" holds the players in the game.** Footmen Frenzy no longer gives barracks to empty slots and the
  neutral players, and Footmen Frenzy 9.0 keeps its hero taverns. Maps that loop over all players now reach the
  players who joined, and also those who have since left, as in Warcraft III.
- **A host who leaves the LAN lobby cancels the game.** Cancel and Escape in your own LAN lobby now end the game, so it
  leaves the LAN list, yours and everyone else's, where before it stayed listed with nobody hosting. Players who had
  joined are sent back to the LAN game list with a message that the game was canceled.
- **Shallow water along cliffs no longer shows dark squares.** The ground under shallow water beside a cliff darkened
  in hard-edged, tile-sized blocks, plainest in the fog of war; it now darkens smoothly with depth like the ground
  around it.
- **Maps can wall off and open ground by script.** Castle Fight builds the walls along its lanes again, and maps that
  ask whether a point can be walked on (DotA) get the answer Warcraft III gives. The walls stay after loading a save.
  Saves from earlier versions don't load.
- **The map editor edits what is placed.** Double-click a unit, building, item, doodad or destructable, or use
  Edit > Edit Properties, and World Editor's Unit or Doodad Properties opens with its owner, facing, hit points,
  mana, hero level and attributes, gold, waygate, colour, variation and scale, laid out and worded from your
  Warcraft III files. OK is one edit Ctrl+Z takes back; Cancel changes nothing.
- **Wintermaul's waves start.** Maps that react when a player's gold, lumber or food "becomes" a value now do: in
  Wintermaul DV 4 the first level starts and each next level follows when the last creep of a wave is gone, where
  before no wave ever came. Saves from earlier versions don't load.
- **Footmen Frenzy's armies march, and computer players attack.** New footmen walk to their base's rally point and
  the computer players of Footmen Frenzy 9.0 and 5.0 send their waves at the enemy bases, where both stood at home.
  Map triggers that pick town halls, workers, sappers, ancients or giants find them again, and computer players see
  Undead and Night Elf bases. Saves from earlier versions don't load.
- **Ships fire their cannons in BattleShips.** A ship's weapons are cannon items, and none of them fired, so ships
  could not fight. Every carried cannon now fires on its own cooldown, and a cannon that counts double (two of the
  same Phoenix Fire in one item, as in BattleShips Crossfire) fires twice. Saves from earlier versions don't load.
- **A `units` cheat lists the living units.** With cheats on, `units [rawcode]` prints every living unit's number,
  type, owner, place and life, so a scripted run can select and order units by number
  ([scripted play](docs/diagnostic-tools.md#scripted-play)).
- **Custom maps' weapon edits apply.** A map that gives a unit an attack, takes it away or changes its damage, range,
  cooldown or targets now gets that unit. Line Tower Wars 7's towers, built from the Farm, fire at the creeps, and its
  creeps, whose attacks the map turns off, walk the maze instead of breaking it.
- **The map editor edits the map's script and checks it before saving.** Module > Trigger Editor (F4) shows the
  map's JASS with line numbers; Validate Map Triggers, Save and Test Map check it against your Warcraft III's
  `common.j` and `Blizzard.j`, list each error at its line in World Editor's Script Errors dialog, and save nothing
  until it compiles.
- **Custom maps' buildings keep their footprint, and "no model" means no model.** Buildings whose pathing texture a
  map names `.blp` (Footman War, TreeTag) block the ground again, read from the `.tga` the game ships, as in
  Warcraft III. Dummy units and effects a map gives no model (`none`, `_`, `.mdl`) show nothing without a warning in
  the log, and a script's invisible effect stays until the map destroys it.
- **Computer players can be Easy, Normal or Insane, and every player can take a handicap.** Custom Game's and the LAN
  lobby's name menu offers Computer (Easy), (Normal) and (Insane), and the handicap menu 100% down to 50%, as in
  1.29.2. The computer then plays at that level, and a handicapped player's units have that share of their hit
  points. LAN games need this version on every machine.
- **Custom maps' imported sounds play.** A sound plays whatever its file is named: MP3s saved as `.wav`, and WAV
  files holding MP3 audio (Castle Fight's alarm, Run Kitty Run's music), are read by what is inside them. Maps with
  hundreds of sounds, such as Legion TD Mega and Bleach vs One Piece, no longer go silent after the first 512.
- **Multiboards take the sizes maps ask for.** DotA 6.78c's 29 x 21 stats board and Warlock's 31-column scoreboard
  fill every cell instead of stopping at 24 rows and 12 columns. Saves from earlier versions don't load.
- **Maps can make as many leaderboards as they like.** Sheep Tag AI Kilroy 2.0 builds a new leaderboard on every
  rescue; after the 32nd its score board stopped updating. Each player now sees the newest board, as in 1.29.2.
  Saves from earlier versions don't load.
- **Blight shows on the largest maps.** On maps bigger than 256x256 tiles, such as Gaias Retaliation (480x256),
  the game now shows the Blight and no longer drops the unit updates that arrived along with it.
- **The map editor places units, buildings, heroes, items and start locations.** Layer > Units (U) opens World
  Editor's Unit palette with the map's players and the two neutrals, the races, Melee or Campaign, and the items by
  level and class, all from your Warcraft III files. A click on the map places the chosen one for the chosen player
  as World Editor 1.29.2 would, buildings on their grid, one start location per player; Ctrl+Z takes it back.
- **Single Player has its profiles.** As in 1.29.2, Single Player first asks for a profile name when none is chosen;
  profiles can be created, selected and deleted, the chosen name shows at the top right, and clicking it opens the
  profile list again. Campaign progress and saved games are not kept per profile yet.
- **Only Blizzard's own maps carry the Blizzard seal.** The seal next to a map's name now checks the map's signature
  against Blizzard's key, as Warcraft III 1.29.2 does, so a changed, renamed or forged copy of a Blizzard map shows
  no seal.
- **The main menu shows the game's version.** Like Warcraft III 1.29.2, which prints its build number in the
  bottom-right corner of the main menu, Open Work Work now prints its own version there, in the same white lettering.
- **More custom maps run their scripts.** Legion TD Mega no longer stops reading its script at a stray byte order
  mark, Vampirism Fire no longer crashes, DotA's regions keep all their rectangles, and maps that ask for
  `IsUnitIdType`, multiboard titles, construction progress or trigger sync get an answer instead of an error.
  Saves from earlier versions don't load.
- **Scripts that remember the local player show each player their own messages.** Vampirism Fire's tips, vote
  messages and timed notices, and DotA's per-player colours, now reach the right player, and a local-player check
  with an `else` sends everyone else down the other branch. Saves from earlier versions don't load.
- **Maps with an empty minimap picture keep a clean minimap.** Maps such as Uther Party ship an empty minimap image
  next to their own preview picture; the game's minimap no longer shows the missing-texture pattern for it, and the
  map browser hides a preview the map asks to hide, as Custom Game and the LAN screens already did.
- **Custom Game's player slots look and start as in 1.29.2.** The slot row has retail's columns and widths, with
  the handicap showing 100%. Your own slot shows your profile name as a plain field, and the map's other player
  slots start as Computer (Normal) instead of Open. Races start at Random unless the map fixes them, and the labels
  come from the game's own strings, so they follow its language.
- **Blizzard's maps carry the Blizzard seal.** Custom Game and the LAN screens show the seal right of the map's name
  for the maps that came with the game, as Warcraft III 1.29.2 does. The map size uses 1.29.2's nine sizes, so
  (2)BootyBay is "Extra Small", and the description's lines sit as close together as in 1.29.2.
- **Map previews fill their frame.** The bars above and below a wide map's preview are black, as in Warcraft III
  1.29.2, instead of showing the panel through them, and on Custom Game the preview sits where 1.29.2 puts it. The
  LAN screens, the loading screen and the minimap in game show the black bars too.
- **Custom Game has its Advanced Options button.** Under the map description, between the panel's arrow ornaments,
  as in 1.29.2; it shows the advanced options (lock teams, teams together, shared unit control, random races and
  hero, observers, visibility) in place of the map information, and Map Info brings that back. The options cannot be
  changed yet.
- **The menus keep their 4:3 picture on wide screens.** On a 16:9 or wider screen the menus are shown as in
  Warcraft III 1.29.2: the 4:3 picture in the middle with black at the sides, instead of the panels and chains
  stretching to the edges of the screen. The game itself still uses the whole width.
- **Map previews show gold mines, neutral buildings and start locations.** Custom Game, the LAN screens and the map
  browser draw them on the map's preview as 1.29.2 does, with each start location as an X in its player's colour;
  the loading screen draws the same X instead of a Circle of Power.
- **The title screen's sea reaches the bottom of the screen.** On The Frozen Throne's main menu a strip of the waves
  left the bottom edge uncovered at some resolutions, such as 2560x1440. Menu backgrounds, campaign backdrops and
  unit portraits now frame their cameras as Warcraft III 1.29.2 does.
- **Custom Game's map information sits on its panel.** The right panel now turns to the map frame as in 1.29.2, and
  the map's name, preview, players, size, tileset and description line up inside it; the description wraps instead
  of running off the panel.
- **Building shadows start at the building again.** With Unit Shadows on Classic, the ground a building stands on
  (the Town Hall's stone ring, the gold mine's dirt) covered the part of its shadow that lay there. A Town Hall's
  shadow began some way off, a gold mine had none and sat in a bright ring, and workers on that ground lost theirs.
  Shadows lie on that ground now.
- **Ideas have their own issue form.** Opening an issue now offers *Feature idea* next to *Bug report*. It asks what
  you want to do, how it would work, and how Warcraft III 1.29.2 does it, if it does. The page also links to the list
  of what is known to be missing, and its link to the download and build instructions works again.
- **Roundabout's start locations and gold mines appear.** The melee map (4)Roundabout placed only the first 2 of its
  144 units: its gold mines, start locations and the rest were missing. Every unit is placed now, as in any map that
  marks its units the same way.
- **A launcher opens every start.** It shows your Warcraft III files with **Change** to pick another folder, Reign of
  Chaos or The Frozen Throne (remembered), a large **Play**, the update with **Update** and **Restart**, and What's
  New from the newest release with a link to its notes, in the game's own menu look with mouse, keyboard or
  controller. Settings has the resolution, fullscreen and **Start the game directly**; `-play` skips the page once
  and `-launcher` brings it back. Updates now live here only: the main menu no longer shows an update box. A folder
  dropped on the window that is not a Warcraft III folder is now refused instead of taking the folder around it.
- **The map editor opens maps, saves them and starts them in the game.** In a development build, the launcher's
  **Editor** button or `openwarcraft3 -editor [map]` opens Open Work Work's own editor in the same window. Its menus,
  toolbar icons, dialogs and messages are World Editor's, read from your Warcraft III files in your install's
  language. Open a map and see its terrain with markers for its doodads and units, its pathing and its regions; drag
  or delete placements with undo and redo; save it (a map saved without changes stays the same byte for byte) and
  start it in the game with Ctrl+F9. Releases leave the editor out until its version 1.
- **The map editor raises and lowers the ground.** World Editor's terrain palette is in the editor, its brushes,
  shapes, sizes and icons read from your Warcraft III files: Raise, Lower, Plateau, Noise and Smooth paint the map's
  heights while the mouse button is held, and the terrain redraws as you paint. A stroke is one step of undo, doodads
  and units move up and down with the ground under them, and a saved map keeps the new heights. The minimap is not
  recomputed yet.
- **The map editor keeps a map's pathing up to date.** Where you raise or lower the ground, move a doodad or delete
  one, the editor rebuilds the map's pathing (where units walk, build and swim) the way World Editor 1.29.2 does,
  from the terrain, the doodads and your Warcraft III files' tables. Undo puts the old pathing back, and the pathing
  view shows the change. Doodads changed in a map's own object data still block what the standard ones block.
- **The map editor paints ground tiles and blight.** The terrain palette's Apply Texture shows the map's own tiles,
  each with its texture's picture and name, and Blight. Painting a tile varies its look the way World Editor does,
  painting blight shows it on the ground at once, and the pathing follows both. The editor now draws a map's blight,
  which it did not show before. Smooth evens the ground with the weights from World Editor's data, and with Shift
  held it uses that data's reverse weights.
- **The map editor builds cliffs, ramps and water.** The terrain palette's Apply Cliff raises and lowers the ground
  by one or two cliff levels, digs shallow and deep water, and lays a ramp down a cliff. Cliff Type picks which of
  the map's cliffs a brush builds. Cliffs never jump more than two levels from one corner to the next, the water's
  surface and shore follow the level you started on, and units walk, swim or stop where the new pathing says.
- **The map editor changes a map's tileset.** The new Advanced menu has World Editor's Modify Tileset: pick another
  tileset and the map's ground turns into that tileset's matching tiles and cliffs, or turn on a custom tileset to add,
  remove, reorder and swap in tiles from any tileset, up to 16. Replace Tiles and Replace Cliff Type move everything
  on one tile or cliff type to another. The viewport redraws the map with the new textures, the pathing follows, and
  undo takes it all back. Apply Texture also has Boundary and Remove Boundary, which close the ground to every unit.
- **The map editor places doodads and destructables.** The new Layer menu switches the palette to World Editor's
  Doodad palette: pick a category such as Trees/Destructibles, then an object from the map's tileset by name, and
  click the map to place it. Each one gets World Editor's variation, facing and scale, sits on the ground or floats
  on water, blocks the pathing under it, and Undo takes it back. Placed objects show as markers and move and delete
  like any other.
- **The map editor keeps a map's ground shadows up to date.** Where you raise or lower the ground, build a cliff, or
  place, move or delete a rock or another doodad that casts a shadow, the editor bakes the shadows on the ground
  again, the way World Editor 1.29.2 does, from the cliffs' and doodads' own models and the sun in your Warcraft III
  files. A map you only open and save keeps its shadows exactly, and Undo puts the old ones back.
- **The map editor saves a changed map with a new minimap.** When you change the terrain or move, place or delete
  doodads and units, saving draws the map's preview again the way World Editor 1.29.2 does: the ground, cliffs,
  water and doodad marks in the colours from your Warcraft III files. It also places the icons for gold mines,
  neutral buildings and start locations where they now stand. Custom Game and the LAN screens show the new picture.
  A map you only open and save keeps its old preview exactly.
- **The map editor shows trees, doodads and units as their models.** The markers are gone: every placed tree,
  rock, building and unit stands on the map as it does in the game, with its variation, facing, size and team
  colour, and start locations look as they do in World Editor. You still click a model to select it and drag it to
  move it. The doodad you're about to place shows under the pointer, and shadows change on screen as you edit.
- **The map editor edits a map's properties.** The new Scenario menu opens World Editor's Map Properties dialog on
  its description, options, size and camera bounds, loading screen or prologue screen page. Change the name, author,
  texts, map flags, fog, weather, environments and game data set, or move the camera bounds with the arrows, and OK
  makes it one change that Undo takes back. The texts go into the map's string file as World Editor keeps them, so
  a saved map shows them in the game.

## 0.2.0 (2026-12-02)

One file to start the game on Windows, Linux and the Steam Deck. Every player in a LAN game needs this
same release, and saves from 0.1.0 no longer load.

- **One download that starts the game, on Windows and Linux.** On Windows, `Open-Work-Work-Setup.exe` installs
  without an administrator prompt, puts Open Work Work in the Start menu and on the desktop with an uninstaller in
  Settings > Apps, and starts it. On Linux and the Steam Deck, `Open-Work-Work-x86_64.AppImage` is one file to start,
  with everything it needs inside, and replaces itself when you update. The `.zip` and `.tar.gz` stay for copies
  unpacked from them.
- **Windows finds Battle.net's Warcraft III (Legacy) by itself.** Battle.net installs it wherever your game library
  is, such as `D:\Warcraft III (Legacy)`, and the first start used to list only Reforged there and ask you to
  choose the folder. It now reads where Battle.net put it, on any drive.
- **Open Work Work has its own icon and name on Windows.** The taskbar, Alt+Tab, Explorer and Task Manager show the
  castle emblem and "Open Work Work" instead of a blank window icon and no title.
- **Maps with many doodads play.** A map that places more than 16,000 doodads and trees, such as Elder Siege
  Defense, showed only black: its units never appeared. The game now has room for 32,768, and units in such big
  maps make their sounds where they are instead of somewhere else on the map.
- **Large custom maps download in the map browser and travel to LAN players.** The map browser no longer marks maps
  over 128 MB *too large*: a 177 MB map downloads like any other. In a LAN lobby the host sends such a map to players
  who lack it, writing it to disk piece by piece instead of holding it in memory. A joiner whose map path has a space,
  as most maps from the map browser have, now counts as having the map, so the host's Start button comes on.
- **Melee games no longer threaten to reveal you from the first second.** Every skirmish and LAN game showed a
  `CRIPPLE_TIMER_HUMAN` countdown and a `CRIPPLE_WARNING_HUMAN` line at the start, although you had a Town Hall.
  The countdown now starts only once your team has buildings left but no Town Hall, Great Hall, Tree of Life or
  Necropolis (a Keep or Castle counts), its texts come from your game's own language files, and when it runs out
  your enemies see what your units see until you build a new one.
- **Saved games keep the alliances the map changed.** When a campaign or custom map made players allies, shared
  their vision or control, or turned a neutral hostile, loading a save put every alliance back to how the map
  started. Saves now keep them; saves from earlier versions no longer load.
- **Map scripts that name a unit type now work as in Warcraft III.** Triggers that create a unit, send a worker to
  build, or gather every unit of a type by its name (`"footman"`, `"barracks"`) did nothing before. "Convert
  Unit-Type To String" now gives that name, or `custom_h000` for a map's own unit, instead of the four-letter code,
  and a four-letter code is no longer taken for a name.
- **Triggers can train, upgrade, research and build through orders.** A map's "Issue Train Order" and "Issue
  Upgrade Order" actions, for one unit or a whole group, and orders such as `"footman"` to a Barracks, `"keep"` to
  a Town Hall or `"barracks"` to a worker now queue the unit, start the upgrade or research, or send the worker to
  build; before, they did nothing. Every Warcraft III order now has its real number, so a trigger waiting for a
  worker's "harvest" or "return resources" order sees it, and a name that is no order no longer passes for one.
- **Triggers that pick units into a group get only the units they found.** Picking units in range, in a region,
  of a player, of a type or selected into a group that already held units used to keep the old ones too; now the
  group holds just this pick, as in Warcraft III. The counted forms no longer stop early either: Warcraft III
  1.29.2 ignores their count, and maps were made with that.
- **Map scripts can pass an `and`/`or` condition to a function again.** A trigger that called a function with a
  condition such as `u != null and IsUnitEnemy(u, p)` followed by more arguments handed the function the wrong
  arguments and stopped with a script error, so its action never happened. The function now gets every argument,
  and the second half of an `and`/`or` is skipped once the first half decides the result, as Warcraft III does.

## 0.1.0 (2026-12-02)

The first release. Every player in a LAN game needs this same release; the game offers newer ones itself.

- **Warcraft III on Linux, Windows and the Steam Deck.** Open Work Work plays Reign of Chaos and The Frozen Throne
  (campaigns, skirmish, custom maps and LAN) from your own copy of the game: the 1.29.2 Legacy install or the
  original CDs. It is a Warcraft III–only fork of OpenRealm. Each release has
  `open-work-work-linux-x86_64.tar.gz` (also the Steam Deck's), `open-work-work-windows-x64.zip` and
  `SHA256SUMS.txt`, and `openwarcraft3 -version` prints which one you have.
- **No terminal needed to start.** On the first start the game finds your Warcraft III files by itself: Battle.net
  installs, Wine, Lutris, Bottles, Heroic and Steam prefixes, your home folder, SD cards and USB drives. Pick the
  one you want and press Play, choose a folder, drop it onto the window, or browse to it inside the game, which is
  how Steam Deck Game Mode does it. It looks like Warcraft III's own menus, drawn with the art of the install it
  found, and works with mouse, keyboard or controller. Point it at Reforged, a folder without the game files or a
  damaged copy, and it says exactly what is missing. Your choice is remembered, and The Frozen Throne starts when
  it is there.
- **LAN games across Linux, Windows and the Steam Deck, like the original.** A player who joins without the host's
  map downloads it in the lobby, and the lobby chat shows the progress. The host's Start button stays off until
  everyone has the map. Downloaded maps go to your own `Maps/Download` folder, and maps you put in `Maps` (in
  `~/.local/share/warcraft-3/` or `%APPDATA%\warcraft-3\`) show up in the game lists.
- **Multiplayer games start for everyone at once.** Whoever finishes loading first waits on the loading screen,
  which says "WAITING FOR OTHER PLAYERS", until every player is in, as in the original, and each player's row
  fills as that player loads. A player stuck loading for five minutes is left behind.
- **A LAN player whose game crashes can come back.** When a player's game crashes, their PC dies or they quit by
  mistake, the others keep playing and see that the player lost the connection. The host holds the slot for 10
  minutes (`sv_rejoin_minutes`; 0 gives it up at once, as the original did). The player starts the game again,
  finds the running game in the Local Area Network list marked "in progress - rejoin" and joins it straight into
  their own slot, with their units, gold and buildings and the camera at their base. Only that player can take the
  slot back; if nobody comes back in time, the map's own leave rules apply. A host crash still ends the game.
- **Find and download custom maps without leaving the game.** **Online Maps**, above the map list of LAN Create
  Game and in the single-player custom game, opens a Warcraft III-style browser for epicwar.com: search by name,
  sort by newest, most downloaded or best rated, filter by player count, and see each map's preview, author, game
  version, size, players and description. **Download** stores it in `Maps/epicwar/<map name>/`, and **Use Map**
  takes you back with the map selected. A map you already have, by the site's id or by its exact content anywhere
  in your Maps folders, shows green and is never downloaded twice.
- **Protected custom maps open.** Map makers scramble their maps with protectors that Warcraft III does not mind,
  and Open Work Work used to refuse them. They are now read the way Warcraft III reads them, so a map such as
  Castle Fight v1.14b from epicwar.com shows its name, players, description and preview in the map list, and plays.
- **Maps made with the Reforged World Editor play on your 1.29.2 data.** Footmen Frenzy Solo 1.7 starts with its
  terrain, buildings, units and setup dialogs, and spawns, bounties and hero stats follow the map's script.
  Reforged frame UI, skins and the abilities and units only newer data has stay missing, and the map's observer
  slots cannot be taken.
- **Long spawn games keep going.** Footmen Frenzy-style maps no longer stop after about two thousand units, after
  4,096 waits or timers, or after 4,096 triggers, and units ordered in big waves walk to the right place. The
  host's simulation is about twice as fast with thousands of units.
- **Many units no longer freeze a joined LAN player.** Big updates, such as a spawn map with hundreds of units, are
  split into small packets and put back together on arrival, instead of going out as one packet too large to send.
- **Big battles render several times faster.** Units of the same kind are drawn together in one batch, a crowd
  that moves in step is animated once instead of once per unit, and unit shadows and minimap dots no longer cost a
  draw each. With 2,000 units on screen the frame rate went from 36 to 158 on a laptop's integrated graphics, and
  from 36 to 147 while they all walk. Units look the same: team colours, transparent parts, fog of war, selection
  circles and shadows.
- **The host's game runs on its own CPU core.** When you host or play alone, the simulation runs beside the
  drawing instead of taking turns with it, so a big battle no longer makes the picture stutter ten times a second.
  With 2,000 units on a laptop the host draws 277 frames a second instead of 116, and holds a 120 FPS cap instead
  of dropping to 68.
- **Real-time shadows, as an option.** Options → Video → Unit Shadows offers Off, Classic and Real-time in the
  game's own menu. Classic stays the default and is the original look: each unit, building, tree and item draws
  its shadow texture, and the map's baked shadows of doodads and cliffs show too. Real-time casts every model and
  cliff from the day/night sun, so shadows follow the time of day and fall over units and buildings. It doubles
  the graphics chip's work, so it costs frames where that chip is the limit.
- **The game updates itself, so a LAN group stays on one version.** A release looks for a newer one when it starts
  and offers it in the main menu, in Warcraft III's own dialog, with mouse, keyboard or controller (a Steam Deck in
  Game Mode needs no keyboard). Yes downloads it, checks it against the release's SHA-256 and puts it in place at
  the next start, or right away with Restart now. The box says when the new version cannot play LAN games with
  yours. Your Warcraft III files, settings, saves and maps are never touched. Offline, nothing is shown, and
  `seta cl_update_check 0` turns the look off.
- **Tomes work as in the original.** A Tome of Strength, Agility or Intelligence keeps its point through level-ups,
  saved games and Heroes carried to the next campaign map; it used to be gone at the Hero's next level. A Hero with
  a full inventory can buy tomes and other items that are used when acquired.
- **The LAN map list is lighter.** It reads the selected map's preview only when the selection changes, not 30
  times a second, and a folder whose path would not fit is left out instead of shown under a cut-off name.
- **What differs from the original, written down.** The README compares Open Work Work with Warcraft III 1.29.2
  feature by feature, and [What plays and what differs](docs/games/warcraft-3/progress-report.md) lists every
  known difference.

