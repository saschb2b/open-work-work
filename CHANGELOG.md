# Changelog

Open Work Work's releases, newest first. Bugs and ideas go to
[GitHub's issues](https://github.com/saschb2b/open-work-work/issues). Every pull request adds its entry as its own
file in [changelog.d/](changelog.d/README.md); a release folds those files, and what is still under `## Unreleased`,
into `## X.Y.Z (YYYY-MM-DD)`.

## Unreleased

## 0.24.0 (2026-12-26)

A LAN game goes on when its host leaves or crashes, and multiplayer games start several seconds sooner. A game you play alone saves itself every five minutes, and a double click on a replay plays it. Computers and creeps pick their targets, cast their battle spells and use their items as in Warcraft III 1.29.2, and a building in the fog stays as you last saw it. Everyone in a LAN or Internet game needs this version, and saved games and replays from older versions no longer open.

### Highlights

- **A LAN game goes on when its host leaves or crashes.** Another player's computer takes it over by itself, and the
  others follow within seconds. When the host leaves on purpose, nothing is lost. After a crash the game goes back a
  minute at most, and the old host can come back into its slot. The next host needs the same system, Windows for example.
  You can turn it off on the Multiplayer page of Options. Games over the Internet still end with their host
  ([how it works](docs/architecture/host-migration.md)).
- **A game you play alone saves itself.** Every five minutes, and as a campaign mission begins, so a crash or a forgotten
  save no longer costs the whole mission. The last three stand first in Load Saved Game, and your own saves are never
  touched. A choice under that list sets it to 10 or 15 minutes or turns it off. All saves are six to eight times smaller
  and take less time to write. The first two acts of the bonus campaign have no automatic saves.
- **Multiplayer games start several seconds sooner.** On Lost Temple everybody was ready after one to two seconds instead
  of about eight, and a guest who rejoins gains the same time. A multiplayer save reaches the other players at once: on
  Lost Temple it takes a second instead of 38. The replay that guests get at the end of a game comes the same way.
- **A LAN game of another version says who has to update.** Its row in the list names the version, and Join tells you
  whether you or the host has to update. Until now Join did nothing for ten seconds and then said "You were disconnected
  from the game." A player whose older version cannot tell gets the reason from an up-to-date host, and the host reads in
  the lobby who could not join ([which versions play together](docs/architecture/lan-versions.md)).
- **A double click on a replay plays it.** Replay files (`.owr`) have the game's icon, and one that somebody sent you
  plays from wherever you saved it. You can also drop it on the game's window. On Windows, run the new installer once
  for this: a copy that updates itself does not change what a double click does.
- **Units pick their targets as in 1.29.2.** Your idle unit goes for the enemy who fights it or your other units before one
  that is nearer. A computer's army goes for what its weapons hurt most, for the badly wounded and for Healing Wards, and
  leaves summoned units for last. Creeps leave a building for the units that attack them, and shoot at a flyer over their
  camp. A unit that is hit or called to help takes up to a quarter of a second to answer.
- **Computers and creeps cast battle spells and use items as in 1.29.2.** A Tauren Chieftain stomps with three enemies
  beside him, a Paladin raises his shield at the first blow and a Raider nets a wounded Hero from afar. A Hero reads a
  Scroll of Protection for a friend in need and catches an enemy Hero in a Soul Gem. Many items used to stay in the pack.
  Heals, blessings and wards still follow rules of our own.
- **A building in the fog stays as you last saw it.** An enemy's building that is finished, upgraded, given away or
  destroyed out of your sight no longer shows it: you see it as it was, on the minimap too, until you scout its place
  again, as in 1.29.2. The game sent what had really become of it, so a cheat program could read that too.
- **Circles and burn marks that a map lays on the ground are drawn.** Whatever a map makes with `CreateImage` and
  `CreateUbersplat`, such as the burn mark of the largest bomb in Bomber Command, lies where 1.29.2 has it: under or over
  shadows, on the water or on its bed, in fog and for one player alone. None of it was drawn. A saved game and a replay
  keep it.
- **Blight leaves dirt behind.** The ground under it, and here and there beside it, turns to the map's dirt for good, as in
  1.29.2, also for a map's `GetTerrainType`. The old grass came back when the Blight went.

### LAN, internet and replays

- **Two players hold a copy of a LAN game, in case its host is lost.** The copy is a minute old at most and shows the whole
  map. A game with *Host Keeps Saves* does without.
- **No computer in a game is told any more what an unseen enemy is up to.** The first Hero, spell or building of each
  kind was announced to every player's computer by its name, and the start of a game gave away the race of an opponent
  who had chosen Random. The game never showed it, but a cheat program could read it. All that a map can bring is now
  named while it loads, the same for everybody.

### Interface, options and minimap

- **Load Saved Game says when saves are from another version.** They were left out without a word. The Load Game panel in
  the game shows all of your saves now, not only the first dozen or so.
- **Every save keeps what a map stored.** A save with brackets or umlauts in its name, such as one named after
  (4)LostTemple, lost the map's own stored data when it was loaded.
- **The bar of a Human building site shows how far the site is, also when several Peasants raise it.** It was empty
  in the first half minute of a game and fell behind the site later.
- **F5 selects your fifth Hero.** With fewer than five Heroes it still puts the camera back to its usual distance.
- **A replay that does not open says why.** The map is not on this computer, the file is damaged, or it was recorded
  with another version of the game. Until now nothing on the screen said so.
- **A game that cannot load brings you back to the menu at once.** When its map was missing or damaged, or the host left
  while you loaded, the loading picture stood for up to two minutes.
- **The menu's message boxes are as tall as their text, as in 1.29.2.** A long message ran under the OK button, and a short
  one had a box that was too large.

### Computer players and creeps

- **Computer Heroes buy what they need.** At a shop they take a Scroll of Town Portal, an orb if they cannot strike at the
  air, then a Potion of Healing, one thing a visit. Before, they bought again and again until the pack was full.
- **A computer led by a map's triggers alone casts and uses its items too.** Without an AI script its Heroes never opened
  their packs.
- **A struck creep wakes whoever is near it.** Strike one that has followed you to another camp and that camp joins in.
  Before, only creeps from near its own home heard its call.

### Units, combat and sight

- **A unit in a fight of its own looks round every second for a better target.** A Footman at a Farm turns to the Footman
  beside him, and a Beastmaster's Hawk goes for the Gryphon Rider before a Footman.
- **A shop serves as far as in 1.29.2.** Its reach goes from its middle to the edge of your unit. The size of the building
  came on top, so you could buy from about a Farm's length too far away.
- **A Mortar Team spares your own units.** It picks an enemy with few of yours around him, and leaves one alone who stands
  among three of them.
- **Units stuck behind the front go round it.** The last ones of an army no longer walk up and down behind the fight.

### Custom maps and scripts

- **A map learns which item each shop sold.** When two shops sold in the same moment, `GetSoldItem` gave the second item to
  both triggers.
- **A map can turn a unit's head to another unit.** `SetUnitLookAt` points a unit's head or chest at a target and keeps
  it there while both move, as in 1.29.2, and `ResetUnitLookAt` lets it go. Both did nothing.
- **Two more kinds of pathing for map scripts.** `IsTerrainPathable` tells where a harvesting worker and an amphibious unit
  may not go, as in 1.29.2. It called the whole map open to both.
- **A script's arrays end at element 32767, as in 1.29.2.** A map that wrote past the end found its value there again
  later. Now nothing is kept there, and the element reads as empty.

### Looks and sound

- **Blight stays off water, cliffs and rock.** A hole in it is as wide as in 1.29.2, and cleared Blight leaves no black strip
  at its northern edge.

### Fixes

- **A loaded LAN game is no longer dark.** Everybody's screen stayed as dim as behind the "Saving Game..." box until
  somebody paused the game and went on, and single units or a gold mine could be missing.

## 0.23.0 (2026-12-24)

Two new computer opponents wait in the lobby: Hard, who gathers what you gather, and Master, who beats Insane. Armies set out together and file through narrow gaps, the View Replay screen finds a game by its map, its players or the day, and you choose whose chat you see. On a weak Wi-Fi link a LAN guest's orders no longer get lost. Saved games from older versions no longer load.

### Highlights

- **Two new computer opponents, Hard and Master.** Choose them in the list of a lobby slot. A script of our own plays both,
  with all four races. Hard gathers what you gather and won 13 of 16 test games against Normal. Master has Insane's double
  income and won all 16 against Insane, so it is for players who beat Insane.
- **An army sets out together, files through a narrow gap and walks on when a tree falls.** On an attack-move or a move
  behind Shift the units of a group started one after the other, on big maps the last of twelve five to ten seconds late.
  In a narrow way out of a base they waited for the ones behind, who could not get past them, so half of an army stayed at
  home. And each tree that fell and each building that went up anywhere stopped every unit on a long way until its route
  was worked out anew. Computer players' armies did the same and took minutes to leave their own base. A unit whose place
  in the group lies behind a wall now walks there too, and a second click a little beside the first stops nobody.
- **Find a replay by its map, its players, a race or the day.** The View Replay screen has a search box that looks
  through every folder and forgives small typos: `tempel cora` finds the game against Cora on Lost Temple, `14.12.` every
  game of that day. Each replay says its map, players and length beside its name, and the list sorts by date, map or
  length ([the replay list](docs/replay-list.md)).
- **Choose whose chat you see, and mute a player for good.** Options, Multiplayer has "Chat From:" with everyone, allies
  only or nobody. `/mute NAME` in a game or a lobby hides that player's lines and minimap signals now and in every later
  game, until `/unmute NAME` or a click in the main menu's list of muted players. The mute goes by the name, since a LAN
  game knows players by nothing else, and the list stays on your computer. The game's own messages and a map's chat
  commands work as before ([how it works](docs/games/warcraft-3/chat.md#whose-chat-is-shown)).
- **An undead computer's Ghouls defend their town.** They leave their trees for whoever attacks it and go back to work once
  he is gone, as in 1.29.2. Ours went on chopping while the town burned. A Ghoul called to an attack brings its lumber home
  first.
- **A building site waits when its first builder leaves.** Peasants who help him look for him once a second. Until one of
  them takes his place the building stands still and costs nothing, and then it goes up at the speed of one worker until
  another helper comes or goes, as in Warcraft III. A builder who was stunned comes back as a helper.
- **Scoreboards have the size and the place of 1.29.2.** A multiboard is as wide as its columns need, and the last letter
  that fits a cell is drawn whole. A leaderboard is as tall as the map made it and stands in line with the multiboard
  above it. The rows of both have their shadow, which was missing.
- **Everybody in a LAN or internet game sees the map's closing scene.** A map can leave a movie or a model scene for
  the end of its game. Only the host saw it, and a model scene cut into the running game. Now it comes on every
  player's machine when that player's game is over, before the score screen's buttons, as in 1.29.2.

### LAN, internet and replays

- **A lost packet no longer costs a LAN guest an order.** Orders, selections and chat lines were sent once, so on a weak
  Wi-Fi link a unit now and then ignored a click, and nothing said why. They are repeated now until the host has them, in
  the order you gave them. The same goes for what the host answers: the command card and the info panel no longer stay on
  the unit you had selected before, and no chat line gets lost
  ([how it works](docs/architecture/lossy-start.md#in-the-game)).
- **Saved replays can carry their map and players in the name.** On the View Replay screen, Automatically Save Replays
  has a third choice that names a file `2026-12-14 Twisted Meadows, Anna and Ben vs Cora`. The original's name by date and
  time stays the default. A second game saved within the same minute no longer replaces the first.

### Interface, options and minimap

- **The game timer no longer stands in the middle of "No Upkeep".** When your food crosses an upkeep limit, the elapsed
  time moves down a line, below the message under the clock, and goes back when the message has faded.
- **Buttons, titles and their shadows stand where 1.29.2 has them.** Texts in the middle of a box moved up a pixel or two:
  the buttons at the top, gold and lumber, the titles of boards and dialogs. A title no longer has a ghost of itself beside
  it. The label over the unit under the cursor is a tenth larger.

### Computer players and creeps

- **A computer whose Gold Mine is empty looks for a new place to expand.** Ours took the next mine on the map for its
  town's, however far away, and could stay without gold for the rest of the game. As in 1.29.2, a town now only has a
  mine its workers can walk to.
- **A computer's wounded units step back as in 1.29.2.** One that a Rifleman or a tower hits walks out of his reach, where
  it only went a short step. A badly hurt Hero runs from the enemy who hits him, no longer from anybody who stands near.

### Units, combat and sight

- **A Wisp no longer stands in front of a tree it cannot get to.** Sent into the middle of a wood it now takes a tree at the
  edge, and when its tree falls it goes to the next one it can walk to, not to one behind a cliff. As in 1.29.2 it stops
  when there is none. A Night Elf computer's lumber came in too slowly because of this.
- **The strike out of Wind Walk always hits.** Evasion, Curse and Drunken Haze could make a Blademaster miss with it, and
  he then stayed invisible beside his target.

### Custom maps and scripts

- **Buildings that a map moves stand on the building grid.** A map that moves a building with SetUnitPosition now gets it
  where Warcraft III puts it, beside another building or a unit in the way and never across them.
- **Custom maps hear when a repair is interrupted.** A repair that a stun or a pause cuts now ends and begins again with
  its spell events, and a Peasant who takes over a building site gives himself the repair order.
- **A computer script that asks for a building it cannot pay is answered as in 1.29.2.** `SetProduce` returns true and the
  worker gets the order, which comes to nothing. Ours returned false, so a script could stop at that step for good.

### Looks and sound

- **An Earthquake in the fog no longer shakes the ground on your screen.** Only players who see the spot see it move, as
  in 1.29.2, so a modified game cannot read where it was cast either.
- **A map's lasting craters stay.** A script that stopped its other ground effects took them away too.

### Launcher and website

- **The homepage shows how the computers play.** A new section lists the levels with the script and the income of each,
  follows one test game in pictures and counts how many of our test games end with a winner
  ([docs/website.md](docs/website.md#the-computer-opponents-section)).
- **The release notes on the website show their pictures.** Every page of them had only the descriptions where the
  pictures belong. On the parity page the first days of the chart are lightly shaded instead of black.

### Fixes

- **39 maps of the German game have their names back.** Twisted Meadows (Wiesenwogen), Garden of War and others stood in
  the map list as `TRIGSTR_001`, because their string files begin with a mark that Blizzard saved in the wrong encoding.

## 0.22.0 (2026-12-24)

Computers fight as one army, defend their town and finish their games, and in a team game you see what your allies are planning. Health bars can show whose unit it is, a drag box can leave your workers out, and your Hero's items take the keys you choose. Auras, nets, transports and dying mines follow Warcraft III 1.29.2, and more custom maps run to the end, Random Farm TD among them. Everyone in a LAN or Internet game needs this version, and saved games and replays from older versions no longer open.

### Highlights

- **A computer's army fights as one, defends its town and finishes its games.** Its leader picks the enemy and sends the
  whole group at it together, the others wait when a unit falls behind, and an army in flight turns on its pursuers near
  its home, as in 1.29.2. It weighs a fight by the levels and the life of everybody near by, and after a lost attack it
  comes home and leaves again. The units it keeps at home go together for whoever attacks the town, and a serious attack
  also calls back the army on its way and brings its computer allies. Ours arrived one by one, stood still beside their
  burning buildings and hardly ever ended a game. In test games on Echo Isles an Insane computer won 31 of 32 against an
  Easy one, up from one.
- **See what your allies are planning.** In a team game you see your allies' cursors in their colors, the order or
  spell each is about to give, the building each is about to place and what they have selected. It is on from the start:
  Options has a new page, Multiplayer, where you turn off what you do not want to see. Its last box hides your own plans
  from your allies. Enemies and observers never see any of it
  ([docs/games/warcraft-3/ally-plans.md](docs/games/warcraft-3/ally-plans.md)).
- **Health bars can show whose unit it is.** With Options, Interface, "Health Bars" on "By side" your units have green bars,
  allies teal, neutral units and creeps yellow, enemies red, and the length alone says how much life is left. "Blue and
  orange" does the same in colors that players with any kind of color blindness can tell apart. As in 1.29.2 the bars go
  from green to red until you change it.
- **Select your army without its workers.** Tick "A drag box leaves workers out" on the Options page Interface, and a box
  over a fight beside a gold mine selects the army alone. A box over workers alone still selects them, and holding Ctrl
  takes everybody. On the Hotkeys page you can give your whole army a key: it takes your Heroes and every fighter and
  caster, a press for each part of a large army. Both are off until you choose them. Each player also decides whether one
  selection holds 24 units or the classic 12, in a multiplayer game up to what the host allows.
- **Choose the keys of your Hero's items.** The Hotkeys page in Options has a new entry below the four races, "Items and
  army". One pick moves all six slots from the number pad to Alt+1 to Alt+6, for a laptop without one, or give each slot
  a key of its own. A key that already does something is named before you take it, and an item's tip shows the key you
  chose.
- **Workers over your gold mines, a game timer and "Denied" are on from the start.** Over each mine you see how many of
  your workers harvest it, under the clock how long the game has run, and over a unit killed by its own side that it was
  denied. They were off until you found them in Options. You can turn each off under Interface. If you played an earlier
  version they come on once, whatever you had chosen ([docs/project-decisions.md](docs/project-decisions.md)). "Denied" no
  longer shows over a critter, or over a unit that a spell gives up, such as a Skeleton in Dark Ritual.
- **Options is tidied up, and Cancel takes your changes back.** The pages are the same in the main menu and in a game.
  Twelve settings that are only on or off have a box to tick instead of a list, with words that say what you get, and the
  other lists stand in one column. Video is about your display, with HDR Calibration behind a button beside HDR, and what
  costs frames is on Image Quality, which was called Graphics. In the main menu the changes stayed after Cancel, and
  Escape did nothing. Now both take them back, and with a list open Escape closes only the list
  ([docs/options-pages.md](docs/options-pages.md)).
- **A Goblin Zeppelin comes for the units you send aboard.** They used to walk all the way under it while it stood
  still. Now it flies to the nearest one, takes one after the other and then goes on with its own move or patrol. Sending
  a unit or the Zeppelin elsewhere calls it off, as in Warcraft III. A Siege Engine fills four of its eight seats again and
  a Mortar Team two, and wards and uprooted Ancients stay outside. A Transport Ship comes as near as the water lets it and
  no longer crosses the shore for a unit.
- **Blight kills its trees, and Gargoyles turn to stone.** Trees on Blight get Warcraft III's own dead bark and leaves for
  good, also when a Ghoul chops them, and a tree just outside it stays green. They only had a green tint. Gargoyles come
  down in a cloud of dust and harden, and burst the stone, whose pieces stay on the ground for a while, before they take
  off. They used to switch from one shape to the other at once.
- **Random Farm TD no longer fades to black.** The map checks its version by a `GetHandleId` and expects the number
  1.29.2 gives there. A destroyed object's number now goes to the next object once nothing in the script names the old
  one, and a camera location takes one number, not one for each player, as in 1.29.2. Line breaks work in every map's
  texts: a floating text or a board with `\n` showed the two characters, as this map's difficulty circles did. Save codes
  that use a `\` or a `"` now come out right too.
- **Copy Warcraft III from another computer at home.** Switch on "Share files on my network" in the launcher's
  Settings on the computer that has the game, and the launchers on your other computers offer to copy its files. Each
  one asks before it copies, and a stopped copy goes on where it was
  ([docs/launcher-lan-share.md](docs/launcher-lan-share.md)).

### LAN, internet and replays

- **In a co-op campaign each player keeps their own options.** The guest's camera distance, hotkeys, Quick Cast,
  subtitles, game timer, Modern HUD and selection rules took over the host's as the guest joined, or went with them.
  An error line now shows only on the screen it belongs to, both players see the end of a scene and the messages of a
  paused game, and a guest that loads the map before the host no longer takes the host's place.
- **Tampered games and broken replays no longer crash yours.** What a host names, how long its texts are and the size
  and order of its panels are checked before your game uses them, and what does not exist is left out. A guest in the
  lobby can no longer crash the host, and two kinds of broken replay file no longer crash View Replay.
- **Other computers on your network can no longer interfere with a game you host.** While you hosted, or played alone
  after opening the LAN list, your game took messages from any computer that could reach it. It now listens to its own
  server alone.
- **An option you change in a LAN game always reaches the host.** Quick Cast, the game timer and the other options the
  host follows were told once. When the network lost that message, the old choice stayed until the game's end.
- **A lost packet no longer crashes a guest while someone speaks.** In a LAN game or a co-op campaign the crash could
  come when a hero's line changed. The guest's replay now also has every line.
- **A computer that hangs for more than ten seconds no longer ends your own game.** You landed in the menu with "You
  were disconnected from the game.", as a host and in single player.
- **`/squelch NAME` in the chat hides what a player writes, and `/unsquelch NAME` lets them back in.** The player's
  minimap signals are hidden too, and nobody but you notices. `/ignore` and `/unignore` do the same, as in 1.29.2, and
  `/hideminimapsignals` hides everybody's signals but your own until you enter `/showminimapsignals`.
- **The Share Units box in the Allies menu is grey until you tick Ally and Share Vision.** Boxes that take no click were
  drawn like the others, and Share Units ticked the other two along with itself.
- **View Replay tells you why a replay cannot be watched.** One from a version this one can no longer play says
  "Incompatible Replay!", and its button is grey. It used to look like any other, and a click did nothing. A replay
  whose map is not on your computer says so too.

### Interface, options and minimap

- **A unit you add with Shift no longer takes over the command card.** The unit you were commanding stays the active one,
  as in 1.29.2, also when a map's script adds a Hero to your selection. With several units selected the green frame
  shows what any of them does, so Gather stays framed while one of your Peasants works in the mine.
- **Select an ally's building to see what the ally has.** The panel shows their name, gold, lumber, food and upkeep, as
  1.29.2 does, as long as they share their sight with you.
- **The info panel tells a creep's level and what a unit is.** Under the name it reads `Level 3` for an Ogre Warrior,
  `Level 1 Mechanical` for a Goblin Zeppelin and `Mechanical` or `Tauren` for your own units, as 1.29.2 does. Only
  undead units and the Orc Transport Ship had that line. The experience bar is there for your own Heroes only; another
  player's Hero shows its level and class as plain text.
- **The info panel shows what auras and curses do to a unit's damage.** Trueshot Aura, Command Aura, War Drums, Inner Fire,
  Roar, Cripple, Howl of Terror and Soul Burn add up with the items to one green or red number beside the damage.
- **A selected mine shows how much gold is left, and counts down.** An Entangled and a Haunted Gold Mine now show their
  gold in the info panel, an opponent's too, and the number follows the mining as in 1.29.2. A plain Gold Mine's number
  used to stay as it was when you clicked it.
- **A Burrow, Zeppelin, Meat Wagon or Entangled Gold Mine shows its passengers as 1.29.2 does.** Large icons with a life
  bar and the unit's description, all of them in reach, where the last ones used to lie behind the inventory.
  Opponents no longer see who is inside ([the panel](docs/games/warcraft-3/hold-panel.md)). A full transport shows no
  Load button and an empty one no Unload.
- **Command buttons, items, passengers and Hero buttons have the size and place of 1.29.2.** The icons are a little
  larger and fill their sockets in the console. The green frame on a button is now the game's own picture, a deeper
  green that lets the icon's border shine through. Maps that bring their own picture for it get theirs.
- **The green frame on a unit's buttons shows what it does now.** Immolation, Defend, Unburrow, Uproot and autocasts no
  longer keep the frame while they are on, and towers and Orc Burrows no longer show Stop lit. An Archmage has it on
  Blizzard from the order to the last wave, and a Meat Wagon on Get Corpse while it walks to the body, as in 1.29.2.
  Bladestorm's button is gone while the Blademaster spins.
- **A spell that is still on has a dark button.** Wind Walk, Divine Shield, Avatar and Chemical Rage go dark while they
  last, and Divine Shield can no longer be cast into itself. Garithos's Avatar works now.
- **Pillage and Sacrifice show what they still need.** A Grunt's, Raider's and Peon's Pillage is a dark button before its
  research, where it was missing, and an Acolyte's Sacrifice is dark until a Sacrificial Pit stands. In a custom map any
  ability can wait for a building this way.
- **A Hero that a map gives you gets the button place he has in 1.29.2.** He always went to the end of the row. The keys
  F1 to F4 follow the buttons.
- **A creep camp's disc stands where 1.29.2 puts it and stays there.** Two camps close to each other shared one disc,
  and it moved as creeps died. Now each camp has its own, a camp of buildings too, until you see the place empty.
- **The main menu listens to the keyboard on every page.** The white letter of a button presses it in Options, in the
  game list and in the save list too, Tab goes from button to button and Return presses the lit one, as in 1.29.2. A
  long name stays inside its text box, and a window that opens under the mouse lights the button under it at once.
- **The game timer no longer stands in the title of an open window.** Game Speed is grey now where you can't change it.
- **The pointer is yellow over every gold mine, whoever holds it.** It was green over your own Haunted or Entangled Gold
  Mine and red over an enemy's. While you aim an order the crosshair turns cyan over an item on the ground, as in
  1.29.2, instead of yellow.
- **A spell's circle leaves the pointer together with its order.** Attack Ground's stayed after you selected another
  unit, a spell's stayed under an item you took in hand, and a circle or a building stayed under the next order when you
  pressed its key quickly.
- **"+10", "90!" and "miss" have Warcraft III's size and start where it starts them.** They were a sixth too small and
  hung below their unit. A blow out of Wind Walk shows its extra damage, such as "40!", and a sold item its price as a
  "+125" over the seller. Floating texts of custom maps now start in the right place in windows of any shape, not only
  in 16:9 ones.

### Computer players and creeps

- **An Insane computer gathers twice the gold and lumber.** Its workers bring 20 gold for the 10 its mine loses, as in
  1.29.2. Ours was no richer than an Easy one.
- **A computer finishes an enemy who has no town hall left.** It only ever looked for town halls, so its army stayed at
  home for good while the enemy's other buildings stood. As in 1.29.2 it now goes for whatever is left and nearest on
  foot. It attacks the main hall of an enemy less than half as strong as itself, and without siege units it stays away
  from an expansion that two towers guard.
- **A computer trains on creeps and expands to gold mines that it can walk to.** It went for the camp or the mine nearest
  as the crow flies, and on Twisted Meadows and Lost Temple its army stood before trees or a cliff for the rest of the
  game. As in 1.29.2 the way on foot counts now, to an enemy's base too, and a gap too narrow for an army is no way. A
  mine that an enemy holds comes after the free ones, and an ally's is left alone.
- **Maps with the AMAI computer get an opponent that plays on.** AMAI is a computer opponent that players put into their
  maps. Its army stopped growing after ten minutes and its games had no end, because its script lost its place at every
  wait in the middle of a calculation. It now keeps building, expands, attacks and can win.
- **Games with many computer players run smoother.** Twelve of them on one map now take 40 percent less of the game's
  time, and the moments in which they all plan at once are half as long. A long game no longer stops for seconds at a
  time while a computer looks for room for a building.
- **A wounded unit of a computer goes back to the fight after it has stepped back.** It joins its army against the enemy
  the others are fighting. The wounded and the siege engines stay at home when the next wave leaves, until the computer
  needs them again.
- **A computer's army gathers behind its main hall.** It no longer stands between the hall and the Gold Mine. When the
  main hall is lost, new units and the army gather at the newest other one instead of the ruins.
- **A computer's Hero spends a skill point it had to save.** Its AI script is asked for that point again at the next
  level, as in 1.29.2. Ours asked only for the new level's skill, so the saved point stayed unused.
- **A computer player counts an upgrade it is researching as its own.** It asked for the price and tried to start it again
  on every pass until the research was done.
- **A computer leaves the units alone that its script has taken over.** A script can release a unit from its computer
  or hide it. Ours still sent such a unit to the mine, the trees, a building site or the army; as in 1.29.2 it no
  longer does. Community AIs such as AMAI scout for expansions, heal and buy items with units like that.
- **Creeps and computer players raise Defend the moment they are hit.** A Footman puts his shield up at the first
  piercing hit, which it already softens, and down three seconds after the last one, as in 1.29.2. Magic Defense in a
  custom map answers magic in the same way.
- **A creep camp has room for twelve and takes in new creeps when its first one is dead.** Its buildings belong to it
  too. That counts for a computer that looks for a camp and for who comes to help in a fight.

### Units, combat and sight

- **Every aura starts, lasts and ends as in 1.29.2.** It helps half a second after a unit got it, looks for new units
  twice a second, and its last help lasts four seconds whatever happens: the carrier dies or turns invisible, the item is
  dropped, the unit walks off. Only Devotion Aura and the Ancient Janggo did. Invisible units are helped by every aura.
- **Damage auras, Roar and curses add one whole number to every hit.** It comes from the weapon's average damage, as in
  1.29.2, so a Knight under Soul Burn hits for 14 to 20, not for half of each roll. A custom aura with a flat bonus adds
  that much damage; one of 20 used to multiply hits by 21.
- **Spells reach as far and hit as hard as in 1.29.2.** A spell at a unit counts its range from edge to edge, so Storm
  Bolt, Sleep or Devour is cast from farther away, most of all at a big target. Spells also deal and heal the fraction of
  a point that they used to drop. Units caught in Howl of Terror or Earthquake now go for the caster.
- **Healing Wave goes to whom it helps most.** It jumps to the friend that misses most life, no longer to the nearest
  wounded one. Each heal lands a quarter second after its bolt leaves, and Mana Burn burns when its bolt arrives, as in
  1.29.2. Chain Lightning no longer jumps to enemies you cannot see, and neither it nor Healing Wave stops at a unit
  that dies before the bolt lands.
- **Two Immolations, Lightning Shields or Bladestorms hit a unit as one, as in 1.29.2.** Two Demon Hunters beside one
  unit, or a Demon Hunter and a Cloak of Flames, no longer burn it twice. Nor do two Blizzards, Flame Strikes, Rains of
  Fire or Earthquakes on one place. Of two ranks the higher one takes over. Immolation burns as it is lit, not a second
  later.
- **Breath of Frost breathes a cone, as in 1.29.2.** A unit given the creeps' Breath of Frost no longer casts a Frost Nova
  that killed its target. It now breathes a cone that deals 50 damage and then 7 a second, and its own units are spared.
- **Chimaeras and Batriders leave no fire behind before it is researched, as in 1.29.2.** A Chimaera's hit leaves no acid
  at all: Corrosive Breath only opens its stronger attack on buildings. A Batrider's Liquid Fire waits for its research.
- **Ordering a spell twice no longer starts it over.** A second click on the spell a unit is already casting is ignored, as
  in 1.29.2, where it used to restart the cast. In custom maps, an order that interrupts a cast now raises the "stops
  casting" event before the order's own, with the spell's order still current.
- **Attack speed changes take effect at once.** Bloodlust, agility, Gloves of Haste or a slow now also change the attack a
  unit is in the middle of, as in 1.29.2, where they used to wait for the next one. An Orc Burrow shoots sooner as soon
  as another Peon boards. An attack no longer hits 0.1 seconds early when the last swing ended just as the weapon was
  ready again.
- **Each form keeps its own autocast.** A Druid of the Talon lands with Faerie Fire switched on or off as you left it,
  and a Crypt Fiend rises from its burrow with Web as you left it, as in Warcraft III. Both came back switched on every
  time. An order given while a Druid takes off or a Gargoyle leaves its stone waits for the end of the change, and Stop
  works during Mana Flare: the Faerie Dragon's order ends and the flare burns on.
- **A unit caught by a net, Entangling Roots or Purge behaves as in 1.29.2.** In a net it keeps its way and walks on when
  it is free, instead of marching on the spot, and it strikes only what it can reach. It cannot gather, repair, build or
  change form until then, and those buttons are dark. Entangling Roots end its order for good. A worker no longer tries to
  run from the net, and a Rifleman in one keeps his range.
- **A unit stunned in the middle of a blow starts it over.** After a Cyclone, Sleep, Aerial Shackles or a Storm Bolt it
  begins its swing, its chop or its repair anew. Before, it froze in its pose and finished the blow afterwards. A Bash or
  a Hurl Boulder on a unit in a Storm Bolt no longer frees it early, for the longer stun counts.
- **An idle unit runs from an enemy it cannot hurt.** Struck by an invulnerable unit, a Paladin under Divine Shield for
  one, it walks away as in 1.29.2, and a creep steps out of his reach while its camp stays. Before, they fought him for
  nothing.
- **Your idle units no longer run at an attacker they cannot see.** When a unit or a building near them is hit, they come
  to help only if you see who attacks it, and it calls them once every 3 seconds, not at every hit, as in 1.29.2.
- **Drinking a potion or reading a scroll is now an order, as in Warcraft III.** The Hero stops, a channeled spell or Wind
  Walk ends, and an enemy beside the Hero is attacked. Before, the Hero walked on or kept channeling, and a spell that
  waited for its target was lost. A Potion of Divinity and the Paladin's own Divine Shield no longer share a cooldown.
  Custom maps also get the spell events of the item, with the item still in its slot when it is used.
- **Three more items work, and the Wand of Neutralization is kind to friends, as in 1.29.2.** The Wand of Mana Stealing
  moves 50 mana to its Hero, the Amulet of Recall brings up to twelve of your units from a point, and the Ancestral Staff
  calls two Troll Berserkers for a minute. The Wand of Neutralization takes only the harmful spells from your units and
  only the good ones from an enemy's, and its bolt flies from unit to unit. The Stuffed Penguin can be squeezed, and the
  Wand of Lightning Shield and the Staff of Teleportation no longer take the Hero who holds them.
- **Upkeep takes its share of a bounty and of a sold item.** Both came in full, while 1.29.2 pays 42 of a 60 gold bounty
  at Low Upkeep. Fractions of a coin are kept for the next gain, so a tenth is no longer lost each time. Transmute pays
  the target's bounty twice, Pillage shows no number, and neither counts as mined gold any more.
- **You see round a unit until its death is over.** The fog closed over a killed unit or a destroyed building at once. As
  in 1.29.2 it now waits for the two to four seconds the death takes, so you see who did it.
- **A repair asks for the money first.** A worker takes a repair order only with a gold and a lumber in hand, if the
  repair costs both, and a click without them says "Not enough gold." or "Not enough lumber." Repairs are paid ahead,
  piece by piece, and stop soon after either runs out, as in Warcraft III.
- **An Acolyte is free again one second after it starts a building.** It stayed at the site for 2.3 seconds. An Ancient
  razed before it is done now takes its Wisp along, as in 1.29.2, and cancelling it still gives the Wisp back.
- **A Haunted Gold Mine that runs dry falls apart instead of dying at once.** Its Acolytes stop work, and it loses 50
  life a second, 18 seconds for a whole one, as in 1.29.2. The Gold Mine under a mine that ran dry no longer comes back.
- **The Meat Wagon loads and drops corpses as in 1.29.2.** Get Corpse and Drop All Corpses now take their cast time, the
  corpses come out one by one, and the Drop button is there only while a corpse is aboard. The wagon no longer picks up a
  unit that is still falling. In custom maps, a script's corpse orders work and raise their spell events.
- **A Graveyard's corpses lie in a circle and do not rot while it stands.** As in 1.29.2 it replaces the ones that were
  used, one every 15 seconds. Before, fallen Ghouls nearby took their places.
- **A Sacrificial Pit calls its Acolyte, and a right click joins an Archer and a Hippogryph.** The Acolyte walks in by
  itself from anywhere, and a right click on the Pit sends it there too. Before, the Pit took only an Acolyte that
  already stood beside it. With Hippogryph Taming researched, either of the two can be sent at the other, and an order
  to one of them calls it off.
- **The Blademaster stays selected through Mirror Image.** Every cast dropped him from your selection, so the next order
  went nowhere. While he is hidden he now also takes no damage and no orders, and his images form up by the way he
  faces, as in Warcraft III.
- **A Phoenix burns up and drops its egg.** It turns into the egg itself instead of dying, so its killer gets no experience
  for the bird, only for the egg. A paused one dies for good.
- **Dead Brood Mothers, Nerubian Warriors, Spider Lords and Ancient Hydras leave their young.** Spiders, spiderlings and
  hydras crawl out of the body and go on fighting, as in 1.29.2. Before, these creeps died and left nothing.

### Custom maps and scripts

- **Custom maps can wait in the middle of a calculation.** A script that waits in a function called by `set x = f()`,
  `return f()` or `if a and f()` stopped there for good, along with everything that had called it. It now goes on after
  the wait with the right value, as in 1.29.2, and a saved game keeps its place.
- **Messages and effects meant for one player reach only that player.** Many maps leave a function early for everyone but
  one player. Depending on how the map called it, nobody or everybody saw the rest.
- **Custom maps find in their hashtables what they saved there.** A point, rect or force that only a hashtable still
  named was lost, which could crash the game, and a loaded game had none of them. Texts were cut after 255 characters.
  An entry of a removed unit now reads as empty, as in 1.29.2, so maps that check for that work.
- **A long game on a busy custom map no longer uses more and more memory.** Each time a map's script asked for a unit,
  a player or a group, a small record stayed behind until the game ended. A script that does this all the time grew
  the game by 2 MB for every second of game time. Now its size stays the same, however long you play.
- **Unit indexing systems learn when a unit is removed or changes its form.** Defend's "undefend" and Immolation's
  "unimmolation" order events now come when a unit dies, is removed, decays, changes its owner or its form, is paused or
  loses the ability, as in 1.29.2, so maps that free a unit's number on them no longer run out. A new form also drops the
  abilities and the invulnerability a script gave the old one, unless the script made the abilities permanent, and a
  unit that loses Defend while it is on no longer keeps its damage reduction.
- **Custom maps hear every unit, tree and crate die at the moment it does.** A tree's trigger ran late and read a dying
  unit and a killer, and none ran for a unit or a tree the map took away. The triggers now come in 1.29.2's order. A
  tree also keeps its share of life under a new maximum, and stands again when a map restores it.
- **Maps hear what a player trains, researches and upgrades.** A click on the command card now raises the building's
  order event, as a script's order does, and both come before the payment, as in 1.29.2. A trigger that watches or
  forbids a unit works: take the gold in it and nothing begins. Cancelling an upgrade raises its order too, and a
  cancelled building dies before its cancel is told.
- **Custom maps hear of summons, mounts, sacrifices and Mirror Images as in 1.29.2.** Each of several summoned units is
  told of before the next one is made. The Archer and the Hippogryph that become a Rider, a Rider that dismounts and the
  Acolyte in a Sacrificial Pit now die instead of vanishing without an event. Their orders `coupletarget`,
  `coupleinstant` and `requestsacrifice` work, and the Pit raises its training events. An illusion enters its regions
  before it is summoned, and removing a Blademaster takes its images along.
- **Custom maps hear repairs, loading and unloading.** A worker's repair and a transport's load and unload now raise the
  spell events they raise in 1.29.2, so a map's "starts the effect of an ability" triggers see them and can stop them.
  Scripts can also order an Acolyte's and a Wisp's repair by its own order name, "restoration" and "renew".
- **Spell and item events name what they name in Warcraft III.** Avatar, Divine Shield, Wind Walk, Roar, most summons
  and other spells without a target name nobody; a trigger that acts on the spell's target hit the caster before. Raise
  Dead and Cannibalize name their corpse. The end of an instant spell, a form change, Mana Flare or Bladestorm reads the
  order that began it. An item used on a unit or at a point loses its charge after the last spell event, and an order
  given at the spell's effect ends the use and keeps the charge.
- **`SelectUnit` and `ClearSelection` raise the selection events, as in 1.29.2.** A map's "player selects a unit"
  trigger now hears a unit its script selects or deselects, not only the player's clicks. A hidden unit leaves the
  selection at once.
- **Scripts can order stunned and paused units, and hear of every stun.** An order to a stunned unit waits for the stun to
  end and is carried out then, as in 1.29.2; before, walks and spells were lost and the rest happened at once. A paused
  unit refuses every order but "stop" and goes on with its own. Order 851973 is issued as a Storm Bolt, War Stomp,
  Cyclone, Sleep and every other stun takes hold, and a walk, a fight or a worker's job is told again once it is over.
- **Orc Burrows and Zeppelins take a map's orders.** The `board` order works, and an unload order works on a Burrow too
  and lets out every unit it names, one after the other. Battle Stations and Stand Down raise their spell events, and a
  trigger that stops the Burrow keeps the Peons where they are. A Burrow fires as often as its taken seats allow, not its
  number of Peons, which counts in maps that change the size of a Peon.
- **A unit that a map puts on closed ground stays there.** It jumped to a free spot at once, up to a thousand units away,
  which broke maps that stand units on walls or in water. It now leaves with its next order, a few steps at most, or
  shoots and casts from there when nothing nearby is free, as in Warcraft III. A building type without a footprint can be
  ordered anywhere, and items that a script makes on a building or tree land beside it, where a Hero can take them.
- **Haunted and Entangled Gold Mines have gold of their own, as in 1.29.2.** A map that changes, kills or removes the Gold
  Mine under one no longer changes it. `CreateBlightedGoldmine` brings a mine with 12500 gold and finds it a free place
  beside a Gold Mine that is already there. A Gold Mine that comes back closes its ground again.
- **More of a map's orders and buff checks get the answers of 1.29.2.** Rain of Chaos, Dark Portal and a few other spells
  take their script order, an arrow order works on a unit that fights hand to hand, and Kaboom! gives up at a place where
  another unit stands. `UnitCountBuffsEx` and `UnitRemoveBuffsEx` tell buffs apart by side and kind, Heal and Healing
  Spray leave a buff to find, and area groups find Sentry Wards. A custom unit with several Phoenix Fires fires all of
  them.
- **Maps that refresh or order spells by script get 1.29.2's answers.** Taking an ability away and giving it back makes it
  ready at once. After `UnitResetCooldown` a spell is refused in the same moment and ready the next. One order casts one of
  two Wind Walks or Divine Shields, no longer both. Finger of Death answers its order. A swallowed unit raises its damage
  event each second.
- **Reign of Chaos maps no longer get units, items, trees and abilities of The Frozen Throne.** The game's tables list
  both, and a map's script that asked for one got it, named by its code. As in 1.29.2 it now gets nothing.

### Looks and sound

- **Units, geysers and critters show all their moves, as often as in 1.29.2.** An idle Footman looks about now and then,
  two swings of a fight differ, and a rare move stays rare. Units used to repeat the first stand and swing of their model,
  and a map script's request for the rare or the usual one was ignored.
- **The ground under a building fades in and out as in Warcraft III.** The stones, roots or bones it stands on come with
  the construction site and fade away when the building is gone, instead of being there and gone at once. A destroyed
  building's crater now lies on top of them, and an Ancient's roots fade as soon as it begins to uproot.
- **Spell and buff art sits where 1.29.2 puts it on a unit.** Art at a unit's feet follows the model: 73 lower on a
  Goblin Zeppelin, higher on tall buildings. A net, a heal and other effects for which the game's data names no place
  hang on the first point of the unit's model, such as a Footman's left foot, and move with it. Art that ends goes on
  with its unit while it fades, where it stayed behind on the ground. Maps find the attachment points they name:
  `AddSpecialEffectTarget` reads "hand left" and "hand,left" as 1.29.2 does.
- **Every Ancient turns to face the same way, as in 1.29.2.** A Tree of Life at the start and an Ancient that a Wisp grows
  or a map creates turn to 250 degrees. They kept the angle they were placed with.
- **The pieces of an Obsidian Statue and the stones of an Infernal are the right ones.** A statue's pieces fade after
  about four seconds and no longer wear the player's color, and the stones differ from each other. One model stood in for
  all of them, and the pieces lay there for twelve seconds.
- **Blood and footprints of maps with their own splat table look as in Warcraft III.** All pictures come from the one
  sheet that the table's `INIT` row names, whatever sheet the other rows name.

### Launcher and website

- **The launcher can update before you choose a Warcraft III folder.** The "Find Warcraft III" chooser now shows an
  available update with its Update and Restart buttons, reachable by mouse, keyboard and controller, so a release
  that fixes reading your game files can be installed first ([docs/updates.md](docs/updates.md)). An update that fails
  right away says so and offers "Try Again", where the launcher could keep showing "Downloading" for good.
- **Shared usage statistics count players correctly.** If you allow sharing, opening the launcher or the game now counts
  as a visit, and installing an update no longer counts you as a new player. Your launcher still sends only the event,
  your operating system and the app version, and nothing at all unless you choose Allow
  ([docs/usage-statistics.md](docs/usage-statistics.md)).
- **Watch the [One More Game trailer](docs/trailer.md) with English captions.** See campaign co-op, online play,
  Rejoin and four classic custom maps in action.
- **The website has a Design page.** It explains how the menus, the settings and the marks over the battlefield are made
  and why, with examples you can click ([docs/website.md](docs/website.md#the-design-pages)).

### Fixes

- **A worker in the gold mine stays selected and takes orders.** Its panel no longer goes blank for a second of every
  trip, and a click on a building is no longer refused for that second: the building is paid at once and the worker walks
  off to build it as it comes out, with its gold. When the last selected unit boards your Zeppelin or Burrow, that is
  selected. On custom maps, an order given inside a mine reaches the map's triggers when the worker comes out, as in
  Warcraft III.
- **One click turns every selected Obsidian Statue into a Destroyer, and a bear back into a Druid.** Before, only the
  first statue changed, and a bear had no button for it. An order you give during the change now waits until it is done,
  and a Destroyer you send off early rises into the air as it should instead of sliding along the ground. Its orb button
  turns blue when it has no mana, a stone Gargoyle's button shows Gargoyle Form, and a form without its mana or on
  cooldown says so.
- **A unit on a long way no longer stops for good beside a tree or a wall.** Right before a place too narrow for it, it
  could end up with no direction to go in and stood there until somebody gave it another order.
- **An attack on a unit nobody can reach ends, as in 1.29.2.** The attacker walks to the nearest place it can get to and
  is free again. It used to keep the order and stand there for good, and some of a group never left their place.
- **Heroes no longer wander on their way to an item.** Picking up, dropping and handing over an item now lead round units
  and walls as a normal move does. Heroes used to turn into gaps too narrow for them and took twice as long or never came.
- **Metamorphosis no longer teaches a Demon Hunter skills it has not learned.** It gave Mana Burn, Immolation and
  Evasion for free, and the hero kept them after the demon form.
- **A netted Peasant and a crowd of Wisps no longer crash the game.** A Peasant caught in a net between two chops did, and
  Wisps round a Gold Mine that was still being entangled did as it was done. The one the finished mine pushes away walks
  back in.

## 0.21.1 (2026-12-20)

Creep camps fight back as they do in Warcraft III 1.29.2, and LAN games end cleanly. Custom Hero maps, Footmen Frenzy and LegoWars get their skills, revive buttons and walking buildings. Saved games from older versions no longer load.

### Highlights

- **Creep camps fight as one and open with their spells.** Hit or meet one creep and its whole camp answers, however wide it stands, and so do the creeps of other camps right beside it. Dark Troll High Priests and Storm-hags sleep one of your soldiers at once, and Cyclone, Purge, Charm, Drain Life and the bolts come the same way, also at whoever hits a creep. A creep alone waits for your first hit.
- **The end of a LAN game no longer leaves everyone on a black screen.** OK on the score screen waited until every guest had the replay, which took longer the longer the game was. It now waits two seconds at most, and a guest that is cut off keeps its own recording. A lost packet no longer strands a guest at the end either.
- **A dead Hero can always be revived at a building with a full command card.** In maps such as Footmen Frenzy the barracks had no room for the Hero's button. Now the Heroes take their places first, as in 1.29.2, and the rally point or a passive icon leaves the card instead. Cancel no longer goes missing either.
- **Picked skills fill a custom Hero's slots.** In maps like Custom Hero Line War each skill you pick now takes its slot and can be learned. The Hero could learn only one of them, about half of the picks did nothing, and the last row of the command card filled with blocked Engineering Upgrade buttons.
- **Custom buildings that can walk now do.** LegoWars' Lesser Graveyard and Siege Tower have a Move button and take every order a unit takes, as in 1.29.2. All buildings stood rooted to the spot before. A tower that walks off leaves its ground texture and its blocked ground behind.
- **Q presses the command card's button again if you have played since an older version.** Up to 0.17.1 Q opened the Quest Log, and that key stayed in your settings after the default was gone. The shops and summoning houses of custom maps, where Q is the first unit, opened the log instead. F12 likewise opens the Log again instead of taking a screenshot. Keys you bound yourself stay as they are.

### LAN, internet and replays

- **OK on the score screen takes only you out of a LAN game.** When a guest pressed it, everyone's scores closed. The
  host's OK still ends the game for all.
- **The score screen's OK works when the map opens a dialog behind it.** The hidden dialog took every click and key.
- **A map whose next level is missing returns to the menu after Continue.** It left the players in the finished game.

### Interface, options and minimap

- **The Hotkeys page shows every upgrade's icon.** Upgrades with several levels, such as the Blacksmith's or the
  Hunter's Hall's, were pink squares, and the note beside the card named all their levels at once.
- **The Grid layout names its key on every level of a spell or upgrade.** Only the last level's tooltip ended in the
  new key; levels 1 and 2 showed none. If you use Grid already, choose it once more on the Hotkeys page.
- **A default key you take off with `unbind` stays off.** It used to come back at the next start.
- **Each dead Hero keeps its place on the Altar's and the Tavern's card until it lives again.** The button also shows the
  Hero's level.
- **Buildings show the icon of every aura and passive ability they have,** as in 1.29.2. Most of these icons were missing
  in custom maps.
- **The Hotkeys page shows an Ancient's research in the places it has in the game.**

### Custom maps and scripts

- **Auras a map levels up work at their level.** An aura or another passive ability that a map's script adds and then
  raises kept the strength of its first level.
- **Buildings block the way again after loading a saved game.** Units walked straight through all of them.
- **A unit type's own top speed holds below the general minimum.** LegoWars' Siege Tower creeps at 10 and its Star
  Destroyer flies at 120, as in 1.29.2. Both were raised to the minimum before.

## 0.21.0 (2026-12-19)

Lightning strikes as it should, wading units splash, and arrows, flags and light columns turn to the camera. Map makers get units to rescue, corpses, animations and events that work as in Warcraft III 1.29.2, and many spells hit, burn and heal at the original's pace. Saved games from older versions no longer load.

### Highlights

- **Lightning looks as it does in Warcraft III.** Bolts are twice as wide, jagged along their whole length and flicker every frame, and each spell's bolt fades and ends when the original's does. A unit with Lightning Attack, such as the Thunder Lizard, strikes with its bolt and shoots no missile. Spirit Link, Siphon Mana and Mana Flare draw theirs, and Finger of Death deals its full damage.
- **Wading units splash, and blood spreads in the water.** Footprints and blood lay on the bed of a river as on dry land. Now they turn into splashes and pools on the surface with their sounds, and a unit on a bridge leaves them on the bridge. Up to 900 stay at once, not 128.
- **Arrows, light columns, flags and thorns turn to the camera.** Many flat parts of models kept lying in one direction and were thin or invisible from some sides: the light of healing effects, Tranquility and Flame Strike, the feathers of arrows, rally flags, lily pads. They now turn about their own axis.
- **Shadows and selection rings look right in and near water.** Ships, flyers and wading units cast their shadow on the surface, the ring of a unit in the water shows through it, and the dark patches on dry ground beside some lakes and rivers are gone. Building shadows lie where they belong, and shadows are as dark as in Warcraft III.
- **Summons appear where Warcraft III puts them.** Wolves, elementals, figurine creatures and a Lava Spawn's copy stand ahead of their caster and look the same way, the three Pandaren split round their Brewmaster, and Dark Portal troops and Treants step out at the spot you click. Force of Nature fells every tree in its area. Trees near a unit no longer send a Wand of Illusion's copy far away.
- **The Fire panda burns orange again.** Every kind of Immolation wore the Demon Hunter's green fire. Each now shows its own, and the Infernal only the flames of its model.
- **Custom maps can have units to rescue.** Walk up to a prisoner that a map marked as rescuable and its rescue trigger runs, so it can join you. Until now such units stayed where they were. Units of a player slot set to "Rescuable" no longer fight you, and you don't fight them.
- **Custom maps can lay corpses.** A corpse made by a script (`CreateCorpse`, "Create a permanent corpse") now lies there, decays or stays, and can be raised. "A unit decays" triggers fire, and a unit a map creates outside the map appears at its edge.
- **Units play the animations a custom map gives them.** Clips queued with `QueueUnitAnimation` and clips given by index play at last, an attack or a death stays in its last pose, and "stand" shows a unit without the lumber it carries or a rooted Ancient on its legs. Every chosen clip used to end after one turn.

### Units, combat and sight

- **A hostile spell that only lays a buff now alerts you and is answered.** Slow, Curse, Hex, Cyclone, Purge and about twenty more ping the minimap, and the unit and its friends go for the caster, as in 1.29.2.
- **Attacking something a unit cannot hit now says why.** A right click on a Gryphon Rider with Footmen shows "Unable to target air units." and they walk up to it. Map scripts that order such an attack get an attack-move to its place.
- **A Mortar Team no longer backs away from a target that is too close.** Artillery drops such a target, stands still and shoots the next one it can reach, as in 1.29.2. A shot it has already begun is fired.
- **Units reach a building whose nearest ground is shut in by rocks.** A Footman sent to attack a Farm on Lost Temple stopped half way and stood there. He now walks up on his own side and strikes, as in 1.29.2.
- **Your units step off a building site as soon as you place the building.** They stood there until the worker arrived and were pushed aside. Busy ones go back to what they were doing.
- **A Phoenix no longer shoots the same unit twice a second.** Phoenix Fire leaves a unit that already burns alone until the burn is over, as in 1.29.2. A lone Footman now takes about 40 damage in ten seconds, where it took nearly 400.
- **Tranquility heals steadily from its first moment to its last.** It gave a whole second's life at once, so a short channel healed too much. It also heals spell-immune friends such as Faerie Dragons now, and friends whose edge reaches into its area, as in 1.29.2.
- **Elune's Grace protects Archers from spells and from damage a map's triggers deal.** It only reduced weapon hits. Now a Storm Bolt takes 80 of an Archer instead of 100, as in 1.29.2. The same goes for Defend and Runed Bracers.
- **The Arcanite Shield reduces Piercing damage.** It only gave armor. Magic Defense now makes a unit immune to spells.
- **An Anti-magic Shell absorbs 300 points of the spell itself.** On a Hero it used to last longer than in 1.29.2.
- **Unholy Frenzy hurts once a second and counts as its caster's damage.** Maps see each hit and who dealt it, and a unit it kills is the caster's kill. A Hero takes less from it, as from other spells.
- **A paused unit no longer burns, bleeds or runs out of time.** While a map holds a unit still, its buffs keep the time they have left, and poison, burns, Doom and Unholy Frenzy wait until it may move again. Immolation, Blizzard and other repeated area damage hit it once at most. Area spells pass over units a map has hidden.
- **A unit with two spells on one order casts the one that can.** When the first is on cooldown, too expensive or refuses the target, the order goes to the next, as in 1.29.2. An order without a target, such as War Stomp's, casts both.
- **Spells made from the same base ability no longer share a cooldown.** In custom maps, casting one Channel spell no longer locks the others.

### Custom maps and scripts

- **"A unit comes within range" sees everyone who is there.** The trigger now also runs for units that stood there already, were made there, shown, unloaded or revived, and it asks its filter. A custom map's auras and quest givers that missed units notice them.
- **Unit event filters count.** A trigger on a player's units ran for every unit, whatever the filter said. Now the filter decides, as in the original. `GetFilterUnit` is empty outside a filter.
- **Overlapping regions answer in the original order.** Where regions overlap, the trigger of the region that was added last runs first, and one trigger handles all units of the moment before the next one starts. Custom maps that pass units from region to region count on it.
- **Scripts hear when a unit is loaded and when an alliance changes.** Triggers on "is loaded into a transport" now run for Zeppelins, Burrows, entangled mines, Meat Wagons and a Kodo's Devour, with the transport and the passenger filled in. Those on "changes alliance settings" run as soon as the setting changes.
- **Maps get the damage event of 0 that opens every hostile spell at a unit.** 1.29.2 raises it before the buff or the damage, also for a map's own Channel spells and for a Heal on a neutral player's unit. Here only five spells did.
- **Units a map creates burrowed, under water or as a statue start that way.** They stood above the ground until someone gave them an order, and everyone could see the Naga. Naga also dive and surface as quickly as in Warcraft III. Metamorphosis types placed by a script show the elf, where a black demon stood before.
- **Gates, walls and bridges a map builds by trigger stand the right way round.** They keep their own direction whatever the trigger asks, as in Warcraft III, so a gate closes its gap.
- **Maps can tell an Ancient where to root.** A trigger's Root order was refused, so the Ancients of some maps stayed uprooted, and no trigger noticed a player's own Root.
- **A script's `move`, `attack`, `harvest` or `repair` without a target stops the unit, as in 1.29.2.** The order was refused and the unit went on with what it did. Its order event fires too, so triggers that wait for it run.
- **Orders by number that have no name now work**: 851970 (attack), 851988 (follow), 851973, 851987 and the rest of the order table. Cancelling a unit, research or upgrade raises its order event.
- **`IssueNeutralImmediateOrder`, `IssueNeutralPointOrder` and `IssueNeutralTargetOrder` order any unit, as in 1.29.2.** They only bought from shops and woke Heroes at a Tavern.
- **A script's `autoharvestgold` and `autoharvestlumber` look 2000 around the worker, for what its player sees.** A worker with no mine or tree near stands still instead of crossing the map.
- **A script's `replenishlifeoff` no longer casts Replenish Life**, and a Wisp answers `renewon` instead of `repairon`. A building ordered with `IssuePointOrderById` answers false, and the worker still goes and builds it.

### Looks and sound

- **Dungeon fog, wind and rays of light look as large as in 1.29.2.** Weather particles were drawn at half their width and never wider than 16 units, so the dungeon fogs and the winds hardly showed, and rain and snow were thin. Weather that blows sideways now also starts from a tilted layer.
- **Grass, ropes, vines and smoke have the outlines of 1.29.2.** Cut-out textures kept too many of their half-transparent texels and looked thicker, and dark smoke ended in hard squares. Glowing layers and ribbons shine by their own transparency.
- **Tranquility and some menu screens draw every part in its place.** Leaves, figures and joints that stuck together or stood still move as in Warcraft III, and knees and elbows of the Knight, the Centaurs and others bend more softly.
- **Paused and stunned units go on moving in place.** They used to freeze in the pose they had, as in cutscenes that pause everybody.
- **Units that have no shadow in Warcraft III no longer cast one.** A burrowed Crypt Fiend, a Wisp, a Circle of Power and others lie on clean ground, and an Ancient that uproots takes the round shadow of a walking unit with it.

### Fixes

- **Ordering an Ancient to attack in the moment a script creates it no longer crashes the game.**

## 0.20.0 (2026-12-19)

Towers turn to their targets, cannons leave no corpses, and what stands behind a tree or lies on the ground can be clicked. LAN games stay findable when a VPN comes up, a misspelled map name still finds the map, and custom maps get their orders, clicks and events as in Warcraft III 1.29.2. Everyone in a LAN or Internet game needs this version, and saved games from older versions no longer load.

### Highlights

- **Towers turn their head to what they attack.** Cannon Towers, Serpent Wards, Ancient Protectors and other fixed attackers follow their target, as in Warcraft III, and turn back when the attack ends. Wards no longer turn as a whole, take move orders or stay on a target that left their range.
- **Click an item on the ground to read what it does.** The panel shows its portrait, name and description, and a ring marks it, as in Warcraft III. Barrels and gates can be selected too. A drag box still takes your units first.
- **Trees no longer block your clicks.** A unit or an item behind a tree can be pointed at, selected, attacked and picked up through the leaves, as in Warcraft III. With Gather chosen, the click still takes the tree.
- **Cannons blow their victims apart.** A unit killed by a Cannon Tower, Mortar Team, Demolisher, Meat Wagon or Glaive Thrower bursts and leaves no corpse, as in Warcraft III. Machines, buildings and Heroes still die as usual, and a dead unit no longer leaves its shadow on the ground.
- **A LAN game stays findable when a VPN is switched on while the game runs.** The LAN list now searches every network of the computer, also on a PC with many virtual adapters, and searches again as soon as the network changes. The host's lobby names the addresses where players find the game and says when they change.
- **A misspelled map name finds the map.** Online Maps and the Internet game list now find "batle tnaks" as Battle Tanks, as the maps on your disk already did. Grey lines say when no name matched and where close matches begin, the letters that matched are highlighted, and a map found by its author, category or description says so.
- **Reinforcements gather round a battle instead of standing in a long line beside it.** Units sent one after another to the same point with Attack now walk round those already waiting there, so far more of them see the next enemy and join in.
- **The minimap works while you choose a target.** Right-click it to look around before you place a Teleport or any other order. Move, Attack and Patrol now take a left-click on the minimap as their target, and Shift queues them.
- **Priest, Sorceress, Lich and 16 more units show their Frozen Throne models.** The expansion gave them new models and portraits, and the game still showed the Reign of Chaos ones on the map, in portraits and in cutscenes. Custom maps that set a model's versions in the Object Editor get the right one too.
- **Waves roll onto the shore as in Warcraft III.** The foam stood upright in thin streaks and left gaps along the shore. It now lies on the water as one band that comes in toward the land, and the white bursts are as rare as in the original. Flame Strike's rings, naga wakes and many other effects on the ground lie flat now too.
- **"Start the game directly" keeps the launcher minimized beside the game.** The game still starts at once, and updates are no longer missed: when a new release is out, the launcher comes up once after the game. Otherwise it closes with the game, unless you opened it. Settings changed in the launcher and in the game no longer overwrite each other.

### LAN, internet and replays

- **Guests no longer hang on the loading screen.** A single packet lost on Wi-Fi could leave a guest there for good, with the host waiting too, or in the game without its command card and minimap. The last guest to join could hang as well when the host started at once. Both sides now send what the start needs until it arrives.
- **Maps in deep folders can be hosted on the Internet.** A map whose path had 80 characters or more, as many maps from Online Maps have, only showed "This map's room settings cannot be published." The LAN list now finds such maps too. The lobby writes the connection's state into the chat instead of over the game's name.
- **Internet games with a slowly connecting friend start again.** When a friend could only reach the host over a relay and took more than a second to connect, the lobby could wait for their map forever, even though they had it, and the game never started.

### Interface, options and minimap

- **The label under the cursor says whose unit it is.** An enemy's or ally's unit shows its player's name, red for an enemy, yellow for an ally and green for one who shares control, as in Warcraft III. Your own units need no label. Label and bars stand where 1.29.2 puts them, and life and mana bars are as wide as the unit is big. Spikes, wharfs and other scenery that can't be selected show no name any more.
- **The Hero buttons follow the original's places and rules.** There are seven at most, your own Heroes first and allied ones from the fourth place on, and only an ally who shares full control gets his Heroes there. A Hero who is hidden, invisible, on board a transport or split into elementals keeps his button. A dead Hero shows a plain grey icon that takes no click.
- **Attack alerts come for every attack, where Warcraft III's do.** Spells, splash and a custom map's own damage now give the attack sound and the red ping on the minimap. Poison and other damage over time stay silent. You hear of an attack as soon as it is out of reach of your view, about 1,000 away instead of 1,250, and one fight beside a building no longer gives a unit and a town alert at once.
- **While you place a building, the building itself is the pointer.** As in Warcraft III there is no crosshair, and no unit under it gets a name or a ring. It no longer flickers away in the middle of the screen, your own units no longer turn its squares red, and the Haunted Gold Mine jumps onto the mine under the pointer.
- **F10 closes the Game Menu again.** As in Warcraft III, the key that opens a window closes it: F9 the Quests, F10 the menu, F12 the Log. On a page of the menu F10 goes one step back, and leaving an Options page brings you to the Options list. While a window is open the command card, your items and the Hero icons turn gray.
- **The number pad uses your Hero's items, as in Warcraft III.** 7 8, 4 5 and 1 2 stand for the six slots, with NumLock on. Without NumLock the pad scrolls the camera. The keys are ordinary binds (`KP_7`) and can be changed in `config.cfg`.
- **"Select Target" shows while a command waits for its target.** As in Warcraft III, the line above the portrait says so after Attack, a spell, Repair, Rally or an item, until you click or press Escape. Escape ends a minimap signal first and leaves the command waiting.
- **Kills show their "+N" gold text again.** The text often ended before its first frame, so only the coins rose. Other short marks, such as a target's flash and the move arrows, no longer skip their first frames either. A kill that pays lumber shows the coins, and its text no longer covers the gold text.
- **Cutscenes hide typed chat and the leaderboard and take no hotkeys.** Hotkeys, F1, control groups and item keys could select and order units while a map's cutscene ran. Escape still skips it.
- **Speech and portraits carry on while a dialog stops the game.** As in Warcraft III, the portrait, the minimap and autocast borders keep moving under a map's choice dialog and the game menu. A speaker's line moves up when new text comes and fades after the scene instead of vanishing at once.
- **Cutscene bars and stone borders look like Warcraft III's.** The map no longer shows through the bars above and below a cutscene, the top bar has its full row of stones under the gold line again, and the stones of dialogs and the Game Menu are no longer stretched.
- **Shops look like Warcraft III's.** A sold-out ware is dimmed by its restock shade alone and says "Coming soon", and your Hero's items beside an open shop use the gray icons and show just their name. Item charges, skill points and shop stock all sit in the same gold box.
- **A locked shop item lists every building it needs.** Neutral shops no longer ask for a hall: the Goblin Merchant sells you the Scroll of Town Portal and the Scroll of Healing as soon as they are in stock.
- **The unit panel no longer draws two things in one place.** A tower with two attacks and food shows the food below its second attack, a Gold Mine shows its gold above its armor, and a Hero's attributes are no longer covered. A unit that holds gold shows its hit points again, and the armor icon of a Priest has no empty level box.
- **Custom Heroes and custom damage icons show in the unit panel.** A Hero with no attribute points gets the Hero panel with its own name, level bar and attributes, and the icons a map sets for normal and spell attacks are used.
- **Long and translated names are whole.** Player and unit names over 31 letters were cut off, and items on the ground showed their English working title in every language.
- **The game no longer announces the death of a neutral Hero.** "... has fallen." comes for your own Heroes and your allies' Heroes, as in Warcraft III. A map that allies a neutral player with you still gets the line.
- **The Sound page in a game shows only sound settings again.** Two rows of the Video page, FPS Display and HDR, were drawn over its title and its Ambience and Interface rows.

### Computer players and creeps

- **Computer players no longer act besieged while their army fights in the field.** A hit on their army counts as a threat to their town only near their buildings, and only for a few seconds, so they build fewer panic towers and attack more often.
- **Computer players train and build on the same second as Warcraft III 1.29.2.** A Footman, Hero or research that ends as the computer looks at its buildings was often counted as still in progress, and the next one began two seconds late. A computer that asks for a tower, Hero or upgrade it cannot get now waits for it instead of going on down its list.
- **Computer players keep their order of trees as a forest is cut down.** When new or farther trees replace felled ones, woodcutters go to them in the same order as in Warcraft III 1.29.2. A base with fewer than eight trees around it also sends workers to trees that appear later.

### Units, combat and sight

- **A worker that is hit on its way goes on with its job.** One arrow made a Peasant turn around, fight and give up its building. Units now walk on to a building site, a repair, a tree, a mine, an item, a transport or the unit they follow, and keep working when hit there, as in 1.29.2.
- **An idle worker runs away when something hits it.** It used to turn around and fight a Footman. Peasants, Peons, Acolytes and Wisps now step away as in Warcraft III 1.29.2, and only fight back against another worker.
- **Idle units go back to where they stood after a fight.** A unit that attacks by itself returns to its place once its target is gone and no other enemy is near, as in Warcraft III 1.29.2. Before, only units you had stopped did. The next enemy in range is also attacked without a pause.
- **Items have hit points, and units can attack them.** Order an attack on an item on the ground and your units destroy it, as in the original game. Tomes, runes and coins leave their puff when taken or destroyed.
- **Move and Patrol follow a unit you click.** After pressing Move or Patrol, a click on a unit sent yours to the ground behind it. They now follow it, and a Patrol given with Shift waits its turn.
- **Units sent to a building walk right up to it.** They stopped about 40 units short, and walked round to another side of a large building such as a Goblin Merchant, where the original game's go straight to it.
- **A unit whose target dies before it gets there walks on to the body, as in Warcraft III 1.29.2.** It stopped on the spot before. Units of a computer player without its own script then return to where they stood.
- **Fighters no longer chop trees down.** Ordered to attack a tree, a Footman or an Archer now attack-moves to it, as in the original game. Peasants, Ghouls and siege engines still cut trees, at the original speed.
- **Attack Ground fires at the weapon's own pace.** A Mortar Team shelled the ground more slowly than it hits units, and clicking the button again and again let siege units fire faster than they can.
- **Towers refuse an attack order on a target out of reach** instead of taking it and never firing.
- **Buildings train and research only once they are finished.** Computer players and map scripts could start research in a castle that was still upgrading, or troops in an unfinished building, as the waves of Lego Wars did. Unfinished Altars no longer revive Heroes either.
- **Auras help the units Warcraft III's help.** Aura of Blight heals hurt undead off the blight only, War Drums and Command Aura no longer reach wards, towers and unarmed units, and an aura's range counts to the edge of the unit. The status bar shows War Drums, Command Aura and Slow Aura.
- **Goblin Sappers use Kaboom! as in the original game.** It now takes your own units and a click on the ground, goes off at the wall of a building, and its blast is reduced by armor. The autocast walks to enemies it notices and leaves your own units alone.
- **Wind Walk fades before it hides.** The Blademaster can be seen, aimed at and hit for the first 0.6 seconds, as in the original game. Once he is hidden, a Storm Bolt or an arrow still in the air does nothing.
- **The Wand of Negation and the Staff of Negation ask where to dispel.** They went off around the Hero at the click and spent a charge. Now you pick the spot, as in the original game, and Escape costs nothing. The Hero drinks the Anti-magic Potion at once instead of asking for a unit.
- **The Sasquatch's Force of Nature needs trees.** The spell asks for a place with trees and turns them into Treants, as in the original game. It summoned Treants out of nothing.
- **Unsummon Building takes Undead buildings only.** An Acolyte could take down any building you own, for example a captured Farm. A click on anything else names the reason, such as "Must target an Undead building." Sacrifice and a refused Repair also say what they need, in the game's language.
- **Blight spreads as far as it does in Warcraft III, also from a building that is destroyed.** An Undead building that falls early keeps spreading its Blight to the full range, and a Farm or Town Hall keeps clearing it.

### Custom maps and scripts

- **Maps hear where a player sends units.** A map's triggers were never told of a right click on the ground, a click on the minimap, the Move button or the Gather button. They now get the order and the clicked point as in the original game, so maps that react to such clicks work.
- **Scripted attacks and spells land where a map aims them.** "Attack once" deals one blow, Attack Ground fires at the place of a unit, building or item, and Flame Strike or any other spell that takes a point can be aimed at a unit. Frenzy and Replenish need no target, Dark Conversion takes villagers only, and Devour leaves creeps above level 5 alone.
- **Scripted orders send units where 1.29.2 does.** Move, Attack and Patrol at an item, a dead unit or an enemy they cannot hit go to its place, and a group told to right-click a building it has no use for stands still. A Zeppelin sent to your unit picks it up, and units of player slots nobody plays are real enemies and allies.
- **Maps that check their own object numbers start properly.** Object numbers now begin and count as in 1.29.2. Random Farm TD compares one at the start and faded to black for good when it was different.
- **Conditions that mix `and` with `or` decide as in Warcraft III.** `a and b or c` without parentheses reads `a and (b or c)`, so hand-written map triggers no longer fire when their first condition is false. Map scripts can also use the remainder operator `%`.
- **Map triggers notice every new unit that appears in a region.** "A unit enters region" now also fires for summoned units, illusions, buildings, units restored from a game cache and corpses a Graveyard makes. A Hero that a script revives in another region enters that one, and "a unit comes within range" now counts units created there.
- **A map that pauses the game from a chat line or another player event goes on again.** When such a trigger paused the game, waited and then unpaused, the wait never ended and the game stayed frozen for good. Escape can end such a pause, and clicks and hotkeys during it no longer play once it is over.
- **Scripts pick units from a group in Warcraft III's order.** A map that takes the first unit of a group, or walks through it, now gets the same units first as in 1.29.2. Heroes come first and units of one type stay together.
- **Custom units with emptied fields behave as in the original game.** A unit type without a movement type now walks through whatever stands in its way instead of refusing to move. One without a turn rate hardly turns. Types without an attack type, target list, weapon type, damage dice, range or missile speed fight, miss or stay unarmed as they should.
- **Maps can take a unit's ability to move.** Removing Move with a trigger now stops the unit for good while it still hits what stands beside it. A transformation gives Move back.
- **Maps can read an item's life and hear it die.** `GetWidgetLife`, `SetWidgetLife`, `UnitDamageTarget` and `TriggerRegisterDeathEvent` now work on items, and the triggers of a scripted pickup, use or drop run at once, as in the original game.
- **A script's hit for 0 damage counts as a hit.** Maps that deal 0 damage to provoke a unit, to wake it or to run their own damage code from the event now work: the event runs, and the unit and its friends go for the attacker.
- **A player who is only passive to you is neutral to spells, not an ally.** Where a map sets passive without shared spells, Storm Bolt, Hex and other hostile spells now take that player's units, and healing that helps friends alone passes them by, as in the original.
- **Teleported units stay where a map puts them.** Units on an attack-move, a patrol or a right click walked back to their old goal after a map moved them. They now stop, as in the original game, and the map's triggers hear it.
- **Heroes walk to where a map has them drop an item.** The item used to appear at the spot at once, from any distance. The Hero now goes there first, as in the original game, and keeps an item that may not be dropped.
- **A map starts with the camera distance its script chooses.** A map that sets the camera's distance while it starts, as many custom maps do in their initialization trigger, began at the player's own default distance instead.
- **`TriggerSleepAction` waits last as long as in 1.29.2.** Actions started with `TriggerExecute` or from an order or death event woke up to a tenth of a second early or late.
- **`GetAbilitySound` no longer stops a map's script.** It and the other ability functions that take a text (`GetAbilityEffect`, `AddSpellEffect`) now find nothing, as in 1.29.2. `GetAbilityEffectById` gives the last picture of the list for an index past its end.

### Looks and sound

- **Campaign characters are heard again in cutscenes full of ambient sound.** Where many waterfalls, fires and other looping sounds were close by, they took every voice of the sound mixer, and spoken lines, unit replies and combat hits played silently. A loop now makes room for them.
- **Unit portraits are framed, lit and tinted as in Warcraft III.** Heads filled the frame up to 18% too large, and custom models with a light of their own, such as Lego Wars' Magic Tower, turned black. An invisible unit's portrait is half see-through, a banished unit's is green and a Wisp's is blue-green again.
- **Smoke, glows and ghosts overlap as in Warcraft III.** Whatever is nearer now covers what is farther, also between different units: smoke in front of a Banshee hides it instead of glowing behind it. Snow and rain fall in front of every effect, and the spray round a Water Elemental's feet spreads flat over the ground.
- **Every aura shows its art.** War Drums, Command Aura, Slow Aura and the Obsidian Statue's Aura of Blight mark their carrier and the units they help, as the hero auras do. A Hero holding an aura item, like the Legion Doom-Horn, wears the aura's ring.
- **Auras and effects grow with their unit.** Aura rings, buffs and effects a map puts on a unit are as large as the unit, so a scaled boss or a Hero in Avatar wears art of its size. Effects in a hand lean with it, and those at a unit's feet stand right under it.
- **Healing and mana runes and scrolls show their effect on every unit they reach.** Units at full life or full mana showed nothing. As in Warcraft III, only a mana item leaves out units that have no mana.
- **Magic effects shine in their real colors at night.** The stars of the Scroll of Restoration are pink with white cores again instead of a dull blue, and other glows on growing or shrinking parts are as bright as in Warcraft III. Elbows, knees and other bent joints take the light as they do there.
- **Murloc Plaguebearers and Plague Treants walk in their green disease cloud.** They infected without showing it. When a carrier dies, the cloud stays behind for ten seconds and goes on infecting, as a Meat Wagon's plague cloud now does.
- **Footprints follow the unit that leaves them, and demon blood glows yellow-green.** Every print pointed north and the blood of Murlocs, spiders and demons was dark green. Blood stains also lie the way the body faces, and Flame Strike leaves one mark instead of two, as in 1.29.2.
- **Far ground fades to black, as in 1.29.2.** Cinematics and maps that zoom out far showed the whole map up to a hard edge. Smoke, blood, weather and selection rings now fade with the ground instead of standing out of it, and `ResetTerrainFog` restores the fog the map started in.
- **Flying units keep their height over hills as in 1.29.2.** They rise before they reach a slope and cross valleys high, where they used to follow every dip right above the ground. The ring under a flyer shows over water too, and the ring of a Banshee, a Shade or a ground unit that a map lifted lies on the ground.
- **Coloured and see-through units look right.** A unit that a map tinted is now half visible while invisible and green while Banished, instead of nearly gone, and solid again in its colour afterwards. Burrowed Crypt Fiends are solid for their owner.
- **New kinds of units no longer make the game stutter when they first appear.** Maps that bring in new models in the middle of a game, such as DotA, now load them in the background.
- **The Goblin Tinker and the Mage Tower no longer lose parts of their joints.** Pieces that hang between two bones now follow both.
- **A Haunted Gold Mine made by a script takes its rune circles along.** They stayed on the ground for good once the mine was removed or destroyed. A destroyed mine now keeps them until its ruin decays, and they lie evenly around the mine.

### Launcher and website

- **The launcher's text is easy to read again.** Letters no longer run together or stand apart, text is larger in windows taller than 720 pixels, and a highlight's picture in What's New stays beside a longer text.
- **Windows recognizes game folders with accents in their names.** On Windows 10 version 1903 and later, selecting a folder containing letters such as ö keeps the same spelling when the launcher looks for Warcraft III files.

### Fixes

- **Games with a Night Elf computer player no longer crash when its Archers fight.** The game looked up the rules of the Archer's Elune's Grace as if it were a spell and stopped.
- **Maps with a damaged texture no longer risk a crash while loading.** The game read past the end of a picture that is shorter than it claims, as one in Fight of Characters is. It now shows the part that is there.

## 0.19.1 (2026-12-18)

Set rally points while buildings upgrade, watch custom-map ending credits and timers during cinematics, and quit multiplayer games cleanly from defeat and victory dialogs. Custom map objects, skills and script handle IDs also match Warcraft III 1.29.2 more closely.

### Highlights

- **Set rally points while buildings upgrade.** Rally-capable buildings keep Set Rally Point alongside Cancel during upgrades and construction, accept right-clicks, minimap clicks and Rally-button clicks, and keep their rally across upgrade completion. Rallying onto units, trees, Gold Mines or enemies now fires target-order events, and rallying onto the building itself resets to default.
- **See credits, timers and leaderboards during ending cinematics.** Custom-map cutscenes such as Counter-Strike TD's victory sequence now keep timed messages, timer dialogs and leaderboards on screen while hiding gameplay HUD chrome and multiboards, in both single-player and LAN games.
- **Quit multiplayer games cleanly from end-game dialogs.** Choosing Quit Game on a defeat, victory or custom script dialog opens only your own score screen (or returns to the menu when scores are off) so other players can keep playing, and dialog button hotkeys such as Q now trigger their buttons.

### Custom maps and scripts

- **Custom items, abilities, upgrades, buffs, destructables and doodads apply all authored fields.** Maps that edit item armor or requirements, ability buffs, effects, dependency checks, negative stats or morph forms, custom buffs, destructables or doodad properties and tints now inherit cleanly from 1.29.2 stock data.
- **Custom copies of stock units and abilities work like the originals.** Custom-map variants of Phoenix rebirth, Storm Earth and Fire, Resistant and Hardened Skin, Ancestral Spirit, Town Hall repair, Inferno, Blizzard, Necromancer upgrades, Druid of the Talon autocast, computer Priest Heal, Burrow, Bear Form, Spirit Walker Form, Robo-Goblin, Burning Oil and Plague Toss now follow their authored unit and ability data.
- **Map scripts receive consecutive handle IDs across all agent types.** `GetHandleId` and pre-1.24 `H2I` now hand out sequential IDs from one unified `0x100000+` counter across units, items, destructables, effects, regions, hashtables, events, UI handles, sounds, game caches, camera setups, item pools and boolexprs, fixing array-indexed custom maps across slot reuse and saves.
- **Scripted `KillSoundWhenDone` and same-frame sound deduplication match 1.29.2.** Calling `KillSoundWhenDone` on a started sound lets the audio finish while immediately ending `GetSoundIsPlaying` and preventing restarts, and same-frame deduplication and repeat refusal now cover label, looping and mixed-case sounds as well as raw one-shots.

## 0.19.0 (2026-12-18)

Bring your Warcraft III data to a PortMaster handheld, move a large army through a crowded crossing and keep control of your Hero in Lego Wars. Back in the launcher, a single key quiets the Peon.

### Highlights

- **Aim spells on the bridge deck.** The targeting circle follows the curve of a raised bridge. You can see which part of the crossing a spell will cover before you cast.
- **Play on Linux handhelds with PortMaster.** Extract `Open-Work-Work-0.19.0-portmaster-aarch64.zip` into `ports/`, add your Warcraft III data and start the game from PortMaster. The package includes gamepad controls, music and movies.
- **Keep custom Heroes under your control.** In Lego Wars, custom Heroes with zero starting attributes now pass Hero checks, so wave orders leave them alone. Heroes can regenerate mana even with Immolation or Permanent Immolation.
- **Set rally points on raised crossings.** Click the deck to place a rally flag or issue an Attack-Move order. The confirmation arrow appears at the height you clicked.
- **Watch towers fire from the right height.** Enlarged towers fire from their launch points. Fast missiles move smoothly from the first frame, and their trails stay continuous at Normal and Slow speeds.
- **See each stage of a building upgrade.** The original building stays in view as its next tier takes shape. New construction no longer catches fire just because it starts with low life. Damaged buildings can still burn during an upgrade.
- **Torchlight stays steady as you pan.** Nearby flames flicker independently, and pools of light on the ground stay visible as the camera moves past a row of torches.
- **Mute the launcher with M.** Music fades in gently. The Peon still says “Work, work.” at a lower volume. Press M or click the speaker to toggle all launcher sound.

### Units, combat and sight

- **Large armies settle around move and rally points without circling endlessly. Units on Attack-Move still react to enemies.**

### Interface, options and minimap

- **Ordinary allied waves no longer trigger repeated attack alerts. Allied unit alerts require full shared control, and building alerts respect help settings.**

## 0.18.0 (2026-12-18)

Spell Books, building selling, custom Engineering Upgrade swaps, sharper 3D portraits, signed Android ARM64 APKs, Fog of War and picking parity, smoother mass battles, and a responsive Windows launcher.

### Highlights

- **Spell Books open interactive submenus and keep hidden passives active.** Clicking a unit or item Spell Book opens its spells packed into the command card with Cancel, merges books that share a base order, enforces shared cooldowns, supports multi-level and Hero-learnable books, and keeps contained item stats, auras, and combat passives active when a Spell Book is disabled ([Spell Book](docs/games/warcraft-3/spell-book.md)).
- **Sell and deconstruct custom-map structures cleanly.** Buildings now support Charge Gold and Lumber buttons with gold and lumber tooltips, instant zero-duration sell abilities, authored range and self-cast Unsummon Building, and immediate placement footprint and portrait cleanup when a structure is removed.
- **Cast active item abilities directly from units, buildings and Spell Books.** Active item abilities placed on units, buildings, or inside Spell Books (such as Scroll of Protection, healing, mana, speed, dispel, wards, and figurines) now appear on the command card with their Warcraft III 1.29.2 targeting, mana costs, cooldowns, and spell events, while pure powerups and passive item bonuses stay hidden.
- **Custom Engineering Upgrade swaps Hero skills cleanly.** Stock and custom Engineering Upgrade abilities — learned by a Hero, added directly, or carried inside an enabled or disabled Spell Book — now apply their ability swaps across the Hero Skills menu, command card, orders, passive auras, cooldowns, and stat bonuses.
- **See sharp 3D portraits for tiered buildings, morphed units and custom models.** Embedded-camera models without a Portrait animation fall back to Stand instead of Birth or Walk, tiered buildings and alternate forms show their upgraded models, map-imported portrait models resolve reliably, camera-less models stay cleanly blank, and unit vertex colour tints portraits as in 1.29.2 ([Unit Portraits](docs/games/warcraft-3/unit-portraits.md)).
- **Shop buttons stay in map order, refresh live and keep unaffordable units clickable.** Sold units place in map list order instead of letting later creeps jump ahead of earlier ones, custom item position edits move shop buttons cleanly, moving a Hero into or out of range enables or disables buttons live without reselecting, and unaffordable or restocking sold units stay clickable so clicks report the retail error message ([command card layout](docs/games/warcraft-3/command-card-layout.md#a-shops-card)).
- **Switch teams and cycle slots by clicking lobby headers.** Hovering a force or Observers header in custom-force lobbies highlights it white, and clicking moves into another group's first open slot or cycles through open slots in your current group across LAN, online, and single-player custom games.
- **Lobby chat keeps focus, uses 1.29.2 colours and clears old history.** Entering a LAN lobby focuses the chat box right away and keeps focus after pressing Enter, player chat uses gold names with white text alongside grey join/leave and light-blue status notices, and starting or joining a fresh lobby or map clears previous chat history.
- **Flying builders cross towers directly instead of detouring.** Flying and pathing-disabled builders now approach and cross tower walls straight for Repair, Unsummon, Move, and Patrol orders, runtime Locust pathing applies immediately, and custom Crow Form morphs resolve cleanly.

### LAN, internet and replays

- **Double-click a LAN game to join immediately.** Double-clicking a listed LAN game joins it right away, and the same double-click and keyboard activation now work in Single Player saved game, profile, custom campaign, and online map browser lists.
- **Replacing a joined guest's lobby slot kicks them cleanly.** Changing an occupied player or observer slot to Computer, Open, or Closed disconnects the displaced guest immediately and returns them to the game browser with a notice.
- **Hosted LAN games appear once in the browser and leave no zombie lobbies behind.** Multi-homed hosts deduplicate by session instead of listing once per network interface, stale browser entries clear on match load and port changes, and leaving a lobby shuts down the local server cleanly and refuses late non-rejoin connections after match start.

### Interface, options and minimap

- **Custom unit icons now appear in building queues and transports.** Custom units, buildings, and Heroes from map object data (and custom icon edits on stock units) now show their authored icons in training, construction, upgrade, revival, and cargo panels instead of blank slots.
- **Building construction progress bars stay in sync with completion and worker exit.** Construction progress now tracks the build timer across every race instead of hit points, pauses cleanly, stops premature HP regeneration during construction, and no longer resets to zero while a worker is still inside.
- **Clicking animated custom models, upper building roofs, and overlapping units matches Warcraft III 1.29.2.** World ray picking now tests both visible bone-skinned mesh triangles and animated or bone-parented collision shapes (including cylinder shapes), ranks direct mesh hits ahead of collision-only hits when models overlap, and no longer drops custom models whose per-geoset bounds are missing or stale.
- **Click the idle worker button or press F8 to cycle through all idle workers.** Repeating either input within one second advances through every eligible idle worker and wraps around; waiting a second or longer resets to the first idle worker, and holding Shift toggles each worker in the selection.
- **Open Build and Hero Skills submenus stay open during background events.** Periodic spawns, no-op scripted selection updates, item stat changes, scripted item uses, instant inventory clicks, and entity right-clicks no longer reset an open submenu or active placement cursor back to the root card.

### Units, combat and sight

- **Fog of War visibility matches Warcraft III 1.29.2 across fog, black mask, fog modifiers, and Hide Terrain.** Disabling Fog of War while keeping the black mask enabled now clears fog only on explored terrain, minimap, and units while keeping never-explored areas masked; fog modifiers respect unit visibility ordering; unit fog and mask queries match 1.29.2; Hide Terrain disables the dark mask; and map config runs reliably regardless of script whitespace ([Fog of War and cinematics](docs/games/warcraft-3/fog-and-cinematics.md)).
- **Cannon Towers and artillery hit incoming waves on 1.29.2 timing.** Artillery shots now travel by 2D map distance, step at launch, and evaluate splash at the sub-tick impact moment, while towers and siege units keep pending windups inside range buffer and retarget immediately when a target leaves range or enters minimum range.
- **Custom and non-melee builders keep one Build button and construct properly.** Builders from neutral, creep, demon, naga, and critter races now construct worker-inside autonomously, explicit build abilities no longer duplicate Build buttons, and removing a builder's innate build ability hides it cleanly.
- **Dead units and towers stop attacking, lingering and looping sounds.** Defeated units clear looping sounds, combat, and passive effects immediately, hide cleanly when their model has no Death or Decay animation while keeping 1.29.2 corpse decay timing, obey the 0.405 life death threshold, and no longer linger as fog-of-war building ghosts.
- **Eliminated periodic unit-movement hitches in sustained mass melee battles.** Sped up crowded detour pathfinding, custom-map unit lookups, and night-time aura checks so large Footman Frenzy fights stay smooth without tick stalls.

### Custom maps and scripts

- **Map chat commands like `-tip off` and `-zoom` now work reliably in custom maps.** Chat triggers with empty exact-match patterns (World Editor's default) now fire on every message, multiple matching triggers keep their own chat string values across actions and waits, raw chat text preserves spaces, quotes, `//`, and trailing words, and zero-duration camera field updates read back immediately ([Chat](docs/games/warcraft-3/chat.md)).
- **Building-derived custom units obey Is a Building = False and RoC/TFT object edits.** Custom units based on Frozen Throne buildings (such as Graveyard units in Lego Wars) move and behave as regular units when marked non-building, builders can still construct them when listed in Builds, and dual-table unit edits like projectile launch offsets apply in both editions.

### Looks and sound

- **Shop interactions now play retail Warcraft III 1.29.2 sound feedback.** Neutral shops speak their greeting when selected with a nearby patron (and click otherwise), shop button clicks play one interface click even across multi-selected shops without playing world-pickup sounds, hired mercenaries and Tavern Heroes (including awakened Heroes) play their ready voice line once for the buyer, and pawning an item plays the shop's 3D gold sound at the carrier.

### Launcher and website

- **Signed Android ARM64 APKs now ship in GitHub Releases and on the download page.** Android gaming handhelds, tablets, and phones get Open Work Work launcher icons, leanback banner metadata, and D-pad/controller navigation in the MPQ importer and game ([Android](docs/android.md)).
- **Windows launcher stays responsive while checking for updates.** Startup staggers controller, audio, update, and statistics setup across frames, switches Windows update checks to asynchronous HTTP with immediate cancellation and automatic proxy support, bounds shutdown waits, and clears the updater busy state atomically so F5 or Try Again never drops a refresh.

## 0.17.2 (2026-12-17)

Upgrade whole rows of towers and buy from every selected shop in one click, keep custom hotkeys and Shift-queued builds working, and teleport cleanly with Scroll of Town Portal.

### Highlights

- **Upgrade every selected tower at once.** Select a group of identical towers or structures and click an upgrade to start every eligible building in the subgroup as resources and limits allow. Cancel stops all of them together.
- **See every custom Hero skill in the learn menu.** Custom Hero skills that share a grid slot, omit a learn icon or share a base ability like Channel now all appear in the Hero Skills menu instead of hiding behind another skill.

### Interface, options and minimap

- **Use custom hotkeys across towers, shops, abilities, Cancel and Hero revival.** Custom map hotkeys, per-level Hero spell hotkeys, Altar Revive and Tavern Awaken hotkeys, Escape on Cancel and the Q key now work as in Warcraft III 1.29.2.
- **Learned passive skills show one icon on the command card.** Learning Spiked Carapace or another passive skill no longer adds duplicate icons for related unit passives.

### Units, combat and sight

- **Buy or train from every selected shop and production building in one click.** Select multiple Summoning Shrines, shops or Barracks in the same subgroup and click once to buy or queue at every eligible building, filling the shortest training queue first.
- **Keep Shift-queued building placement active while workers build.** Peons and Wisps stay selected inside construction so Shift-clicking keeps placing buildings, and unrelated upgrades or finished training no longer cancel an active placement outline.
- **Planned and unfinished towers stay out of combat.** Translucent build previews and buildings still under construction no longer attack passing enemies, retaliate, project auras or count toward tech requirements.
- **Builders and flying units no longer get trapped by towers.** Flying and pathing-free builders cross surrounding towers to build and repair, ground buildings can be placed beneath flyers, structures block only their pathing footprint, and units walk through Ghost holders.
- **Custom Stampede and wave spells hit enemies again.** Custom map wave spells read plural target rules, keep their cast rank while in flight, and still collide when missile art is hidden.
- **Scroll of Town Portal, Mass Teleport and teleport items snap to ground and minimap clicks.** Click near a friendly structure or unit on the ground or minimap to teleport, including custom Town Halls; item charges are spent when the teleport finishes instead of when channeling begins, and Staff of Preservation, Staff of Sanctuary and Diamond of Summoning follow 1.29.2 targeting rules.

## 0.17.1 (2026-12-17)

Windows players can update straight from 0.16.0 to 0.17.1, including all the changes in 0.17.0.

### Highlights

- **Windows updates can get past 4.jpg.** If the launcher stopped while unpacking that picture, press F5 and
  wait for 0.17.1 to appear in What's New. Choose Update or Try Again, then Restart when the download is ready.

## 0.17.0 (2026-12-17)

Give orders without moving the cursor off your target, try the new tower defense combat fixes and tune HDR on Linux. Mapmakers can follow each edit as it happens.

### Highlights

- **Give orders right under the cursor.** Click the left stick to aim freely with the right stick or trackpad. Hold LT or L2 to see the Xbox or PlayStation button for each command. Choose a command and the cursor stays on your target.
- **Hold the lane in tower defense.** Waves keep their spacing through turns and fast towers fire more often. In Legion TD, hidden towers stop picking new targets when their fighters take the field.
- **Play in HDR on Linux.** Enable HDR on a compatible Wayland desktop or in Gamescope. Choose Options → Video → HDR → On and restart the game. Bright effects can shine while text and menus stay at a comfortable brightness.
- **Watch the editor follow a batch of changes.** Turn on Follow agent in the Agent tab. The camera pans to each new location and a ring marks nearby edits. Pan or zoom to take back control. One Undo still reverses the batch.
- **Get the full chain from bouncing attacks.** Custom towers can bounce shots without Moon Glaive. A direct Corruption hit benefits from the armor reduction immediately. Splash attacks no longer poison the main target or drain its mana with Feedback.
- **Use both Steam Controller pads and the rear grips.** Choose the optional Steam Input layout for the 2015 or 2026 controller. Aim with the right pad, squeeze the right grip to select a worker, then point at a tree and squeeze the left grip to send the worker there.
- **Preview your map in daylight.** The editor shows the map at noon. Trees keep their colours and shadows beside lamps, and buildings show their finished models even when they have several idle animations.
- **Calibrate HDR on the map you’re playing.** Open F10 → Options → HDR Calibration. Set the white level for your room, check highlights and shadows, then switch back to Scene to compare the saved and adjusted settings on the same view.

### Custom maps and scripts

- **Copies of units and items keep their original stats when a map edits the base object.** A Flare Tower in Wintermaul can keep its Piercing attack when the original Guard Tower changes to Chaos.

### Fixes

- **The launcher cursor moves smoothly on high-refresh displays.** The pointer follows the desktop refresh rate, including on 120 Hz and 240 Hz monitors.
- **Panning past a region no longer flashes its colour across the editor.** When you zoom in close, the visible part keeps its outline and tint.

## 0.16.0 (2026-12-16)

Inspect enemy inventories, split construction orders among workers and get towers firing again in custom maps.
Earlier saves won’t load in 0.16.0. Finish saved games before updating.

### Highlights

- **Inspect another Hero’s items.** Select a visible ally or enemy and hover over an item to read its tooltip. You can check what an opponent is carrying even without shared control.
- **Spend several skill points in one visit.** Choose a skill and the menu stays open while you have points left. You can read the next rank’s effects before spending another point.
- **Share building orders among selected workers.** Select several workers and place a row of Farms. Each new site goes to an available builder, even when you hold Shift.
- **See where a building won’t fit.** The preview faces the right way as soon as you place it. Red squares show which parts of the site overlap another building.
- **Send your tank through a gap in the trees.** Right-click a tree canopy in Battle Tanks and green arrows mark the point you clicked. Your tank starts moving sooner on long detours around the trees.
- **Read small labels above your tank.** The letters in small floating labels now fit their spacing. Watch for the gold Overdrive text above your tank in Battle Tanks.
- **Browse release highlights in the launcher.** Step through the highlights and click a screenshot to enlarge it. The installed version’s pictures and notes are available offline.
- **Find changes by topic.** Open the list of changes and choose a topic to see its entries. You can return to the highlights from the same screen.

### Computer players and creeps

- **Computer Heroes can teleport home to defend a town under attack.**
  They can use Town Portal or a Staff for defense. A Hero hit at 300 life or less can also escape
  with the Staff, even against a distant attacker.
- **Computer players now account for obstacles when choosing trees and Farm sites.** Woodcutters follow
  the original opening orders at both Plunder Isle starts, and the seventh and eighth Farms at the
  north-east start go to the same sites as in 1.29.2.

### Units, combat and sight

- **Starfall and Death and Decay now hit units at different times.** Each unit takes Death and Decay damage
  once a second after its first hit. Stars fall at varying intervals, even after loading a saved game.
- **Scripts can tell which spell a unit was casting when it stopped or died.** A spell's end trigger
  now sees the interrupted order. The death trigger still sees no active order.
- **Large groups take turns finding a way out.** Walkers on clear, straight routes can start together sooner than those
  working around obstacles. Units leaving a crowded spawn step out along the sides and wait for room to turn.
- **Trained Druids of the Claw and Spirit Walkers now get the right mana when changing form.**
  Spirit Walkers also trigger spell effects just once and finish switching forms after 0.7 seconds.

### Custom maps and scripts

- **Custom map scripts can finish a pause and resume after a vote.** A map can wake its own script to
  restart play. In single player, a choice lets the opening turn finish and leaves independent waits
  intact. Repeated script waits also keep their pace at Normal and Slow game speeds.
- **Custom towers and armored waves deal and take damage closer to the original game.** Wintermaul's Flare Towers now land splash shots where they aimed, Element TD creeps gain their difficulty armor and Legion TD Crabs die at the low-life threshold.
- **Towers in Counter-Strike TD and other custom maps keep firing and finish selling during combat.**
  Towers can use a scout's vision and switch targets after a kill. Idle workers leave passing enemies alone.

## 0.15.0 (2026-12-15)

Ferry ten Grunts at once, check your Hero’s inventory while shopping and watch a replay through the computer’s eyes.
Everyone in a LAN or online match needs 0.15.0. Earlier saves and replays won’t load.

### Highlights

- **Take ten Grunts across in one trip.** An Orc Transport Ship can now carry all ten passengers. Check their life bars and click a portrait to unload that unit. The yellow bar above your ship shows how full it is even after you select something else. Enemy cargo stays hidden.
- **Watch a replay from the computer’s seat.** Switch to a computer player to see its gold, lumber, food and minimap. Jump ahead in the recording and those panels still show what that player could see.
- **Check your Hero’s bags at the Goblin Merchant.** Select the shop to see what the current buyer is carrying. The inventory updates as you buy or sell items and follows the next buyer when your Hero walks away.
- **See how long your Militia have left.** Militia created by a custom map show their remaining time and turn back into Peasants when it runs out. Use Back to Work to send them back early.
- **Read command errors above the portrait.** When a Hero is short on mana, the warning appears higher up in larger type. Long ability descriptions wrap sooner, and death notices leave more space after the Hero’s name.
- **Choose whether to see dialogue during play.** Turn off Subtitles to hide spoken lines while keeping the speaker’s portrait, chat and map messages. Map authors can still require a particular line to appear.
- **Turn a special effect on all three axes.** Map authors can tilt, roll and turn an effect without stopping the script. They can also jump to a particular moment in its animation, even while it’s paused.
- **Place effects on the water’s surface.** When a map places an effect over submerged ground, it starts at the surface. Scripts that ask for the height at that spot get the same answer.
- **See spell effects through the water.** A spell that extends below the surface stays visible down to the riverbed. Terrain still hides the part of the effect that lies underground.
- **See through invisible units more clearly.** Overlapping parts of an invisible unit no longer make it look solid. You can still see through openings in the model.

### LAN, internet and replays

- **Brief disk stalls during replay recording no longer freeze the match.** The host writes replay data in
  the background and waits for pending writes to finish before making the replay available.
- **The LAN list and lobby now show the host's extra settings.**

### Interface, options and minimap

- **Hold Ctrl and Shift and click a unit to add visible units of its type to your selection.**
- **Space now recalls a newly saved camera position after an attack alert.**
- **The portrait rounds life up and shows only whole mana points available to spend.**
- **Paused Heroes keep their inventory and regain their commands when play resumes.**
- **Long chat messages wrap later on widescreen displays.**
- **Idle Arcane Towers show Feedback and leave Stop unlit.**
- **The Abomination’s panel shows its Undead classification.**

### Computer players and creeps

- **Computer players resume their scripts when you load a game.**
- **Computer units can use Healing Salve on themselves and wounded allies.**
- **Computer units can drink healing potions in response to scripted hits, splash damage and Cleave.**
- **Computer units use escape potions, summoning items and Scrolls of Speed as hits land.**
- **Computer Heroes save Invisibility for an incoming hit.**
- **Computer Priests keep healing wounded allies after a map script switches Heal off.**
- **Disarmed computer Heroes now move away when hit without marching back to their post.**
- **Computer Footmen can turn back on a pursuer while stepping away.**
- **Unarmed computer guards return to their posts after fleeing a hit.**
- **Computer guards fight their way back after Sleep.**
- **Computer Mountain Giants can grab visible trees up to 800 units away when hit.**
- **Creeps can spot completed buildings near their camp.**
- **Rock Golems can throw a boulder from their camp when a nearby creep spots an enemy.**
- **Storm-hags and Dark Troll Shadow Priests save Sleep when facing a lone attacker.**
- **Computer woodcutters stay near town and choose consistently between equally distant trees.**
- **Computer builders choose the same side of a grid tie as the original game.**
- **Map triggers receive computer combat orders when a target dies or an attacker retreats.**

### Units, combat and sight

- **Packed groups can step out to either side and keep separate lanes on long walks.**
- **Units waiting for a path keep their place when more orders arrive.**
- **Groups spend less time finding a place to stop at blocked destinations.**
- **Units take a direct approach to the near edge of isolated ground.**
- **Ground units stop just short of a move destination.**
- **Followers turn toward the last place they saw their ally.**
- **Armed units can follow an enemy with Move.**
- **Workers make room for each other on their first trips to gold and lumber.**
- **Wisps now go around standing units when only one pathing column is free.**
- **Peons turn before boarding a nearby Burrow.**
- **Acolytes turn toward Haunted Gold Mines and start earning gold once they reach their slots.**
- **The first Wisp in an empty Entangled Gold Mine works five seconds before earning gold.**
- **Workers need mutual full control to share an ordinary Gold Mine.**
- **Zeppelins turn before flying to pick up a passenger.**
- **Units give earlier customers room at crowded shops.**
- **Heroes take a direct route to a shop and turn toward it before selling at the edge of range.**
- **New hires and trained units can leave through free gaps beside other units and trees.**
- **Altars charge the right price and revive Heroes on time.**
- **Heroes now draw from a shared list of names across players.**
- **Peasants can carry and use items when a map gives them an inventory.**
- **Heroes turn as they walk into range to use an item at a point.**
- **Melee units can land hits between repeated Attack Move orders.**
- **Idle and attack-moving units prefer threats such as Footmen over nearby buildings.**
- **Idle units wait for the map’s reaction delay before starting a shot or chase.**
- **Attackers walk straight toward a building when they can reach it along that line.**
- **Melee units can reach an enemy behind paused allies.**
- **Melee units can catch a fleeing enemy with their next swing.**
- **Ranged units can finish a shot at a fleeing enemy and switch targets between shots.**
- **Arrows keep the damage bonuses they had when fired.**
- **Rifleman shots and Storm Bolts land on time.**
- **Footmen get credit for arrows they send back with Defend.**
- **Hardened Skin subtracts its damage reduction once from a critical hit.**
- **Armor now reduces the Potion of Vampirism's bonus damage.**
- **Physical attackers accept orders to approach a Banished enemy.**
- **Shades, Magic Sentry towers and Sentry Wards check for invisible enemies every half second.**
- **Firing from fog briefly reveals the firing position.**
- **Chain Lightning waits a quarter second before each strike, including the first.**
- **Breath of Fire now travels outward from the Brewmaster.**
- **Fan of Knives now hits enemies as the knives reach them.**
- **Ensnare now catches units when the net reaches them.**
- **Acid Bomb deals damage as soon as the bottle lands.**
- **Locust Swarm now deals damage when each missile hits.**
- **Carrion Swarm shares its remaining damage among enemies struck together.**
- **Volcano now spaces its rocks and sizes their blasts to match the map’s ring count.**
- **Researched Fragmentation Shards now hit nearby Medium and Unarmored units.**
- **The Infernal now deals its first Immolation damage when it lands.**
- **Chemical Rage now transforms the Alchemist on time.**
- **Storm Crows can autocast Faerie Fire on idle enemies as soon as research finishes.**
- **Storm Crow Form reports Faerie Fire activation only on landing.**
- **Banshees keep Curse ready when a nearby creep camp first spots an ally as they spawn.**
- **Mass Teleport can target Neutral Hostile units.**
- **Ancestral Spirit now checks sight of the targeted corpse.**
- **Spirit Walkers stop within casting range of a distant Tauren corpse.**
- **Replenishment potions start restoring life and mana after one second.**
- **Healing Wards start healing half a second after placement.**
- **Destroyed buildings now get their full decay time.**

### Custom maps and scripts

- **Large maps such as DotA load player colours and ability settings faster.**
- **Custom maps spend less time updating command cards when triggers change player resources.**
- **Custom maps can pause and resume floating text.**
- **Loading a game preserves trigger counts.**
- **Moving an effect along one axis preserves its other coordinates.**
- **Map scripts can jump to a different position in a looping sound.**
- **Repeated triggers no longer stack the same playing sound handle.**
- **Map triggers can interrupt a Clarity Potion before it is spent.**
- **Custom map scripts can order a Hero to drop a carried item at a point.**
- **Map scripts can read a tome’s charge after pickup.**
- **Map scripts can unload a single Wisp from an Entangled Gold Mine.**
- **Map scripts now skip boundary trees when searching a region.**
- **Custom map scripts can count and remove friendly aura buffs.**
- **Custom map triggers now see buffs disappear when units die.**
- **Map scripts can identify six more kinds of temporary summons by their buffs.**
- **Expired Mirror Images now disappear after their death triggers run.**
- **Scripts can still find a unit by owner or type during the frame that removes it.**
- **Transmute hides the victim after death triggers run.**
- **Scripts can still see Sleep immediately after dealing damage.**
- **Death Coil now tells map scripts when it hits an enemy before dealing damage.**
- **Map triggers now detect hits from illusions that deal no damage.**
- **Custom maps can track more hero spells through buffs and damage triggers.**
- **Maps now receive both notifications when Impale ends.**
- **War Stomp now lands on time for map triggers.**
- **Death and Decay and Starfall stop hitting other units when a map trigger kills the caster.**
- **Hero revival triggers run as soon as a script brings the Hero back.**
- **Map triggers can observe a newly trained unit's first rally order.**
- **Walkers start on the next movement update and trigger regions as they cross.**
- **Region triggers handle walkers entering together in registration order.**
- **Map scripts can read the opening camera move in their first timer.**
- **Scripted supply changes no longer inflate peak food scores.**
- **Map scripts calculate fractional costs and display large numbers more accurately.**
- **Custom map scripts now match Warcraft III when rebuilding teams and checking long strings.**
- **Long scripts share a work limit across calls and can resume after a wait.**
- **Functions started by a resumed script wake in launch order when their waits match.**
- **Custom map scripts now continue past SetPlayerUnitsOwner.**
- **Map scripts can continue through preload batches and automation markers.**
- **Custom maps can read tournament scores without stopping their scripts.**

### Looks and sound

- **Cutscenes can quiet movement, unit responses, combat, spells and fire separately.**
- **Scripted sounds can vary in pitch again.**
- **Nearby ambient loops now reach both speakers.**
- **Upkeep and completion sounds play at their intended volume.**
- **Footmen and Priests stand at the centre of their selection circles.**
- **The dark map border now follows the terrain.**
- **New models use less temporary memory when their textures first appear.**

### Fixes

- **Healing Salve starts healing after one second.**
- **Loading a save restores each sound’s own playback settings.**

## 0.14.0 (2026-12-15)

Build map rules with clickable blocks, add units to a group with Shift-double-click and check Hero progress at a
  glance.
Everyone in a LAN or online match needs 0.14.0. Saves and replays from earlier versions won’t load.

### Highlights

- **Build your first trigger with blocks.** Press F4 in the map editor and choose **+ New rule**. Try giving a player
  100 gold every ten seconds while their treasury is below 900. Click the values to change them, add a condition or
  rearrange the actions.
- **Add every visible Rifleman to your group.** Hold Shift and double-click a Rifleman. The other Riflemen on screen
  join your selection up to the group limit, and your selected Footman stays with them.
- **Spot the wounded unit in a group.** Each portrait in the classic selection panel has its own health bar. The frame
  around the active subgroup shows whose commands you are looking at.
- **See who has a skill point to spend.** The larger Hero portraits show blue mana bars and a framed count of unspent
  points. The glow stays on when you select a building and disappears when you spend the last point.
- **Check your progress to the next level.** Hover over the experience bar to see the running total beside it, even
  with Enhanced Tooltips off. A level three Paladin starts at 500 / 900.
- **Find the first idle worker with F8.** F8 and the idle-worker button pick the same available worker. Give that
  worker a job and press again to find the next one.
- **Check the price before selling an item.** Hover over an item in your inventory to see its localized name and what
  a shop will pay. Items you cannot sell leave out the price and the selling instructions.
- **Keep chat in view on a widescreen display.** Chat lines stack at the left edge, beside the map’s own messages.
  When a map clears its text, you can still read what other players said.
- **Aim more accurately on uneven ground.** The view on sloped terrain now uses the intended camera height. On Lost
  Temple, all eight comparable ground clicks landed within half a world unit per axis of the original game.
- **See short spell effects in custom maps.** A map can create an effect and immediately destroy it to clean up.
  Thunder Clap, Holy Bolt and Stampede still get to play once when the model has no death animation.

### Interface, options and minimap

- **Minimap flares and rings animate again while attack alerts leave chat clear.** Attack alerts, ordinary pings, and
  pings with extra effects display their own animations from the first ping on a map. Own unit, own town, and allied
  town alerts keep their sound and minimap cue while leaving existing chat and scripted messages visible.
- **Choose who buys from a Goblin Merchant and see how many items remain.** Use Select User to direct your purchases
  to an eligible unit nearby. The arrow shows which unit will receive them. At the Goblin Merchant, in-stock items
  stay lit when you lack gold or inventory room, and clicking explains why the purchase cannot go through.
- **Double-tap a group to find its first unit or press Space with no history to return home.** A single press still
  recalls the group without moving the camera.
- **Ctrl-click and double-click keep the inspected unit selected.** Clicking an enemy or an ally you cannot control
  selects that unit on its own.
- **Command cards show research requirements for passive abilities and upgrades.** Liquid Fire, Cannibalize and Human
  passive upgrades show their prerequisites. Upgraded Undead town halls keep Research Backpack in the upper-right
  slot.
- **Archer, Transport Ship and Militia buttons follow the unit’s current state.** The Hide button lights up at night
  while the Archer stays selected. Load stays available, and Unload appears as soon as a passenger boards. Repair,
  Harvest, and Build return when the Militia becomes a Peasant again.
- **Spell buttons show mana shortages and autocast tooltips explain right-clicking.** The normal colours return once
  the unit has enough mana. Clicking the button or using its hotkey while short on mana shows the usual error without
  opening targeting. Heal, Repair and other abilities with authored hints say whether right-clicking will turn
  autocast on or off.
- **Armor bonuses show fractions and tooltips refresh under a stationary cursor.** A level 1 Paladin shows 4 armor,
  and a Footman under rank 1 Devotion Aura shows a green +1.5 bonus. Changing selection refreshes the tooltip for the
  new command and clears it when the cell is empty.
- **Gameplay transmissions finish during story choices.** The selected unit's portrait returns when the scene ends,
even while a single-player choice is open. Game text and chat remain visible alongside the transmission.

### Computer players and creeps

- **Computer units use Clarity Potions and try their newest healing items first on a hit.** Units with an inventory
  drink Clarity when they need the mana it restores. A Hero can drink Restoration followed by Healing if enough life
  is still missing.
- **Custom maps can follow computer attack orders and direct attack completion.** `AttackMoveKill` reports the point
  `AImove` for each assault member that takes the order. Custom-map order triggers receive 851974 after the unit
  finishes its swing against a target that died.
- **Computer Necromancers start with Raise Dead autocast off.** Maps can still set an explicit starting autocast
for the unit.

### Units, combat and sight

- **Workers enter busy mines in arrival order and Acolytes approach closer before mining.** A waiting worker keeps its
  place through a save and reload. At a Haunted Gold Mine, an Acolyte walks into range before taking a slot.
- **New neutral shops wait two seconds before selling units or items.** A fresh Goblin Merchant shows its stock with
a Nearby Patron requirement until it opens and the buyer's inventory appears.
- **Heroes show Drop Item on the walk to a shop and sell as soon as they reach it.** Custom maps receive the pawn and
  drop callbacks when the Hero sells the item. They no longer wait for the next movement tick after arriving.
- **Right-clicking a neutral Gold Mine or an enemy sets a fixed rally point.** Trained units go to the location the
  producer stored.
- **Altars remember removed Heroes and kill experience stops at the level cap.** The next hero's button and tooltip
  show the required town hall tier, including after loading a save. A hero who reaches the map's maximum level earns
  only enough experience to reach it. Capped heroes still reduce nearby allies' share when the map enables that rule.
- **The Goblin Tinker revives in normal form.** Dying in Robo-Goblin form removes its bonus armor and life, and the
  Tinker can cast Robo-Goblin again after revival.
- **Unit death times and siege corpse decay follow the map’s settings.** Deaths follow the unit's Object Editor
  setting even when the model's Death clip is shorter or longer. Remains such as Demolishers and Meat Wagons now skip
  the flesh phase, matching Warcraft III 1.29.2.
- **Destroyer mana drain starts at full mana and stops at zero.** A Destroyer can no longer build up negative mana.
- **Stock Heroes regain mana at the correct rate and invisibility preserves Brilliance Aura.** These heroes gain mana
  from Intelligence. Custom heroes with an authored base mana pool also use their configured regeneration rate. Allies
  inside the aura's range keep its mana regeneration.
- **Devotion Aura and the Ancient Janggo linger briefly after units move apart.** Their buffs and bonuses expire
  together, and a Paladin hidden by a map script still supplies Devotion. The Janggo's speed bonus lingers outside its
  range, and Devotion Aura lingers after losing its source.
- **Dust of Appearance and Scroll of Protection reach units whose collision touches their area.**
Near the edge, a unit can be revealed or gain armor while its center is outside the radius.
- **Scroll of Regeneration applies the life regeneration buff and starts healing one second after use.**
Reading another scroll refreshes the duration while the healing pulses keep their schedule.
- **Carrion Swarm and Impale reach nearby enemies sooner.** The Dreadlord’s wave then reaches farther targets as it
  travels, and victims report the Carrion Swarm buff during their hit. Later spikes reach enemies farther along the
  wave. Damage still lands when each victim falls back down.
- **Death and Decay and Earthquake apply their buffs, and Starfall keeps fractional damage.** The Death and Decay
  marker clears on Stop. Earthquake marks buildings on each pulse, including friendly ones. A Starfall hit takes 17.5
  life from an unarmored Scout Tower.
- **Cleave respects armor type and uses a different damage calculation from Thorns.** A Pit Lord’s Cleave deals half
  its normal splash damage to fortified units such as Siege Engines. Thorns Aura and Spiked Carapace keep their melee
  damage return through armor and Hardened Skin. Cleave keeps its fractional damage and critical bonus against a
  target with Hardened Skin.
- **Charm, Transmute, Silence and Howl of Terror recognize more target restrictions.** The Dark Ranger and Alchemist
  can use their ultimates on eligible units with Spell Immunity. Silence can catch a spellcaster with an empty mana
  pool, and Howl skips enemies without a weapon.
- **Scripts see Inferno summon events earlier and can track expired summons.** Map scripts can read the hidden
  Infernal before it lands. The meteor still deals damage, stuns enemies and reveals the Infernal at impact. Water
  Elementals drop their summon buff when their timer runs out. Spirit Wolves and Brewmaster split spirits remain
  readable by map scripts as hidden, dead units.
- **Shadow Meld follows the running day/night transition.** Archers standing at dusk hide together after their
Day/Night Duration. Archers created once night has begun still hide right away.

### Custom maps and scripts

- **Deep recursion works and division by zero stops only the affected script.** A test map completed 20,000 nested
  calls. Reading an unassigned local variable ends the affected thread. Explicit zero, false and null values remain
  valid across saves.
- **Script handles keep distinct IDs and stored handles respect their types.** Data keyed by a destroyed group stays
  separate from its replacement. Flushing a whole table retires it. Clearing a single child or mission leaves the rest
  usable.
- **Tied timers fire in start order and timer dialogs can count down independently.** Restarting moves a timer behind
  earlier starts at the same deadline. A dialog can count down during a pause, and loading a save restores its bound
  timer display.
- **Triggers run callbacks in registration order and can safely clear conditions.** Every condition runs even if an
  earlier one returns false. Actions run only when all conditions pass. Clearing the conditions leaves the actions
  intact.
- **Construction finish triggers run before worker orders and train cancellations precede refunds.** A map can
  redirect a Peon in its Burrow's finish callback before the Peon emerges and starts mining. The cancelled unit's cost
  is returned once after the callbacks. Upgrade-cancel triggers still see the refunded balance. `GetUnitCurrentOrder`
  keeps reporting Harvest for a Wisp that entered the Entangled Gold Mine under that order.
- **Triggers can adjust damage and react during player-state and variable changes.** Target-unit callbacks can edit
  the pending amount even during nested damage. Death callbacks run for the player before the unit when a script kills
  it.
- **Frost Nova reports separate hits and Lava Spawn splits avoid duplicate summon events.** The primary target
  receives the zero-damage notification followed by the two damage callbacks, so map scripts can react to each hit
  independently. The original Firelord cast still triggers the summon event, and all later copies split on their usual
  schedule.
- **Scripts read the correct Cyclone, Devotion Aura and Envenomed Spears buffs.** Cycloned targets report `Bcy2` for
  the spell's usual duration. Both buff query natives see the aura, and a nearby Paladin restores it at the next
  refresh after a script removes it. A Wind Rider's stock poison reports `Bpoi` even when two Wind Riders attack the
  same unit.
- **Custom maps can change ability icons, positions and tooltips by rank.** The command card shows the script's text
  for the current rank. Other ranks keep their own text, and loading a save restores the map's authored tooltips.
  Scripts can set the active and research tooltips and change ordinary and active ability icons and grid positions.
- **Scripts can lower ability ranks and remove learned Hero abilities.** Lowering a rank stops at one. Removing Spiked
  Carapace ends its armor bonus and damage return. The Hero keeps unspent points and can learn the ability again at
  rank one.
- **Maps can rearrange inventories, query item flags and change item names and icons.** Moving an item to an occupied
  slot swaps the two carried items. GUI item-type conditions use the map's authored item flags. Existing and new items
  of that type share the changes. Reloading a saved game restores the authored item text.
- **Scripts can read localized names for items and upgrades.** An unknown object ID returns `Default string`. An empty
  rename leaves a unit’s current name in place.
- **Group searches handle Locust units, rectangle edges and recently removed units more accurately.** Custom map
  scripts now match Warcraft III 1.29.2 when they gather units for area spells and triggers. This matches the measured
  callback order when a filter picks or updates units as it runs. After the unit expires, its slot reads as null and
  group callbacks still visit the remaining units.
- **Maps can use reversed rectangle corners, full region cells and terrain queries.** Rectangle constructors and
  setters sort each axis, including when a script supplies the corners as locations. Adding or clearing a rectangle
  updates the cells containing its corners and every cell between them, matching Warcraft III 1.29.2. Terrain queries
  use the loaded map's tile palette, and location heights retain the fractional terrain height.
- **Scripted teleports stop movement at map boundaries and rally orders report the intended point.** Units teleported
  with SetUnitPosition or SetUnitPositionLoc stay within the measured map limits and stop following their previous
  Move order. An untouched rally reports the map origin, and right-clicking the ground to rally leaves the producer
  idle for scripts.
- **Maps can query selection and height, move effects, interrupt attacks and end timed life.** A map can move a
  special effect to ground level at a location or set an absolute height in world coordinates.
- **Optional functions can be absent and game cache keys ignore case.** A missing name leaves the caller running, and
  an exact match runs immediately. Scripts can read, replace or clear values using a different capitalization of the
  same mission name or key.
- **Mixed boolean expressions, real comparisons and math functions handle more edge cases.** Mixed `and` and `or`
  chains evaluate from the left. Invalid roots return zero. Real equality tolerates small differences while inequality
  compares values directly.
- **JASS decimal literals and real sums follow the measured rounding rules.** Actual real values passed to `R2I` still
  clamp to the signed integer range. Custom maps get the measured results for small offsets, decimal boundaries and
  expressions such as `R2I(1.1 * 10.0)`.
- **Scripts ignore negative array writes and preserve null strings and long concatenations.** Hashtables preserve null
  through a save and reload. Empty strings stay distinct and concatenation keeps the first 4,096 bytes.
- **Scripts report starting player states, upkeep, resource limits and tournament defaults.** Upkeep queries report
  the tax percentage. In an ordinary match, tournament finish time and rule return zero and the winning player returns
  null.
- **Life and mana setters and paused Hero regeneration follow the original game more closely.** The Blz setters change
  maximums and clamp current values. Lethal life writes run death triggers immediately and leave a corpse. Base life
  regeneration keeps running. Strength and Intelligence regeneration resume independently when the map reapplies those
  attributes.
- **Sleeping creeps refuse orders and melee AI leaves human and empty seats alone.** A scripted Stop leaves them
  asleep, and scripts can wake them before issuing another order. Failed scripted training and item pickups keep their
  result for the map, while mouse and hotkey orders still show and play their errors. A playing computer still starts
  its AI script immediately.
- **Custom maps can speed up, slow down, or reverse the day/night clock.** The current rate carries through save and
  load.

### Looks and sound

- **Hero deaths, level-ups, mine warnings and building upgrades play their cues.** The advisor warns you when a
  Haunted or Entangled Gold Mine runs low or runs out, even offscreen. A Hero level-up plays its sound at the Hero.
- **Upkeep changes ring and show the new tier beneath the clock.** The notice uses the game's localized colors and
  wording, and fades independently of ordinary messages.
- **Trees darken at the map edge while visible point effects keep their color.** The east and north boundaries now
  darken trees at the edge. Ordinary nonfloating doodads follow the ground or lake bed unless the map fixes their
  height.
- **Friendly invisible units are more translucent.** Permanent Invisibility, Ghost, Wind Walk and Invisibility use
half opacity for the unit and its ground shadow.
- **New sounds start immediately even on maps crowded with ambient loops.** Distant loops free their mixer channels,
  and nearby sounds return as the camera moves into range. The client receives the filename before playback, so the
  first call is audible even when it happens in the same frame as creation.
- **Scripts can stop, fade, loop, pitch and seek sounds.** A label’s base pitch survives a save and reload. A script
  can jump ahead in one playing sound without skipping ahead in another copy of the same file.
- **Maps can adjust music, interface and ambient volume independently.** A map can quiet a looping sound as it plays.
  Each player’s group settings survive a save and reload.
- **Background music plays more quietly and fades out in about a second.** New music settings start closer to the
  original music-to-effects balance, and saved slider values continue to control playback. `StopMusic(true)` reaches
  silence sooner and preserves the track for `ResumeMusic`. Maps can quiet their music to match the original game
  while your Music slider keeps its own gain.
- **Scripts can read ability and buff sound labels by rawcode.** `GetAbilitySoundById` returns the map's authored
effect or looping label, including explicit empty values.

### Fixes

- **Full training queues refuse extra orders without charging resources.** A Barracks can train one unit with six more
  waiting. Cancelling a queued unit frees a slot for a new order.
- **Custom map scripts can read trigger mouse coordinates outside mouse events.**
The coordinates return zero and the mouse position returns null, so scripts that
poll these getters can keep running.

## 0.13.0 (2026-12-14)

Set Quick Cast spell by spell, explore widescreen menus and carry more items in custom maps. Everyone in a LAN or online match needs 0.13.0. Earlier saves and replays won’t load. Existing campaign caches still work.

### Highlights

- **Choose Quick Cast for each ability.** On the Hotkeys page, select an ability and choose On to cast at the cursor or Off to keep the targeting click. Default follows the Interface setting. Press Space to cycle through the choices.
- **Custom maps can give a unit up to twelve inventory slots.** Map makers can call `OwwSetUnitInventorySize(unit, 8)` to give a Hero eight slots. Campaign caches keep the extra slots and their items between missions. Melee games keep six.
- **Menus fill widescreen displays.** The main menu and the screens that follow show more scenery on both sides. Buttons keep their size and dialogs stay centred as you resize the window.
- **Shops show the full selection in the order the map specifies.** Poke War’s Tavern fits all twelve choices on one card. You can also inspect the stock of a shop owned by an enemy or an empty player slot, even when you can’t buy there.
- **You and your allies hear about fallen Heroes.** When a Hero dies, the announcement gives their name in the owner’s colour, class and level. The message stays in the log.
- **F12 opens the Message Log and Print Screen takes a screenshot.** Use F12 to look back through messages in single player. In multiplayer it opens Chat.
- **Your own invisible units are easier to see.** A Shade or a Blademaster using Wind Walk now appears at 58% opacity to its owner, up from 35%. The same goes for units under Invisibility.
- **Hero spirits and ethereal units shine through the scene.** A fallen Hero’s spirit, an ethereal Spirit Walker and a Banished unit appear as pale light over the ground. Banshees and Ghosts keep a softer violet glow under their robes.

### LAN, internet and replays

- **Only the host can save when Host Keeps Saves is enabled.** Turn it on under Advanced Options to keep the whole map off guests’ computers. It starts off.
- **Hidden units stay hidden when you join a match.** Starting positions, lightning beams and private minimap pings no longer give away unseen activity.
- **Games stay on the LAN list while their hosts are available.** A slow reply no longer makes a game disappear as you click Join.
- **The fog of war hides enemy movements.** The camera and rally flags stop tracking enemies you lose sight of. Clicks and Alt-click signals only target visible units.
- **In a co-op campaign only the host skips a cinematic.** A guest's Escape no longer ends a scene the host is
  watching; the guest's screen says that only the host can skip it.
- **Hidden battles stay quiet.** Combat, chopping, deaths and spell effects no longer give away hidden units. Map-wide sounds still play for everyone.
- **Hosting large wooded maps takes less work.** The host spends less time checking trees for unit effects and sorting crowded scenes.
- **Observer Delay also covers new Hero names, icons and models.** Observers no longer receive a live copy of the host’s save.
- **Private floating text stays with its intended player.** Other players no longer receive your mine worker counts or personal map messages.

### Interface, options and minimap

- **F11 does nothing in a single-player game.** It opened the Allies dialog although the Allies button is greyed
  there; now the key follows the button, as in Warcraft III 1.29.2.
- **A building's food line uses the game's own label.** A Town Hall's food line takes the label the game's panel
  layout names ("Essen:" in German, not "Essen prod.:"), as in Warcraft III 1.29.2.
- **The info panel's "Invulnerable" is in the game's language.** An invulnerable unit's armor line comes from the
  game's own strings, so a German game reads "Unbesiegbar" as Warcraft III 1.29.2 does.
- **Buildings show no "Status:" line.** A selected Town Hall or shop showed an empty "Status:" label at the bottom of
  its info panel; only units and Heroes have it, as in Warcraft III 1.29.2.
- **Sharp on Windows at 125 to 200% display scaling.** The game, the launcher and the editor now draw at the screen's
  real resolution instead of Windows stretching a smaller picture, so text, icons and the world are crisp on 1440p and
  4K laptops; windows keep their size on screen and the mouse lands where it is drawn.

### Units, combat and sight

- **Computer allies send help when your buildings come under attack.** Idle troops and nearby units returning home can join the defence.
- **Area scrolls and runes reach units touching the edge of the effect.** This includes healing, mana, regeneration, restoration, speed, resurrection and shielding.
- **Dryads wait for your order to damage summons with Abolish Magic.** Autocast still removes buffs.
- **Summons taken by Control Magic expire again.** A timed summon gets its full lifetime from the cast. Other summons last 60 seconds.
- **Devour digests swallowed units again.** Kodo Beasts and devouring creeps drain five life per second while their prey keeps regenerating.
- **Neutral shops wait two seconds before opening.** Sold-out items and mercenaries return just after their restock interval.
- **Taunt accounts for the size of the Mountain Giant and its targets.** It also skips enemies the player cannot see.
- **Wards can’t be placed on impassable terrain.** A refused cast on a rock or cliff costs no mana.
- **Spells that allow neutral targets can hit Neutral Passive units.** This includes Polymorph, Cripple, Curse, Faerie Fire, Cyclone, Ensnare and Web.
- **A unit a map gives Cargo Hold (Orc Burrow) is unarmed.**
  It flees when hit, never strikes on Hold Position and walks to an enemy it is ordered to attack, as in 1.29.2;
  it used to hit back.
- **A map that sets a unit's acquisition range to 0 no longer makes it passive.**
  As in 1.29.2, a range of 50 or less is ignored and the unit keeps attacking enemies in its usual range; such units
  used to stand still while they were hit.
- **Ancestral Spirit takes script orders.** A Spirit Walker ordered by script to cast Ancestral Spirit, with `ancestralspirittarget` at a dead Tauren or `ancestralspirit` alone, now raises the Tauren as in 1.29.2. Without food for the Tauren it refuses, as 1.29.2 does.
- **Anti-magic Shell absorbs fractional damage exactly, as in Warcraft III 1.29.2.**
  Its 300-point shield now counts fractions of a point and ends on the hit that empties it, so a hit that breaks it
  lets through exactly what was left over.
- **Bash's bonus damage is a hit of its own.**
  As in Warcraft III 1.29.2, Bash deals its bonus as separate spell damage just before the attack: armor no longer
  reduces it, heroes take 70% of it, spell-immune units none, and damage-detection maps see two events.
- **A Headhunter turned Berserker regenerates as in 1.29.2.** Troll Regeneration counted once for the Headhunter and
  again for the Berserker, so a Berserker healed 1.85 hit points a second instead of 1.05.
- **Buildings can't be placed on unexplored ground.**
  Placing a building where you have never explored now says "Must explore there first." and orders nothing, as in
  1.29.2. Explored ground under fog still takes the building.
- **A building Peasant's order reads Repair.** While a Peasant raises a building, its current order is "repair" on
  the site, as in Warcraft III, so map scripts that tell builders from idle workers by their order no longer count it
  as idle.
- **Peons board a Burrow from 1.29.2's reach.** A called Peon runs in and boards from about 208 of the Burrow's centre
  on every side, no longer up to 0.4 s early. A Burrow's battlestations or standdown order now fires its own event
  before the Peons' events, as in 1.29.2.
- **Carrion Swarm hits mechanical units.** A Dreadlord's Carrion Swarm now damages Siege Engines, Meat Wagons and
  other mechanical units in its path, as in 1.29.2; before, it passed through them.
- **Cleaving Attack reaches where it does in Warcraft III 1.29.2.**
  A Pit Lord's or creep's cleave now hits units in a circle that reaches past its target, away from the attacker,
  counting each unit's size; it used to hit a smaller circle round the target, beside the attacker included.
- **Cluster Rockets deals its exact damage in every wave.** Each of the four waves now takes 11.25 (18.75, 27.5) from
  every unit it hits, as in 1.29.2, instead of 11, 12, 11, 11.
- **A Gold Mine a map's script creates near unbuildable ground stands where Warcraft III puts it.** The whole of a
  structure's footprint now has to fit on buildable ground, its unbuildable rim included, so scripted mines and
  buildings no longer end up partly over a cliff edge or the map's border.
- **Death and Decay hurts the Lich too.** A Lich standing in his own Death and Decay takes its damage, and heroes
  take 70% of it, as in 1.29.2; before, the Lich was spared and heroes took the full amount.
- **Entangling Roots, Doom and Soul Burn deal their first damage sooner.** Level 1 Entangling Roots now deals
  135 damage over the full cast, up from 120.
- **Earthquake slows your own units too.** Every ground unit in a Far Seer's Earthquake is slowed, his own army and
  the Far Seer himself included, and the slow lingers 2 seconds after the last tremor, as in 1.29.2. Buildings at
  the edge of the area are shaken too. Your own buildings still take no damage.
- **Attack bonuses take armor, as in 1.29.2.**
  Searing Arrows and a Wind Walk backstab are added to the attack before armor reduces it, and Hardened Skin
  reduces a hit before a critical strike multiplies it.
- **Fragmentation Shards waits for its research.**
  A Mortar Team no longer deals the shards' bonus before Fragmentation Shards is researched, as in 1.29.2.
- **Hardened Skin keeps a small remainder, as in 1.29.2.**
  A hit just above Hardened Skin's reduction keeps what is left instead of rising to the minimum: 13 against 12 off
  leaves 1, not 3.
- **Workers carrying gold or lumber back say so.** A harvesting worker's current order is "resume harvesting" on its
  way to the Town Hall and "harvest" again after the deposit, with the order events, as in Warcraft III, so map
  triggers and AI scripts that watch for the return now see it.
- **Hero forms keep the Hero's own life and armor.** Metamorphosis, Chemical Rage and Robo-Goblin add only their own
  bonus, as in 1.29.2: a level 10 Demon Hunter has 1600 life in its demon form, not 1775. Armor a map script set stays
  through the morph, and a Hero whose attack a script removed can attack again in its form.
- **Metamorphosis, Chemical Rage and Robo-Goblin take hold when their morph ends.** As in 1.29.2, Metamorphosis and Chemical Rage fire their spell effect again when they run out, so maps that track Hero forms see the way back.
- **Impale hurts on landing.** Units thrown up by a Crypt Lord's Impale take its damage when they fall back down, and
  stay stunned for the air time plus the stun duration, as in 1.29.2; before, they were hurt as the spikes hit and
  recovered a second early. Saves from earlier versions do not load.
- **Riflemen no longer miss when shooting up a cliff.**
  As in Warcraft III 1.29.2, instant-hit weapons such as the Rifleman's always land on higher ground; arrows and other
  missiles still miss a quarter of their shots uphill.
- **Locusts return to heal after three bites.** Each locust makes a pass, bites once and flies on. The swarm lands fewer bites over a full cast.
- **Casters trained after mana research start with their usual share of mana.** A Witch Doctor made after Adept
  Training starts with about 150 of its 400 mana, as in 1.29.2, instead of 275, so it can no longer place a Healing Ward
  the moment it is trained.
- **A full gold mine pays out at Warcraft III's rate.** Every worker now stays inside the mine for its whole second;
  some used to leave after 0.9 s when the mine was full, so five or more Peons brought in about 10% too much gold.
- **Moon Wells start with Replenish off and serve the farthest unit first when you enable it.** Both life and mana count when the well looks for a target.
- **Paused units lose both Evasion and Hardened Skin.** Attacks against them can no longer miss through Evasion or lose damage to Hardened Skin.
- **Research, upgrades and Town Hall training finish on time.** A Peasant, a research or a Keep upgrade no longer
  finishes a tenth of a second late, so build orders keep Warcraft III's timing.
- **A script's summons are summons.** Units a map makes summoned with `UnitAddType` or `UnitApplyTimedLife` now take Purge, Dispel Magic, Abolish Magic and Devour Magic damage and can be taken by Control Magic, as in 1.29.2. Scripts can order Dispel Magic and Devour Magic at a unit.
- **A unit sale's triggers run before the script's sale order returns, as in 1.29.2.** A map that moves a hired
  Hero in its "unit is sold" trigger (Footman Frenzy's start-location move) and reads it right after the order now
  sees the Hero where the trigger put it.
- **Shadowmeld hides an Archer made at night at once.** Night Elf units that start a night map or are created at
  night are invisible immediately instead of fading in over 1.5 s, and a hidden unit told to stop, hold position or
  Hide stays hidden, as in 1.29.2.
- **Right-clicking a tree with a Footman or a Hero walks it up to the tree, as in Warcraft III.** The click used to do
  nothing for units that cannot cut wood.
- **Stampede starts behind the Beastmaster and tramples spell-immune units.** The lizards charge through the target
  area, so they reach it after about 2.5 seconds and hit about as often as in 1.29.2 instead of twice as often from the
  first moment, and they now trample spell-immune units too.
- **Starfall hits spell-immune units.** A Priestess of the Moon's Starfall now damages Spell Breakers, Destroyers and
  other magic-immune units, as in 1.29.2; before, they stood in it untouched.
- **Taunt gives a real Attack order.** The enemies a Mountain Giant taunts now get an Attack order on it, as in 1.29.2. Scripts see the order event and read the attack as the unit's current order, where they used to read none.
- **Workers go round standing units on the way to their tree, as in Warcraft III 1.29.2.**
  A Wisp or Peasant sent to a tree past idle units now walks round them, as a moving unit does, instead of
  squeezing through the gap between them.
- **Footmen and Tavern Heroes have more room when they step out.** Footmen from a Barracks and Heroes
  from a Tavern now line up south of the building with retail's spacing, instead of 16 units off and packed tighter.
- **Robo-Goblin's way back is a cast.** A map script can order a Robo-Goblin back into the Tinker, as in 1.29.2, and
  the way back costs its 25 mana and takes the same 1.5 seconds as the way out, from the button too.
- **Volcano scatters rocks in rings.** Each wave hurls rocks that land over two and a half seconds,
  each hurting the units near it, and a unit takes one rock a wave, instead of the whole area being struck at once.
- **A Wisp sent to an Entangled Gold Mine walks up to it before going in, as in Warcraft III.** Before, Wisps up to
  about 260 away vanished into the mine the moment they were ordered, so a new Wisp's first gold came almost a second
  early.

### Custom maps and scripts

- **DotA creep waves cause shorter pauses, especially at night.** Large maps spend less time checking auras and Shadow Meld.
- **BattleShips PRO keeps Player 12 on the kill board.** Changes sent to the old vote board no longer affect the next scoreboard.
- **Buildings placed by script on blocked ground stay on the requested cliff level.** A Barracks on high ground no longer slides down the cliff.
- **Scripts can order Devour Magic at a point.** A Destroyer now accepts the order and casts it.
- **Instant spells trigger their order event before their cast events.** This includes Wind Walk, Avatar and War Stomp.
- **A Peon leaving a completed Burrow issues an immediate order before harvesting.** Map triggers now see both events.
- **Scripts can set a unit’s total armor.** The value includes active bonuses. Losing a bonus later reduces the total.
- **Large custom maps run more smoothly.** The game spends less time looking up abilities and active effects each tick.
- **A unit's base damage read by map scripts includes damage upgrades.**
  `BlzGetUnitBaseDamage` of an Archer reads 18 after Marksmanship, as in 1.29.2, instead of the unupgraded 15.
- **Map scripts can call Peons into a Burrow and let them out.**
  A script's Battle Stations and Stand Down orders on an Orc Burrow now work as in 1.29.2: nearby Peons run in, and
  Stand Down lets them out.
- **A new building has its full life when construction-start triggers run.**
  A map's "begins construction" trigger now reads the building's full life, as in 1.29.2, instead of the 10% that
  construction starts from.
- **Map scripts can make creeps cast at enemies.**
  A script's order for a Neutral Hostile creep to Slow, Purge, Curse, Ensnare or Polymorph an enemy unit is now
  taken, as in 1.29.2, even when the enemy stands far beyond the creep's sight.
- **A destroyed group, force or rect stays destroyed.** A trigger still holding a group another trigger destroyed no
  longer adds units to, or reads, the next group the map makes; a destroyed force or removed rect reads as empty, as
  in Warcraft III.
- **A dead unit has no current order for map scripts.**
  A unit killed while it walked, built, patrolled or attacked now reads no order in triggers, as in 1.29.2, also
  inside its death event. A dead Peasant used to read the building it was ordered to build.
- **A script's item drop onto a shop sells the item.** `UnitDropItemTarget` onto a Goblin Merchant now walks the Hero
  in and pawns the item, as 1.29.2 does; it was refused. Every sale walks up to the shop's handoff reach and pays half
  the cost rounded down (87 for a Circlet of Nobility, not 88).
- **Spells reach units of empty player slots.**
  A script's Possession, Storm Bolt or other enemy spell at a unit owned by a slot nobody plays is now taken, as in
  1.29.2, instead of being refused.
- **Triggered damage with a weapon attack type no longer chips Banished units.**
  As in Warcraft III 1.29.2, `UnitDamageTarget` with a hero, chaos or other weapon attack type and a magic or fire
  damage type does nothing to an ethereal enemy; it used to take 1 life.
- **Empty slots no longer count as a player's allies or enemies.** `GetPlayersAllies` and `GetPlayersEnemies` take
  only the players in the game, as 1.29.2 does: a lone BattleShips PRO captain earns 5 gold a second again, not 2.
- **New units cause fewer pauses on big custom maps.** The game reads less model data and spends less time searching for textures when a unit type first appears.
- **A repeating timer reports its full time when it fires.**
  Inside a periodic timer's callback, `TimerGetElapsed` reads the timer's timeout, as in 1.29.2, instead of 0.
- **Shift-queued orders tell map scripts when they start.**
  A Shift-queued move, attack or build now fires its "unit is issued an order" trigger when the unit gets to it, as
  in 1.29.2, not at the click. Until then the unit's current order is still the one it is carrying out.
- **Map scripts can no longer heal a unit past its maximum life.**
  Setting a unit's life above its maximum, as maps do to heal fully, stops at the maximum, as in 1.29.2.
- **Map scripts see Sleep as 1.29.2 shows it.**
  A unit put to sleep reads as sleeping and carries the Sleep Pause buff for its first two seconds, so a map's sleep
  checks work on Dreadlord Sleep as well as on sleeping creeps.
- **Map scripts can read sound lengths to the millisecond and tell when playback ends.** A script can read a sound’s duration even before it sets one.
- **Map scripts see a stun as 1.29.2 shows it.**
  A stunned unit carries the BPSE buff, removing that buff frees it, and asking whether it is of the stunned type
  answers no, as in 1.29.2, so a map's stun checks and stun breaks work.
- **Scripted research stops at the upgrade's last level.**
  A map that sets an upgrade above its maximum level gets the maximum, as in 1.29.2, instead of extra levels that
  gave units more life, mana or damage than the upgrade allows.
- **Floating texts with a lifespan free their place when they fade.** Damage, bounty and gold texts that a map lets
  expire (not permanent, with a lifespan) no longer pile up until the 100th stops its trigger with an error.
- **Long floating texts from map scripts show in full, as in Warcraft III 1.29.2.** Troll And Elves' description of
  the chosen map stopped mid-sentence at "The bases are on the"; a text tag now keeps up to 1023 bytes. Saves from
  earlier versions no longer load.
- **Unarmed buildings report no acquire range.**
  A Scout Tower, Farm or other building without an attack reads an acquire range of 0 for map scripts, as in 1.29.2,
  instead of 800 or 450.
- **Map scripts can load a Goblin Zeppelin and unload its passengers at a point.** The Zeppelin stops within
  Drop range and lets the passengers out at the chosen point. A map can also order individual passengers out.

### Looks and sound

- **Wisp portraits show drifting cyan particles again.** Other portraits with particle effects animate them too.
- **Invisible units cast lighter shadows for their owner.** The shadow fades along with the unit.
- **Force walls show separate streaks of light.** Each streak fades from white at the base to blue at the top.
- **Trees beyond the playable area appear in silhouette.** Trees right at the boundary keep their colour.
- **Icons, the minimap and menu art stay smooth in small windows.** Pictures drawn below their size, such as command
  and inventory icons, minimap icons, button art and the launcher's emblem, no longer look jagged or shimmer at
  1280x720 and below.

### Map editor

- **The Agent panel can ask before an AI request's edits stay.** With Ask first checked, each AI request that edits the
  map waits, its changes outlined in place, until you press Accept or Reject on its card, and the AI is told which.
- **What you edit while an AI request runs stays yours.** A click or key of yours during an AI request's pause is
  your own undo step, between the request's steps, and Undo or the Agent panel's Revert no longer takes it back with
  the AI's edits.
- **The Outliner can list what the last AI request touched.** Its new AI pill shows only the units, doodads, regions and
  cameras the newest AI request placed, moved or changed, named over the list, so its work is one click to select.
- **The map editor takes `quit`.** A script or the AI bridge can end the editor with `quit`, as in the game; changes
  not saved are dropped and logged. Closing the window still asks to save.
- **The editor's text is sharp on every screen.** Its font is drawn texel for screen pixel at any UI scale, on a
  Retina Mac too, where it was enlarged and soft, and it is redrawn for a monitor of another density when the window
  moves there. The minimap no longer shimmers at 100%.
- **Tooltips no longer show through a window lying over them.** Resting the pointer on the Import Manager or Sound
  Editor no longer pops up the tooltip of a Trigger Editor toolbar button under it.

### Launcher and website

- **The Map Editor has its own tour on the website.** See the full desktop workspace, from painting trees to testing a map.
  The homepage gallery now shows campaign co-op, live observers, custom hotkeys and more.
- **The launcher's busy spinner is smooth and sharp at every screen size.** It is drawn at its own size in screen
  pixels and turns without shimmering, from a small 720p window to a 4K screen.

### Fixes

- **Missing labels in custom interfaces display safely.** The game leaves the label blank when a text frame arrives without one.
- **A map started directly or from Test Map with a fixed seed plays the same game every time.** Damage rolls, misses
  and attack reaction delays now follow the map's seed as its scripts already did, so fights no longer turn out
  differently from one run to the next.
- **Creating a trigger or comment from the right-click menu no longer risks an editor crash.** Find References also stays available when it should.

## 0.12.0 (2026-12-14)

Host a campaign mission for a friend from the campaign screen and play on together into the next one, find any map
on disk from a scrap of its name, browse Online Maps with each map's preview and description, let observers watch a
minute or more behind the game, and cancel training from the command card. Text is sharp at every resolution,
torches and lightning bolts light the ground and the units around them, and the map editor copies terrain, pastes it mirrored or turned, paints doodads,
checks a melee map and previews what you import. Units swing, gather, follow and meet in a front line at 1.29.2's
pace, the computer builds and uses its items when 1.29.2's does, creeps drop their items again, many spells keep
1.29.2's rhythm, and maps load in about half the time. Every player in a LAN or online game needs 0.12.0, and saves
and replays from earlier versions do not load.

### Highlights

- **Host a campaign mission for a friend from the campaign screen, and play on together into the next one.** A new
  pop-up above Back on the mission list switches between Single Player and Local Area Network; on Local Area Network
  a mission opens a LAN lobby that plays as your campaign, with your difficulty, and a win advances your campaign.
  The friend sharing your player follows you through the loading screen into the next mission, keeps their own
  camera, selection and unit replies, chats under their own name, and can rejoin the mission after a dropped
  connection while you play on ([docs/games/warcraft-3/coop-campaign.md](docs/games/warcraft-3/coop-campaign.md)).
- **Find any map on disk from a scrap of its name.** The LAN Create Game and Custom Game map lists have a search box:
  a word of the name, the author, a folder or the description finds the map in every folder, typos included
  ("tmple" finds Lost Temple), with the folder shown beside each result. On the LAN screen, Sort and Players popups
  order and filter the list. Lists of hundreds of maps open fast, and collections of up to 8192 maps in deep folder
  trees are listed ([finding a map](docs/map-browser.md#finding-a-map-on-disk)).
- **Online Maps shows each map's preview picture and description.** The picture of a map not yet downloaded appears
  on systems without FFmpeg too, the box says *Loading preview...* or *No preview* instead of staying empty, and a
  long description wraps and scrolls in its panel. Downloads go to `Maps\epicwar\<category>\<map>\`, so hundreds of
  them stay browsable.
- **Observers can watch a minute or more behind the game, and join a running Internet game.** Advanced Options' new
  Observer Delay, under Join In Progress, shows people who join a running LAN game to watch it 1, 2 or 5 minutes
  late, chat included, so they cannot tell a player what the others are doing. A Join In Progress game stays in the
  Internet list as "(in progress - observe)" after it starts. The Tournament Stats board names each player's upkeep,
  and S, H, P, A, T and C open its pages ([observers](docs/games/warcraft-3/observers.md#tournament-and-cinema)).
- **A training or researching building shows its Cancel button.** As in Warcraft III, the bottom right of the
  command card holds Cancel while a building trains or researches, and pressing it takes back the last queued item.
  A map script's Cancel order now also cancels the last unit or research in the queue, or the building's upgrade,
  and refunds it.
- **Torches, braziers and lightning bolts light the ground and everything around them.** Doodads with a light now
  light the terrain, units and doodads near them as in 1.29.2, and their light fades with distance as 1.29.2's does,
  so Sheep Tag's pen glows orange at night and its crates catch the light instead of lying grey.
- **Text is sharp and easier to read at every resolution.** Glyphs are rasterized at the screen's own size and
  drawn pixel for pixel instead of being scaled from a fixed size, small text keeps the weight of its strokes,
  and Chinese, Japanese and Korean characters keep their spacing, so `，` and `。` no longer shrink to dots.
- **The map editor copies terrain, and pastes it mirrored or turned.** Under the Terrain palette a selection
  rectangle takes the ground with its doodads and units, and Paste puts it down on the grid as one undo step. The
  Edit menu's Mirror Paste Horizontally and Vertically and Rotate Paste 90 CW and CCW put a paste down mirrored or
  turned about its main object, facings included, so one melee base can become the others
  ([docs/editor/clipboard.md](docs/editor/clipboard.md)).
- **The map editor checks a melee map and the files it uses.** Advanced > Map Check lists in the Console the players
  without a start location, starts a town hall cannot be built on, unequal gold mine distances, starts that cannot
  reach each other and gold mines without a mirrored counterpart ([docs/editor/map-check.md](docs/editor/map-check.md)).
  Advanced > Check Map Assets lists every model and icon path that leads nowhere, which the Object Editor shows red
  with "(not found)" ([docs/editor/asset-check.md](docs/editor/asset-check.md)), and a toast says when an edit turns
  a melee map into a custom one, with Undo ([docs/editor/melee-toast.md](docs/editor/melee-toast.md)).
- **The map editor paints doodads.** The Doodad palette's Paint Mode strews the chosen doodad while the left button
  is held, with Brush Size and Density, on ground that takes it and spaced apart; a stroke is one edit
  ([docs/editor/doodad-paint.md](docs/editor/doodad-paint.md)).
- **The Import Manager previews files, imports whole folders and says where each file is used.** An image shows as a
  thumbnail with its size, a sound has Play and Stop, and a model turns in its Stand animation, there and in the
  Object Editor's model picker ([docs/editor/import-preview.md](docs/editor/import-preview.md)). Import Files and a
  folder dropped onto the editor bring in every file with its subfolder's path as one undoable step, Export All
  Files writes every import out, and Replace File gives a file new contents
  ([docs/editor/import-manager.md](docs/editor/import-manager.md)). The Used count takes the object data and the map
  script into account, and Edit > Find Uses lists each use ([docs/editor/import-uses.md](docs/editor/import-uses.md)).

### LAN, internet and replays

- **Watching a replay through a computer player no longer leaves black boxes.** The strips above and below the view
  where the console would be now show the map, as the rest of the window does.
- **Hosting a game costs the host less time each tick.** The replay's two views of each player reuse what the
  player's own snapshot already worked out, and deciding what each player sees no longer checks for Faerie Fire on
  units already in plain sight or re-sorts a list that is already in order; the replay file is the same.

### Interface, options and minimap

- **The day/night clock shows the sun at noon and the moon at midnight.** The dial in the top bar was split into half
  sun and half night sky at both hours; it now shows one picture, as in Warcraft III 1.29.2.
- **Creep camps' minimap discs draw over gold mines and neutral buildings.** A mine or shop guarded by a camp now
  takes the camp's pulsing colour on the minimap, as in 1.29.2, so guarded mines can be told apart from free ones.
- **A multiboard draws over the top bar's day clock.** Its title row used to hide behind the clock's dial; it now
  covers the dial's lower half as in Warcraft III, while tooltips still draw over the board.
- **A dialog's dim and a fade darken the world beside the console on wide windows.** At 16:9 the corners beside the
  console and the upper bar stayed bright while the rest of the world dimmed under a script dialog or a fade.
- **Two more refused spell targets explain themselves.** Clicking a non-Hero with a hero-only spell now says "Must
  target a Hero.", and a non-Hero spell on a creep with Resistant Skin says "This unit has Resistant Skin.", as in
  1.29.2.
- **A timer dialog's long title ends in "..." before its time.** Titles such as Footmen Frenzy's "Next Payload
  Spawning:" no longer run into the countdown; they are cut short with dots, as 1.29.2 draws them.
- **A script's leaderboard label and value colours apply to the rows the board has, as in 1.29.2.** Gem TD's
  "Current Gems" rows are white again instead of in player colours, and the board's title keeps its gold.
- **Digits and floating text sit where 1.29.2 puts them.** A kerned pair moves by whole pixels, so hit points such as
  111111 in the portrait and multiboard titles are as wide as retail's at every resolution, and a text tag's letter
  steps scale from the 0.05 tag's, so sizes such as 20 and 30 no longer sit a pixel off per pair.
- **Key letters on the Hotkeys page are readable on every icon.** Each letter now sits on a small dark square, so it
  no longer disappears on bright or yellow art such as Flame Strike or Repair.
- **The Allies dialog's race icons show at full brightness.** They were drawn under the dialog's dark backdrop and
  looked greyed out, like a disabled control.

### Computer players and creeps

- **The computer builds at Warcraft III 1.29.2's pace and where 1.29.2's do.** Each of its buildings trains one unit
  at a time and its build order waits for each unit to start, so its Farms, Barracks and Blacksmith go up when
  1.29.2's do instead of several times as early. Its buildings go round the point between its Town Hall and its Gold
  Mine, clear of both and of its workers' path, its expansion hall goes to the site nearest the mine, and its gold,
  wood and build orders take its newest free worker first. Auto Repair no longer helps build, so its buildings take
  their full build time; your own Repair order still speeds construction up.
- **Computer attack waves walk home when they win and fall back when they are outnumbered, as in Warcraft III.** A
  wave that has beaten the enemy at its goal walks home instead of standing around, and one the enemy outweighs turns
  home at the first blow, or mid-fight once losses tip the odds, instead of walking off toward the map's corner.
- **Computer Heroes use potions, scrolls and Healing Wards when 1.29.2's do.** A computer's Hero, and any unit of its
  that carries items, drinks a healing potion or a Potion of Restoration or reads a Scroll of Healing as an enemy's
  blow lands, never while it is only attacking. Its Healing Wards go down only on the game clock's 3-second marks,
  never while it runs or while another of its wards still heals it, and a Paladin out of mana reads a Scroll of
  Restoration or drinks a mana potion to cast Holy Light on a friend under attack.
- **Computer Heroes keep their mana for friends under attack.** A computer Paladin heals a wounded friend nobody is
  hitting only at full mana, and a Death Knight keeps Death Coil for such a friend even at full mana, as in 1.29.2;
  creeps still heal at any mana.
- **Computer units step back from a fight as 1.29.2's do.** A wounded unit steps back from the enemy that hits it once
  its life is under 150, and also at 200 to 209, 300 to 309 and so on up to 600 to 609, whatever its maximum life,
  and stays in the fight; its Heroes fall back from a third of their life.
- **A computer's new unit fights back when attacked on its way to town.** It turns on the attacker as in 1.29.2, and
  once the attacker is dead or gone it goes home again; before, it took the hits and walked on.
- **A computer player no longer makes the game hitch once a second.** Its script searched every unit and doodad on
  the map again for every gold mine; it now searches once per question, so a melee game against a computer stays
  smooth on large maps and with several computers.
- **Creeps a script makes at night sleep and wake as in 1.29.2.** A Neutral Hostile unit created at night is asleep
  the moment it appears unless an enemy is within its acquisition range, in which case it stays awake and attacks.
  Setting the clock to day wakes the camps at once, and the script reads the new hour back straight away.
- **Creeps no longer put a lone attacker to sleep the moment they spot it, as in Warcraft III 1.29.2.** A Harpy
  Storm-hag and other creeps with Sleep now cast it as an enemy's blow lands on them, or on an enemy their camp mates
  are already fighting.
- **Creep casters cast Slow and Curse on time.** A Kobold Geomancer or Satyr Shadowdancer in a fight now casts 3 s
  after it was made, as in Warcraft III, even mid-swing; it used to wait up to 0.7 s longer.
- **A creep a script makes later goes for an enemy building it can reach.** A Neutral Hostile unit created after the
  map started walks at the nearest enemy structure within 1470 and attacks it, as in Warcraft III 1.29.2. The map's
  own camp creeps still leave bases alone.

### Units, combat and sight

- **Big melee fights meet in a front line, as in Warcraft III.** A soldier blocked by the unit ahead waits a moment
  and takes one way round, a group's units queue behind the groupmate ahead and march out row by row, a unit chasing
  an enemy it picked takes a clearly nearer one on its way, and one that cannot get through waits for a gap, walks
  round the end of the line or picks an enemy it can reach. A script's group attack-move spreads out in formation
  too. In a 24 against 24 Footman fight the back-and-forth steps fell to 20 (1.29.2: 17), 31 Footmen get to swing
  instead of 22 (1.29.2: 33), and two melee armies meet on a front 830 long instead of 600 (1.29.2: 1100). See
  `docs/games/warcraft-3/crowd-melee.md`.
- **Big crowds start moving at once and no longer slow the game down.** A hundred units ordered round a wall 2560
  wide are all off within a quarter of a second instead of 5 seconds, and a spawn map with 2,000 units spends a
  fraction of the time finding ways round the units standing in its path.
- **Units swing as often and as soon as in Warcraft III 1.29.2.** Attack cooldowns no longer round up to a tenth of a
  second (a Footman swung every 1.40 s instead of 1.35, and Heroes lost up to 4 % of their damage). An attack or
  right-click on a unit waits a random moment of up to a quarter second, a unit already in range then swings at once,
  and one that has to turn strikes once it faces its target within about 11 degrees. A swing stopped before it
  lands, or an attack order given during the cooldown, strikes again without waiting extra, a unit a script orders
  to attack turns from the moment of the order, and after a kill a unit stands out its backswing before moving on.
- **Ranged units fire from in front and play their whole attack animation.** A missile starts where the unit's weapon
  data puts it, ahead of the unit, so the Firelord's, the Archer's and other ranged units' shots land as soon as they
  do in 1.29.2, and missile throwers finish their attack animation until the next shot or a new order cuts it.
- **Units attack buildings from as close as in Warcraft III 1.29.2.** Melee units measured their reach to a building's
  pathing footprint; it is now measured to the building's collision size, as retail does, so a Tauren swings at a
  Barracks' corner and a Footman at its side from retail's distance, and ranged units fire from where retail's do.
- **Workers gather at Warcraft III 1.29.2's pace.** Peasants, Peons and Ghouls chop once per their Harvest ability's
  duration instead of waiting that long after each swing, so a lumber trip takes about 14 s instead of 23 and early
  Human and Undead lumber income is no longer cut nearly in half. After their first trip, gold workers walk at the
  pace that makes every trip last 5 s, up to 1.2 times their speed, so a mine close to the hall no longer pays about a
  quarter more, and a new Acolyte's or Wisp's first gold comes 4 to 5 s after it starts, not 1 to 2 s early.
- **A Peon goes back to mining when its building is finished.** As in Warcraft III 1.29.2, a Peon that comes out of
  a finished Burrow, War Mill or other Orc building walks to the nearest Gold Mine and harvests, instead of standing
  idle beside it.
- **Units take their full training time, as in Warcraft III 1.29.2.** A unit in training no longer regenerates life,
  which made it appear early: a Paladin took 49 seconds instead of 55, and every other unit a little less than its
  build time.
- **Buildings are paid for when you order them.** The gold and lumber leave the purse at the order, as in Warcraft
  III, not when the worker reaches the site; stopping the worker, ordering it elsewhere or losing it before the site
  starts gives all of it back.
- **Damage keeps its fractions, as in 1.29.2.** Armor-reduced hits and reduced spell damage no longer drop the part
  after the point (a Footman's 12 against 2 armor lands 10.7, Thunder Clap on a Hero 45.5), so units die on the hit
  that adds up to their life, and `GetEventDamage` answers the fraction too.
- **Negative armor counts in whole points and stops at -20.** Units under armor-reducing spells take what they take
  in Warcraft III 1.29.2: -2.5 armor counts as -2, and armor below -20 adds no more damage; the armor tooltip shows
  the same.
- **Speed buffs and slows add up instead of multiplying, and slows stop at 150 on every map.** A Footman under
  Bloodlust and Slow walks at 175, not 150, Bloodlust with Endurance Aura gives 364, not 371, and on Reign of Chaos
  maps such as Lost Temple a Footman under Slow and Cripple walks at 150 instead of crawling at 25.
- **Fountains heal the way Warcraft III 1.29.2 does.** A Fountain of Health or of Mana, a Healing Ward or any other
  non-hero regeneration aura heals in 4-second pulses on a half-second check, a fountain restores 2% per second
  instead of 1%, the pulses run on after the unit leaves, and two fountains add up.
- **Area spells reach units at their edge.** Thunder Clap, War Stomp, Blizzard, Rain of Fire, Flame Strike, Frost
  Nova, Death and Decay, Healing Spray and Volcano now hit a unit whose body overlaps the area, as in 1.29.2, instead
  of only units whose centre is inside it.
- **Volcano hurts Heroes less, as in 1.29.2.** Its rocks deal spell damage, so a Hero takes 70 of a 100 hit instead
  of the full 100.
- **Lightning Shield hits whom it hits in Warcraft III, and its damage comes from the shielded unit.** It reaches
  units whose body touches its area, leaves sleeping creeps alone, deals its damage every half second, and damage
  triggers and kill credit name the unit wearing it; a map's own Lightning Shield values now apply.
- **Arrow spells ordered at a unit behave as in 1.29.2.** Searing, Black, Frost and Incinerate arrows are shot from
  their own range (700 for a level 2 Searing or Black Arrow, not the hero's 600), turn first when the hero is more
  than about 11 degrees off, end their order once shot, and are refused at a unit hidden in the fog, while a plain
  attack on it is still taken.
- **Priests heal as Warcraft III 1.29.2's do.** With Heal on autocast a Priest walks to a wounded friend as far off as
  it notices units, heals friends before itself, and goes on with an attack-move after a Heal; an ordered Heal
  repeats on its target every cooldown until it is at full life. Heal, Slow, Curse and the other autocasts come on a
  3-second scan from the unit's creation, and an order restarts it.
- **Frost Armor, Inner Fire, Spell Steal and Phase Shift go off by autocast as in 1.29.2.** A Lich's or Furbolg
  Shaman's Frost Armor goes on a friend, or the caster, as an enemy's swing lands or its shot leaves, a Priest's
  Inner Fire goes to the fighting friend it faces first and to itself last, Spell Breakers take an enemy's renewed
  buff again each cooldown, and a Faerie Dragon shifts out on a hit for 20 mana; before, it never shifted. A
  script's autocast on or off order now stops a unit that was walking or attacking, as Defend does.
- **Your Necromancers start with Raise Dead autocast off.** As in 1.29.2, a Necromancer raises skeletons by itself
  only once you switch Raise Dead on; before, it raised from the start and refused a script's `raisedeadon`.
- **Bear Form, Stone Form, Burrow and Storm Crow Form take their time and cost, as in 1.29.2.** A Druid of the Claw
  and a Crypt Fiend keep their old form for 1.45 s, a Gargoyle lands for 1.0 s before it turns to stone and leaves it
  at once, and a Druid of the Talon lands for 1.6 s before it turns back; Storm Crow Form costs 50 mana each way and
  needs its training. A Gargoyle in Stone Form heals 8 life a second on any ground, its 30 s cooldown starts when it
  leaves stone form, and morphed casters add their training's mana regeneration once.
- **Morphs start on the click and hold their order.** Metamorphosis, Robo-Goblin, Chemical Rage and Bear Form start
  without waiting for the cast point and keep their order until the change ends; a move, attack-move or patrol given
  meanwhile starts when it ends, and "unbearform" and "unstoneform" turn the unit back.
- **A burrowed Crypt Fiend is invisible to its enemies, as in Warcraft III 1.29.2.** Enemies need detection to see or
  attack it once it finishes burrowing, and a Fiend placed burrowed starts hidden.
- **True Sight reaches as far as in 1.29.2.** A Shade, Sentry Ward or Magic Sentry now reveals an invisible unit up
  to its range plus the target's size, so a Shade spots an invisible Footman 925 away instead of stopping at 900.
- **Spells keep 1.29.2's rhythm.** Bladestorm cuts in five times a second from 0.2 s after the cast, Rejuvenation
  heals in one-second steps from a second after the cast, Healing Spray's first wave comes a moment after the cast
  and the Alchemist channels past the last one, Cluster Rockets keep the Tinker casting while they fall, Impale holds
  the Crypt Lord only while its spikes travel, and Hex and Polymorph strike the moment they are cast. Stopping the
  Tinker or the Crypt Lord calls off the rest.
- **Rain of Fire burns as in 1.29.2.** Its meteors now fall before they hit, and a unit carries one burn that every
  wave renews instead of a burn per wave, so it deals 190 at level 1 instead of 240. The burn shows its buffs.
- **Cluster Rockets stuns for 1 second, not 1.8.** A volley stuns each unit once from its first rocket, as in 1.29.2,
  instead of restarting the stun with every rocket.
- **An aura's bonus stays a few seconds after its source loses it.** When a hero drops an aura item or loses an aura
  ability, nearby units keep the bonus for about three seconds, as in Warcraft III 1.29.2, instead of losing it at
  once.
- **Life Drain drains for its whole duration.** It no longer breaks after the first pulse, and the Dark Ranger keeps
  draining after she is fully healed, for all 8 seconds, as in 1.29.2.
- **Mirror Image lands as in 1.29.2.** The cast ends at once and the Blademaster disappears; the images and the hero
  land half a second later on a circle beside him, each when its missile arrives, and you see each missile fly out.
- **Wind Walk stays hidden when allies are attacked, and its cooldown starts at the cast.** A wind-walking
  Blademaster no longer rushes to help nearby units under attack, and can Wind Walk again 5 seconds after casting
  it, as in 1.29.2.
- **Units stand still after an instant spell or a toggle, as in Warcraft III.** After Immolation, Mana Shield, Divine
  Shield, Wind Walk, Berserk or Defend, a unit waits for your next order instead of going back to attacking nearby
  enemies. Turning on Immolation or Mana Shield is a spell cast again: it fires the spell events, and Mana Shield
  costs its mana and starts its cooldown.
- **Defend deflects arrows as often as in Warcraft III.** A Footman with Defend now blocks about half the arrows aimed
  at it and sends some back, taking a fifth of a plain hit instead of half; a deflected arrow still counts as a hit
  for map triggers.
- **A slept unit stays asleep.** When the Dreadlord's Sleep lands, units attacking its victim stop, and none of them
  attacks it on their own afterwards; only an order to attack wakes it, as in 1.29.2.
- **Force of Nature works with fewer trees.** The Keeper of the Grove can cast it on an area with fewer trees than
  Treants, and gets one Treant per tree, as in 1.29.2; it used to be refused.
- **Following units keep 1.29.2's distance and trail.** A unit told to follow a nearby one walks in to half the gap
  between them, one sent from farther off stops about 360 away instead of 300, a follower looks again every half
  second and walks to where its unit stood, and one that cannot reach its unit walks as close as it can.
- **Units walk round standing units and obstacles as in 1.29.2.** A unit that bumps into a standing unit steps round
  it instead of waiting there for seconds, one routed round a tree or a building heads straight for the corner it
  passes, one ordered to a spot it cannot stand on walks round to the nearest side however far, and an attack-move
  ends on its point instead of a step short. Units a script places with `SetUnitX`/`SetUnitY` stay where it put them.
- **Units without a weapon take Attack and right-click orders, and units that cannot fight back run.** An unarmed unit
  walks to an enemy it is told to attack and follows one it is right-clicked on, and a wisp, a disarmed dummy or a
  Footman hit by a flyer it cannot reach runs 300 straight away instead of standing in the hits.
- **Standing units notice an enemy as far off as in Warcraft III.** A player's idle unit now measures its acquisition
  range from the edges of the two bodies, as creeps already did, instead of letting an enemy come about 45 closer.
- **A hero turns to the point or unit an item aims at before using it.** A Flare Gun fired to the side now comes after
  the hero's turn, as in Warcraft III 1.29.2, not at once.
- **Buildings, rocks and trees stand on the grid spot 1.29.2 picks.** In the half of a map below or left of its
  origin a building often went up one grid step away from where 1.29.2 puts it, and the build cursor shows that same
  spot now; a destructable a trigger creates or a map places off the grid moves onto the 64-unit grid.
- **Town Halls keep Warcraft III 1.29.2's distance from a gold mine and from unbuildable ground.** A Town Hall, Great
  Hall or other building that takes gold back now needs 768 from a Gold Mine's centre, not 512, and its whole
  footprint, outer ring included, has to stand on buildable ground, for you too: the build cursor turns red as it
  does in 1.29.2, and the computer's expansion search follows the same rules.
- **A paused unit keeps a building off its spot, as in 1.29.2.** A build order over a paused unit of your own is
  refused instead of shoving it aside, and a computer whose chosen spot is held that way waits for it.
- **Trees, rocks and gates block sight by terrain tile, as in Warcraft III.** A tree darkens everything behind its
  whole tile, so groves such as Lost Temple's hide what 1.29.2 hides, and a rock, column or gate shades the one tile
  it stands in instead of a shadow cut from its footprint.
- **Far Sight, the Flare Gun and map-made circles of sight reveal the ground 1.29.2 reveals.** They light whole
  terrain tiles in 1.29.2's shape, a script's radius rounded down to tiles, instead of a round patch a tile wider.

### Custom maps and scripts

- **Maps load in about half the time, and the game starts faster.** Unit, ability and sound tables are read about ten
  times faster, Warcraft III's compressed audio unpacks twice as fast, and a map's sounds load side by side.
- **DotA and other large maps stall less.** Filling a large array no longer walks every element written before
  (DotA 6.83c's terrain scan took up to a quarter of a second a tick), placing and removing buildings rebuilds the
  pathing tables once instead of for each one, and the aura scan skips objects that cannot carry an aura.
- **Map triggers fire in the frame and the order 1.29.2 fires them.** "Acquires a target", attack, damage, death,
  spell-end and summon triggers no longer run a tenth of a second late, a queued unit or research fires its start
  event when it starts, removing a channelling hero runs its "stops casting" triggers before `RemoveUnit` returns, and
  when an event reaches several triggers each runs its conditions and then its actions before the next is checked.
- **Map triggers see the orders and spells 1.29.2 shows them.** An autocast issues its spell's order first, a
  computer's refused build orders fire "issues an order targeting a point", arrows ordered at a unit fire their spell
  events through the attack, Resurrection, Phoenix and Animate Dead fire unit-summoned events where Locust Swarm and
  the Pocket Factory no longer do, using an item issues its slot's order (`useslot1` to `useslot6`), a computer attack
  wave reports `AImove`, and ordering a unit to attack what it already attacks fires nothing again. Event unit
  getters are empty outside their own events.
- **Scripts read a unit's current order as 1.29.2 reports it.** A channel reports its order until it ends, Avatar,
  Wind Walk and Bladestorm leave none, a patrolling unit reads 851991, a paused unit 851973, units on Hold Position or
  just stopped read none, and a unit walking or patrolling keeps its order through a saved game.
- **Scripts can give the orders 1.29.2 takes.** The Dreadlord's Inferno answers "dreadlordinferno" and refuses
  "inferno", Summon Lava Spawn answers "lavamonster", a Wisp takes a harvest order on a tree, a patrol at a unit
  follows it, and a smart order at a point, or 851991 issued by id, answers false as in 1.29.2.
- **Map scripts read and set units' numbers as in 1.29.2.** The Blz ability natives count levels from 1,
  `BlzGetUnitArmor` counts armor buffs, `BlzSetUnitAbilityManaCost` changes one unit's cost, and `GetUnitMoveSpeed`
  includes slows, auras and items. Maps made for 1.29 read `BlzIsUnitInvulnerable` inverted and count weapon indexes
  from 1, as that patch did; maps saved by the Reforged editor keep the corrected answers.
- **Spells and items a script uses get 1.29.2's targets and answers.** Unit-target spells at units hidden in fog are
  refused, spells without a target name their caster, spells cast at a unit report where it stood, a tome keeps its
  charge when a Hero uses it up, and `UnitUseItemPoint` and `UnitUseItem` answer as 1.29.2 does.
- **Damage from map scripts meets Anti-magic Shell, Defend and Hardened Skin.** A trigger's spell damage is soaked up
  by Anti-magic Shell, and its attacks are halved by Defend and blunted by Hardened Skin, as in Warcraft III 1.29.2;
  they used to go straight through.
- **Ability levels a map adds take the game's own values.** A stock ability raised past its levels by a map now reads
  each added level from the game data as 1.29.2 does: Footman Frenzy's Firelord summons Lava Spawn on a 35 s
  cooldown from level 4, not 32 s.
- **Creating a unit of an unknown type gives no unit.** A map script that asks for a misspelled unit type gets nothing
  back as in 1.29.2, instead of an invisible unit with no life that never died and kept counting in unit groups.
- **Map scripts see Hero aura buffs.** A unit inside Devotion, Unholy, Endurance or another Hero aura now has the
  aura's buff for triggers, as in 1.29.2, so "is this unit under the aura" checks work. A new unit no longer briefly
  shows the aura buff of a unit that died before it.
- **Invisible units no longer count as hidden for map scripts.** A unit under Invisibility or in Wind Walk is not
  hidden to triggers, as in 1.29.2, so scripts that skip hidden units treat it as the ordinary unit it is.
- **Removing a unit's Attack ability disarms it, as in Warcraft III.** Maps that take `Aatk` from dummies, wisps or
  builders no longer have those units fight.
- **Maps read the gold left in a Haunted or Entangled Gold Mine.** `GetResourceAmount` on an Undead or Night Elf mine
  now returns the gold in the mine, as in Warcraft III 1.29.2, instead of 0.
- **Save codes a map writes hold only your own code.** Maps that write each player's code under `GetLocalPlayer()`,
  with `Preload` or otherwise, keep the host's line in the host's file instead of clearing it or writing one line for
  every player slot.
- **Multiboards take their script's title colour and cut long words at the edge.** `MultiboardSetTitleTextColor` now
  colours the title, and a word a little too wide for its column shows the letter across the edge in part, as
  Warcraft III does, so Tree Tag's Status column reads "Inactive" again.
- **SetUnitFacingTimed turns the unit over the duration.** Map scripts that turn a unit slowly now see it turn
  instead of snapping, and stop just short of the angle as in Warcraft III.

### Looks and sound

- **The ground outside a map's playable area is darkened as in Warcraft III.** The unplayable margin at the map's
  edges no longer looks like ground you can walk on, and cinematics show it lit again, as the original does.
- **Fires, lightning bolts, birds and fish vanish in the fog of war, and braziers stand still there.** Doodads that
  Warcraft III shows only in sight, such as Tree Tag's burning obelisks and Sheep Tag's lightning bolts, no longer
  draw on fogged or never-explored ground, and braziers stand unlit in fog and burn only where you can see.
- **Doodads animate every rendered frame.** Short looping doodad animations, such as Tree Tag's lightning bolts at
  the centre obelisks, no longer skip or run backwards between the game's 10 updates a second.
- **Units turn round smoothly instead of snapping.** A unit's model swings round to a new heading at the speed its
  type's `orientInterp` gives, and `GetUnitFacing` reports that turning facing, as in 1.29.2.

### Map editor

- **Symmetry turns about a centre you pick, copies regions and cameras, and keeps buildings facing as placed.** Pick
  Symmetry Centre takes any vertex with the eyedropper and draws the axes on the map, what a copy would put past the
  map's edge is left out, regions and cameras are copied with names of their own, and buildings, items and start
  locations keep World Editor's one angle while units face the mirrored way
  ([docs/editor/symmetry.md](docs/editor/symmetry.md)).
- **The editor edits what a creep drops.** Unit Properties > Items Dropped adds and removes item sets and items of a
  unit's own table, random items by level and class included, and Edit Map Item Tables opens the map's item tables
  over the dialog ([docs/editor/creep-drops.md](docs/editor/creep-drops.md)).
- **Creep levels show in the Unit palette.** Neutral Hostile and Naga creeps carry their level on their icon, and a
  level menu lists only the creeps of one level, for building camps of a set strength
  ([docs/editor/creep-levels.md](docs/editor/creep-levels.md)).
- **Test Map seats every slot as you set it, and Preferences has World Editor's Test Map page.** The pop-over beside
  Test Map sets each slot's Team, Color, Handicap and AI Difficulty
  ([docs/editor/test-map-options.md](docs/editor/test-map-options.md)), and File > Preferences... picks the test game's difficulty, your player name, a fixed or free random seed and the
  test copy's name ([docs/editor/preferences.md](docs/editor/preferences.md)).
- **The number keys set the terrain brush's size.** `1` to `8` pick the chosen brush shape's first to eighth size, as
  World Editor's Set Brush Size commands do ([docs/editor/symmetry.md](docs/editor/symmetry.md#brush-size)).
- **The pathing view covers the whole map.** View > Pathing tints every cell of the map, not only those near the
  camera, and a legend names each colour in World Editor's words
  ([docs/editor/pathing-view.md](docs/editor/pathing-view.md)).
- **The Object Editor picks sound labels, model lists and icons by category.** A sound field opens a list of the
  game's sound labels with Play and Stop, a model list such as Special Art adds or removes a model with a click, and
  the icon picker narrows the game's icons to units, items, abilities, buffs, upgrades or the others
  ([docs/editor/asset-picker.md](docs/editor/asset-picker.md)).
- **Disabled icons for imported buttons.** After importing a `BTN` icon, the editor offers to make its disabled
  version, darkened the way the game's own icons are ([docs/editor/disabled-icons.md](docs/editor/disabled-icons.md)).
- **Unit Properties without the empty band.** The unit and doodad dialogs show the object's icon and name over the
  page tabs, and a hero's Use Default Attributes checkbox no longer sits under the Owner menu
  ([docs/editor/object-properties.md](docs/editor/object-properties.md)).
- **The editor fits a 1280x720 window at 150% and 200%.** The top bar folds its search field, theme toggle and
  workspace pills into the Command Palette, the Outliner always shows whole rows above a Minimap that shrinks or
  folds, the Inspector scrolls, and cut texts end in "...".
- **An Outliner tooltip no longer shows through the Import Manager or the Sound Editor.** Pointing at a row of a
  module window over the Outliner no longer pops up a unit owner's name such as "Neutral Passive".
- **`maptool -trigtext` prints a map's triggers as text, for diffs.** Every GUI trigger, one Trigger Editor row a
  line in World Editor's words, with variables, comments, custom text and the custom script code
  ([docs/editor/trigger-text.md](docs/editor/trigger-text.md)).

### Launcher and website

- **The launcher fits small screens.** On an 800x600 screen its window opened partly off the right edge, hiding the
  close button; it now opens whole, centred.

### Fixes

- **Creeps drop their items again.** Killed creeps left nothing behind on any map, because the item drop of every
  World Editor map read the death as a change of owner. Lost Temple now drops the same 40 items, by level and kind,
  as Warcraft III 1.29.2.
- **Settings given on the command line no longer overwrite your saved ones.** A `+set` on the command line now lasts
  for that run only, so a shortcut start with, say, a window or the edge scroll turned off no longer leaves your next
  game windowed or unable to scroll at the screen edge.
- **The camera no longer scrolls by itself while the mouse is outside the window.** Edge scrolling now waits for the
  pointer to be in the window, as in Warcraft III.
- **The Flare Gun and the Crystal Ball show what is in their area again.** Their area stayed fogged, showing the
  ground but no units; it now stays lit for the whole duration, as Far Sight's does.
- **Area spells no longer block the ground they cover.** While Stampede, Blizzard, Healing Spray or another area
  spell ran, a tree falling or a building going up could make its whole area unwalkable, and units a map created
  there appeared up to 1100 away from their spot.
- **Games against the computer no longer log "recipient unavailable".** Messages and owner-only sounds meant for a
  computer player are dropped quietly, so the editor's Play tab no longer lists them as failures.
- **maptool no longer reads past World Editor's string and data tables.** Its `-scenario` and `-jassgen` runs end each
  table before parsing it, and an empty map search sorts nothing.

## 0.11.0 (2026-12-14)

Play a campaign mission together on LAN, rejoin a LAN or Internet game after your connection drops, watch a running
LAN game as an observer, replays for every LAN player and from each computer's view, a hotkey editor, Quick Cast and
Reforged 2.0's game timer, mine worker counts and Deny Indicator as options, and a map editor that mirrors melee
maps, shows creep camps and imports files dropped onto it. Computer players gather,
harvest and guard as 1.29.2's do, zero-collision crowds walk as on Wintermaul, and sight, the minimap, the camera and
many map scripts behave more like the original. Every player in a LAN or online game needs 0.11.0, and saves and
replays from earlier versions do not load.

### Highlights

- **Play a campaign mission together on LAN.** Host a mission from LAN, Create Game: its lobby offers a Share Units
  row, and a friend who joins it plays your campaign player with you, the same units, gold and lumber, and sees the
  same cinematics and transmissions ([docs/games/warcraft-3/coop-campaign.md](docs/games/warcraft-3/coop-campaign.md)).
- **Rejoin a LAN or Internet game after your connection drops.** The "You were disconnected" box has a Rejoin button
  that puts you back in your own slot, with your units, in one press. Internet games now hold a lost player's slot as
  LAN games do: while the game still runs, the Internet list shows it as "(in progress - rejoin)" with its name and
  players, and asks the host before you join. A LAN host can set `sv_rejoin_pause 1` to pause until missing players
  return or their slots expire; Resume Game plays on sooner.
- **Observers can join a LAN game that is already running.** Under Full Observers the host may check Join In
  Progress in Advanced Options; the game then shows in everyone's LAN list as "(in progress - observe)", and joining
  it watches every player's sight without a seat or any units.
- **Every LAN player keeps the game's replay.** A LAN guest records its own replay of its view, with its fog, even
  when the host leaves or the guest drops out before the score screen; the host's full replay replaces it when it
  arrives, so every player can watch the game as Last Replay from View Replay, as in Warcraft III. Guests can name,
  overwrite and delete replays in their own folder from the score screen.
- **Replays let you watch each computer player with its own fog.** Each computer in the lobby is a player you can
  pick in the replay, showing what it saw from its base. Seeking late in a long replay is as fast as seeking early,
  and a replay that ends without a score screen holds its last frame for about a second and returns to Single
  Player, as in Warcraft III.
- **A hotkey editor in Options.** The Hotkeys button beside Custom Keyboard Shortcuts on the Gameplay page offers
  Classic (the game's keys), Grid (QWER, ASDF and ZXCV on the command card's rows) and Custom, shows each unit's
  command card and rebinds a button with a click and a key, warning when two buttons of one card share a key. It
  writes your CustomKeys.txt and keeps your own as CustomKeys.bak.txt.
- **Quick Cast: a targeted spell's hotkey can cast at the mouse cursor.** Turn it on under Options, Interface. Storm
  Bolt's key over an enemy casts at once; an area spell such as Blizzard shows its target circle while the key is
  held and casts where you let go. Off by default.
- **Reforged 2.0's game timer, gold mine worker count and Deny Indicator, as options.** All three are off by
  default under Options, Interface. Game Timer shows the elapsed game time as h:mm:ss under the day/night clock; it
  follows game speed, stops while paused and is right after loading a save, and `/time` in chat turns it on or off
  for the current game. Mine Workers shows over each of your mines how many of your workers harvest it, Wisps on an
  Entangled Gold Mine and Acolytes on a Haunted Gold Mine included. Deny Indicator shows a short "Denied" over a
  unit killed by its own side or an ally whenever you can see it die; each player chooses for themselves.
- **Crowds of zero-collision units walk as in Warcraft III.** On maps such as Wintermaul, waves of Shades crowd each
  other down the lane instead of walking through one another, close up behind the unit ahead, step round a leader
  stuck at a turn, let faster units pass, spread out at their destination and turn to face it when they stop; two
  such walkers meeting head-on make one stand aside, as in 1.29.2.
- **The map editor mirrors or turns half a melee map over the other half in one step.** Advanced > Mirror Terrain or
  Rotate Terrain, then a click on the half or quarter you built: terrain, doodads and units are copied over the rest,
  each copy owned by the player whose start location it lands on, and one Undo takes it back. `[` and `]` change the
  brush size.
- **The editor imports files dropped onto its window, and draws and plays them.** Dropped files join the map at once,
  the whole drop one Undo. An imported model shows in the viewport, an imported texture on the models that use it,
  and the Sound Editor plays an imported sound before the map is saved. An Object Editor icon or model field opens a
  picker with the map's imports and the game's files, a filter and the icons as pictures.
- **The editor's Test Map has options and a Play tab.** The arrow beside Test Map sets who plays each slot and as
  which race, the game speed, and turns off fog of war or victory and defeat for the test; the Play tab shows the
  test game's log, its JASS errors and its on-screen texts, and a line naming a trigger opens it.

### LAN, internet and replays

- **Save Replay opens folders.** Double-click Autosaved or a folder inside it to browse, save or delete replays
  there, with icons for folders, replays and the way back up. As in 1.29.2, Save waits for a name and Delete for a
  picked replay, and Enter in the name box saves. A map started from the command line, such as WarChasers, offers
  Save Replay too.
- **The LAN list shows how full each game is, and what it plays with before you join.** After a game's name, in
  gold, the taken slots and all slots, as in 1.29.2: "(1/2)" with the host alone on a two-player map, "(13/24)" under
  Full Observers. Selecting a game shows its advanced options and waits for your choice; the arrows switch games and
  Enter joins. A map you still need to download shows its file name and a question mark in the preview.
- **A LAN guest sees the map as soon as its download finishes.** The preview, map details, force headings and the
  fixed picks of open seats appear in the lobby without starting or rejoining.
- **The lobby shows the Advanced Options as 1.29.2 does, and the places a map can host.** The summary of all seven
  options shows below the map once one of them was changed and stays hidden at the defaults; maps that conceal their
  terrain, including WarChasers, show the question-mark preview, and WarChasers' badge shows four places.
- **The lobby's team button opens the list of teams, and a player can pick its own force.** As in 1.29.2, picking
  another force seats you in its first open slot, and picking your own force moves you to its next open slot
  (WarChasers' The Heroes included), for the host and for LAN guests alike.
- **An Open or Closed lobby row looks as in Warcraft III 1.29.2.** On a free map it shows only its name; on a map
  with fixed player settings its race, team, colour and handicap show without arrows, and the host can no longer
  change an empty slot's handicap or race.
- **Fixed Player Settings lock computer handicaps in the lobby, and the WarChasers host picks the Dungeon Denizens'
  race.** The Dungeon Denizens computer stays on its own team at Normal difficulty and 100% handicap. You can still
  change the difficulty of a computer you added to The Heroes and pick your own handicap.
- **The lobby keeps race choices set by a map's startup script.** A race setting inside a skipped branch can no
  longer undo the choice the map gives a player.
- **A replay's camera stays with the watched player.** Moving the mouse to the window's edge while a replay plays no
  longer scrolls the camera away from the recorded view of the player you watch, and shows no scroll cursor.

### Interface, options and minimap

- **The Allies dialog shows each player's race beside the name, as Reforged 2.0 does.** Allies show the race they
  play. An enemy who picked Random keeps the Random icon all game, so the dialog never gives away what scouting
  would find out.
- **Options has an Interface page, so every Gameplay option fits again.** HUD Layout, Player Colors, Game Timer,
  Deny Indicator, Mine Workers and Quick Cast moved to a new Interface tab in the main menu and in game; before, they
  ran off the main menu's panel and pushed the in-game dialog off the top of a 1280x720 screen.
- **Player colours are 1.29.2's by default.** New installs start with the Classic palette, the colours of Warcraft
  III's own team colour files; Reforged's brighter colours stay one click away in Options, Interface, Player Colors.
- **Jump to a campaign mission with `motherland` in single-player chat.** Try `motherland human 4` in The Frozen
  Throne to reach The Crossing. You can also play Power of the Horde with `tenthleveltaurenchieftain`.
- **The game camera frames the battlefield as in 1.29.2 and glides over cliffs.** Units appear at the intended size
  after a camera reset, distance fog reaches the foreground at the right depth, and the camera's target stands on
  Warcraft III's smoothed ground, so it no longer jumps by a cliff's height.
- **Creep camps on the minimap are ranked and remembered as in 1.29.2.** A camp keeps the colour it had when the map
  began, green and orange camps draw at the small disc's size, and a camp cleared out of your sight keeps its disc
  until you look at the spot, also after loading a save. DotA's camps show green before their first creeps arrive,
  and all discs pulse together, dimming to half and back every two seconds.
- **The minimap fits the console opening and draws as in 1.29.2.** The picture, unit markers and click targets line
  up at classic and widescreen resolutions; a map that does not fill the minimap gets retail's thin grey edge, from
  the point where its short side is under 121/128 of its long side; the
  ally, enemy and neutral colours are the game's own with the Classic player colours; gold mines and neutral
  buildings are no longer a fifth too large, and only Neutral Passive's shops show the neutral-building icon.
- **The minimap's camera outline follows the camera as in 1.29.2.** It centres on the camera target with its size
  following zoom, tilt and rotation, reaches the picture's edges on narrow maps, and no longer draws a line along the
  minimap's rim at the map's edge.
- **Minimap pings fade out at their end.** A ping's ring, and the "!" of a ping with extra effects, shrink and fade
  over about 0.2 s after its duration, as in Warcraft III 1.29.2, instead of vanishing at once.
- **Map dialogs look as in 1.29.2.** A dialog's box grows in retail's steps, its choices sit as closely together and a
  title is centred with its choices; a dialog with no title starts its choices near the top with the first one
  highlighted, and the buttons above the map grey out until you answer. The world behind a dialog is lit as at noon,
  as in 1.29.2, so a vote opened at night shows the dimmed world in daylight colours.
- **Multiboards fit their text as in 1.29.2.** A label wider than its cell shows the words that fit instead of
  running over the next column, icons and text have retail's room inside the gold border, and a label with a colour
  code on every letter, such as Battleships X's Vote-Board, shows in full.
- **The score screen shows each player's team number, and Overview ranks the highest total first.** The team number
  sits in gold beside each name, and score bars line up with the table's left edge. Each score tab remembers its own
  column; Teams groups players across all tabs until you choose a score column again.
- **Quit Game opens the score screen after a single-player melee defeat.** Custom maps can still send you straight
  back to the menu when their quit button skips scores.
- **The Message Log keeps to the game's messages.** A map's startup messages and cheat confirmations still show on
  screen but stay out of the single-player Message Log; F12 keeps messages sent during play.
- **Gameplay Options hides Difficulty when you open a campaign map directly.** Start from Campaign and the row stays
  visible through mission changes and saved games.
- **Letters and line breaks match Warcraft III 1.29.2 to the pixel.** Each letter takes whole screen pixels, as 1.29.2
  sets them, and a word too long for its line breaks where 1.29.2 breaks it, so text tags and messages line up
  letter for letter with the original's.
- **The hit points under the portrait are as large as in Warcraft III 1.29.2.** Five-digit values such as
  `20000 / 20000` no longer show where 1.29.2 leaves the bar empty, and 65535 / 65535 fits at 1024x768.

### Computer players and creeps

- **A computer's new units gather at its town, as in 1.29.2.** A unit a computer gets from a script, a Barracks or a
  finished building issues "stop" and order 851974 and, with its AI running, walks to the middle of its main hall
  and gold mine. Once a second the AI orders each new unit that came near its town to that spot, once per unit; a
  unit a script moved walks back once its next order ends, and units blocked by trees resume their walk. When a
  building or workers stand on the spot, the units gather beside it, while the army still meets between the hall and
  the mine.
- **Computer guards return to their posts as in 1.29.2.** After a blocked move they head back, attacking on the way,
  even without a melee AI script, and a Paladin heads back after healing an ally on its own. Recycling a guard
  position sends a Footman home with Defend lowered even if a script stopped it; removing the guard position leaves
  the unit where it stopped.
- **A computer's workers go straight to work and spread over several trees.** A new Peasant or Peon heads for the
  town's Gold Mine and a new Wisp for the trees as soon as it is made, with or without the melee AI script. Each town
  lists its eight nearest trees and sends each woodcutter to the next one in turn, instead of crowding one tree, and
  a recycled worker goes back to the mine or the trees on the AI's next pass.
- **A computer player's AI starts on the spot and keeps whole-second time.** Its first orders come as the game
  starts and its regular passes land on whole seconds, 0.2 s earlier than before, as in 1.29.2.
- **Computer casters change form and use their abilities as 1.29.2's do.** Druids of the Claw leave a caster behind
  when the group takes Bear Form, wounded Gargoyles use Stone Form, Ghouls and Abominations eat corpses to recover,
  wounded Sea Witches raise Mana Shield when hit and Demon Hunters turn off Immolation after five seconds without
  taking damage. Spirit Walkers return to Corporeal Form after two seconds, switch back to Ethereal Form when a
  physical attacker hits them at 100 life or less, and revive fallen Tauren at the edge of Ancestral Spirit's range
  when there is food, checking every two seconds even during an attack.
- **Computer Heroes place Healing Wards and use summoning items.** A Hero carrying Healing Wards places one where it
  stands once it falls under four fifths of its life in a fight. In close fights against three or more enemies, when
  their side has no advantage in numbers, Heroes spend a Demonic Figurine, Spiked Collar, Red Drake Egg or Book of
  the Dead.
- **Rock Golems open more fights with a punch, as in 1.29.2.** A lone golem waits for an enemy to hit it before
  throwing Hurl Boulder, stopping or holding position no longer makes it throw, and a camp mate ordered onto a
  passing Peasant no longer makes it open with one, so the Peasant gets farther past Lost Temple's shore camp at
  night. A golem with help can still throw first, and a passing Hero can still draw an immediate boulder.
- **An awake guard wakes sleeping creeps when it spots a passing unit.** A lone Peasant can no longer slip past the
  Lost Temple shore camp at night just because the trolls are asleep.
- **Neutral creeps space out Hurl Boulder and Firebolt across separate fights.** A second creep waits at least a
  second after the first AI order. Scripted casts stay independent.
- **A creep's or a computer's Holy Light out of a fight comes on a 3 s beat.** Its Paladin lights a wounded ally 3 s
  after it was made, or 3 s after a script unpaused it, then on 3 s multiples, as in 1.29.2.
- **Casters pick their target again after a spell.** A creep or unit that casts mid-fight looks for the nearest enemy
  in reach when the spell ends, as in 1.29.2, instead of chasing a unit that has walked out of range.

### Units, combat and sight

- **A melee swing lands on a target that steps a little away, and attackers chase between swings, as in Warcraft
  III.** A hit connects while its target stays within the weapon's range buffer, and a unit whose target steps out of
  range follows it as soon as its swing ends instead of waiting for its weapon, so a Rock Golem catches a passing
  Peasant.
- **A spell no longer fails when the caster is hit while casting.** A Hero struck during its cast point used to
  answer the blow and lose the spell, and one struck afterwards cut its cast short; now it finishes the cast, as in
  1.29.2.
- **Idle units take a moment to notice you, as in 1.29.2.** Every unit looks for targets twice a second, each on its
  own beat, so a Peasant that slips past the edge of a creep camp gets away now and then instead of never.
- **Crowds ordered at once start walking in batches, as in Warcraft III.** A large group, or many units ordered at the
  same moment, gets its paths a batch at a time with the most recent order first.
- **Units take the shorter way around the pit on Lost Temple.** A Peasant heading for the far side walks straight
  toward the southern opening, saving about four seconds of backtracking.
- **A unit walks out of a pocket of standing units.** Ordered away from a U of idle or paused units, a unit now
  heads for the opening at once and goes round, as in 1.29.2, instead of sliding along the closed side for good.
- **Human buildings no longer eat Undead Blight, and Blight clears as in 1.29.2.** A Farm, Lumber Mill, Barracks or
  Town Hall standing in a living Ziggurat's or Necropolis's Blight leaves it in place; only Blight no living source
  keeps is dispelled. Where a building or a map's script removes Blight, a 256 by 256 hole opens round each corner,
  where before a hole showed only once every corner of a tile was gone.
- **More refused spell targets say why.** Clicking a unit a spell cannot take, such as Storm Bolt on your own
  Footman, Holy Light on a living enemy, Charm on a Hero, Web on a ground unit or Death Coil on a full-health undead,
  shows 1.29.2's message and error sound and keeps the targeting cursor, with Quick Cast too. Healing Wave no longer
  heals neutral passive units.
- **Sight around trees and in open ground is as in 1.29.2.** A Peasant can no longer see through a whole grove on
  Lost Temple, trees no longer shorten clear sight to the sides of a grove, and units reveal open ground in whole
  terrain tiles, so a short step no longer shifts the edge of sight; flying units keep their wider view.
- **Exploring ground no longer gives away enemy buildings.** A Barracks you have seen stays on the map in fog, even
  after saving and loading, and a new building on the same spot stays hidden until you scout it.

### Custom maps and scripts

- **Opening a map directly sets it up as Custom Game would.** A melee map started directly, or tested from the
  editor, gives you a Normal computer opponent that plays from the start and shows on the score screen; a custom map
  with adjustable player settings seats one Normal computer on the map's teams and fixed maps keep their own. Random
  players get a playable race, empty slots are unassigned for the map's script, and races, start locations and the
  script's random rolls repeat each time and continue where a save left them.
- **Map scripts see units and players as 1.29.2 shows them.** Maps made before Warcraft III 1.29 have their neutral
  players back at 12 to 15 (Map Tong Hop's waygate rings are neutral again instead of violet), all 28 players exist
  on a classic map, and all four neutral players count as playing. Scripts can read what neutral and computer players
  see, and allies without a connected player remember explored ground.
- **Map triggers fire when and in the order 1.29.2 fires them.** "Unit acquires a target" and "Unit's target comes
  within range" run, with the target as the event's target unit. Order triggers for a unit a map creates, such as a
  computer unit's first orders, a creep's "stop" and a Priest's autocast, run inside `CreateUnit`; region triggers
  for it pass their filters there but run their conditions and actions after the script's following lines. A unit
  given several orders at once reports each order and destination in turn, a Hero's Smart order on a ground item
  raises one order event and its pickup none, and blocked moves by creeps and computer units fire their events even
  after a script removes the guard position. When a map orders a unit, its "unit is issued an order" triggers run
  before the map's next line.
- **Map scripts get Warcraft III 1.29.2's answers.** `GetDestructableName` returns the tree's or gate's name,
  `GetOrderTargetItem` keeps the item a Hero was ordered to pick up, `S2R` reads `-speed 1.5` as 1.5 and odd strings
  as 1.29.2 does, `GetRandomInt(10,0)` gives 10 to 20 and uses one draw, and numbers past the integer range keep
  their sign. A trigger checking terrain near a ramp sees the nearest cliff level, and the lumber total and creep
  sleep setting a script reads stay correct.
- **A map ability raised past its stock levels keeps its values at level 4.** A map that adds levels to an ability
  without new values, as Footman Frenzy does with the Firelord's Summon Lava Spawn, repeats the last stock level;
  before, that level summoned nothing and could be cast again at once.
- **Units a map places stay where 1.29.2 puts them.** A unit made where another stands keeps to its cliff level, so
  Wintermaul's waves spawn exactly where retail puts them, and a scripted Ziggurat stays put when the only patch of
  Blight lies beyond its placement search.
- **Sight is ready as soon as a map makes a unit.** A new unit reveals nearby ground at once for its owner and allies
  with shared vision. A brief glimpse a map reveals at startup stays explored on the minimap, with enemy buildings
  dimmed under fog, and small rectangular fog modifiers reveal the tiles 1.29.2 reveals.
- **Minimap markers follow a map's camera limits.** When a map shifts or resizes the playable view, the fog, camera
  outline, pings and clicks move with it, and unit dots stay separate on maps that skip camera setup.
- **Custom Channel spells show the targeting circle when the map asks for it.** Their visual effects repeat at the
  map's Art Duration interval while the caster channels.
- **Cinematic filters fit above the console and follow the time of day.** A trigger's fade or picture filter covers
  the world between the top bar and the console, so a map's full-screen picture is no longer cut off at the bottom,
  and the day/night light tints it: a white fade at night turns blue.
- **Map scripts can no longer push the camera past 1.29.2's limits.** A camera set from a script keeps its distance
  and far clip between 100 and 10000, its field of view between 20 and 120 degrees and its height offset within
  4096, so maps that ask for more show what retail shows.
- **Maps load faster in single player and when hosting multiplayer games.** The host skips redundant audio reads
  while setting up the map; players still hear the same sounds.
- **Leaderboard rows with hidden values show their names.** A board that hides its values, such as Sheep Tag's
  "Sheep Status", lists its rows again instead of drawing an empty box, cut to its width as in 1.29.2.

### Looks and sound

- **Maps whose script sets no day/night light are lit as in Warcraft III.** DotA's trees and taverns are dark at night
  instead of a flat bright green.
- **Exponential terrain fog is drawn.** Maps and custom campaigns that use fog styles 1 and 2 thicken their fog with
  distance as Warcraft III does.
- **Doodads keep playing their stand animation.** Tree Tag's lightning bolts keep striking the obelisks and bubble
  geysers keep bubbling, as in 1.29.2.
- **Fading glow layers keep their brightness, as in Warcraft III 1.29.2.** A Circle of Power's rune star shows at
  every phase of its pulse instead of fading to a faint haze.
- **Shade smoke looks as in Warcraft III.** It follows the day and night light, dark blue at night, its fresh puffs
  cover the faded old ones, and groups of Shades no longer make the ground flash black.
- **More sounds play as in Warcraft III 1.29.2.** Sleeping creep camps snore until they wake, powerups jingle and
  clatter at the Hero who takes them, transports and Burrows sound each unit they take in or let out, Acolytes
  sound as they start mining and a Haunted Gold Mine hums, Renew, Restore, Aerial Shackles and fountains sound while
  they work, and custom campaigns play their ambient sound on the mission screen.
- **Mal'Ganis can cast Soul Preservation on a living Zombie.** The spell sounds once and the Zombie dies when it
  ends.

### Map editor

- **The editor shows creep camps and what units drop.** The Outliner groups Neutral Hostile units into the camps the
  minimap shows, each labelled on the map with its level and drop level in the camp's difficulty colour; a click on a
  camp selects it, and the Inspector lists a unit's Items Dropped by name.
- **The editor opens on a Start panel and keeps a downloaded map's original.** With no map open, the centre lists
  your recent maps beside New Map, Open Map and Open Map File; a map file dropped onto the window opens as a copy in
  your Maps folder. The first save over a map the editor did not write keeps it once as `<name>.orig.w3x`.
- **Ctrl+K opens Object Editor fields directly.** Try `footman gold` to edit Gold Cost; it also finds and copies map
  text, opens map settings, chooses a terrain brush and changes the grid. The Object Editor puts common fields
  first, shows icons beside names and reveals a clipped value's text on hover.
- **The editor has a History tab that lists every undo step, with an AI or You badge on each.** Click a step to undo
  or redo to it. An AI request that fails part way is one undo step as soon as it ends, and its Revert button works
  straight away.

### Launcher and website

- **The launcher fits a small window, and AppImage tools can update the AppImage.** Down to its 800 by 450 minimum,
  the launcher's text shrinks with the page instead of running out of its boxes. Play shows "Starting…" at once and
  ignores a second click. The AppImage carries update information, so AppImageUpdate, AppImageLauncher and Gear
  Lever can update it as the game does.
- **Lightning lights up the homepage battlefield, and RecompLauncher sits beside the download.** The background cycles
  between The Frozen Throne and Reign of Chaos; pause it or use your device's reduced motion setting for a still
  image.

### Fixes

- **Mac: game windows and HUD frames no longer pick up stray flags.** On Apple Silicon a window's buttons are no
  longer greyed out and skipped by controller navigation at random.
- **Windows: the editor's Open Map File lists only maps.** The file dialog offers .w3m and .w3x files under Maps.
- **Text ending in a cut-off colour code no longer draws garbage after it.** A map string ending in `|c` or a colour
  code shorter than eight hex digits shows those characters as written.
- **Map messages show literal text like `<Icon,1>` again.** Quest and loading text keep the characters, while command
  tooltips still show resource icons next to their costs.
- **In-game messages show their full bottom line.** The tails of letters like "p" and "g" in "paused the game" are
  visible again.
- **Custom Campaigns shows the list in one panel.** The riveted border no longer runs through the campaign rows.

## 0.10.0 (2026-12-13)

LAN games with observers, referees and a projector view, which can be paused, saved and loaded; custom campaigns from
your Campaigns folder; a browser build that plays a custom game from your own files; and computer players, group
movement, the Game Menu, the minimap and map scripts that behave much more like 1.29.2's. Every player in a LAN or
online game needs 0.10.0, and saves from earlier versions do not load.

- **Play a custom match in your browser with your own Warcraft III Legacy files.** Choose your game archives and your
  maps separately, then start a single-player game. The experimental browser build keeps the files on your device and
  reads neighbouring map data together to load faster; LAN games still need the desktop game.
- **Custom campaigns can be picked and played from the single-player menu.** Custom Campaign lists the `.w3n` files of
  your Campaigns folder by the campaigns' own names, with the file icon, and shows each one's picture, author and
  description, with "Variable" and a difficulty pop-up for a campaign that lets you pick. Play Campaign opens the
  campaign screen on the scene and in the fog the campaign chose; its missions unlock as its maps say, keep their
  Heroes and stashes from one mission to the next, and return to the campaign when they end, as in 1.29.2.
- **Custom campaign maps play as World Editor built them.** A campaign's map uses the campaign's own units, items and
  abilities, unlocks the next mission when its script says so and keeps that unlock, and moves on to the campaign's
  next map. A campaign of variable difficulty plays at the Custom Campaign screen's pick and a fixed one at Normal,
  apart from the Campaign screen's setting, as in 1.29.2.
- **Warcraft III's cheat codes work in single-player chat.** As in 1.29.2, greedisgood, keysersoze, leafittome,
  riseandshine, lightsout, daylightsavings, warpten, pointbreak, synergy, whosyourdaddy, thereisnospoon,
  thedudeabides, sharpandshiny, iseedeadpeople, allyourbasearebelongtous, somebodysetupusthebomb, itvexesme,
  strengthandhonor and iocainepowder do what the original's do and say "Cheat enabled!"; a switch typed again turns
  off. iseedeadpeople keeps every unit visible and the minimap clear even when a map's script brings fog back.
- **All 84 campaign missions reach their end.** An automated run played every mission of both campaigns, the prologue
  and The Founding of Durotar: each one ended and handed over to the next mission or the menu, 51 by their own victory
  and 33 by a win the run ordered where its plan fell short, and none was blocked by the game.
- **An observer can now direct a LAN game automatically on a projector.** An observer who joins as Projector starts
  Cinema, which follows battles and incoming waves, then visits each player's base or hero. Open Tournament for live
  statistics, production and army details, or share a delayed video feed with LAN viewers.
- **LAN games can have observers and referees.** With Full Observers or Referees, the lobby offers observer rows, a
  player can step onto the Observer team, and the LAN list ends the game's line in "(observers)" or "(referees)", in
  gold. An observer watches every player's sight over an explored map, orders nothing, sees "Game over." when the
  game ends and stays off the score screen; its resource bar shows the gold, lumber, food and name of the selected
  unit's owner, or 0/0/0 under its own name, and Quests and Allies are disabled, as in 1.29.2.
- **Observers on Defeat lets the defeated watch.** A player defeated in a game hosted with Observers on Defeat or Full
  Observers now sees every player's sight after Continue Observing, chats to the observers, and its resource bar shows
  whatever it selects, as in 1.29.2.
- **Pause a LAN game from the game menu.** Pause Game stops the game for everyone and dims every world, three times a
  player as in 1.29.2; any player resumes, a referee pauses without a count, and orders wait while chat goes on.
- **Save a LAN game.** Players and referees can save a multiplayer game once each from the game menu, as in 1.29.2:
  every screen dims under the "Saving Game..." box. The host's save lands in every player's multiplayer saves folder,
  and a player's own save on that player's computer alone.
- **Load a LAN game.** The LAN screen's Load Game lists your multiplayer saves; loading one hosts a lobby on its map
  with the saved players' rows locked, and Start brings everyone back into the saved game, as in 1.29.2. A saved
  player who did not join has left the game.
- **Chat to your allies, to everyone or to one player.** In a multiplayer game Enter chats "To Allies:" when you have
  an ally and Shift+Enter "To All:", as in 1.29.2, and F12 opens the Messaging dialog: pick who Enter chats to (one
  player, your allies, the observers or everyone) and read back the chat history. Observers chat to the observers,
  and each line reaches only the players it is for, so an enemy never receives your ally chat.
- **LAN guests pick their own race, team, colour and handicap.** As in Warcraft III, each player in a LAN lobby sets
  its own slot where the map allows it, and the host sees the choice at once; a colour another player already shows
  is refused. A guest who joins, and a computer the host adds, take the first free colour, as in 1.29.2.
- **A lobby player moves between a map's forces with the team button, as in 1.29.2.** On a map with custom forces
  (WarChasers and other fixed-settings maps) the team button takes the player to an open slot of the next force; a
  force with no open slot is passed over.
- **A lobby choice you cannot change no longer shows a drop-down arrow.** As in Warcraft III 1.29.2, other players'
  rows, the Open slots a guest cannot fill and every row of a loaded game's lobby are plain boxes, and an open slot's
  handicap stays grey until a player joins and picks one; your own choices keep their arrows.
- **A LAN lobby starts only a game that can be played.** Start now says "You must have an opponent", "at least two
  non-observer players" or "all players on the same team" as Warcraft III does, and on maps with forces a player can
  pick Observer and come back.
- **A LAN game is named after its host.** The LAN list and the lobby's Game Name read "Local Game (name)" as in
  1.29.2, and Game Creator names the host; before, all three showed the map's name.
- **Computer and creep units use more of their spells.** As in Warcraft III 1.29.2, Blademasters spin into
  Bladestorm, Beastmasters call a Stampede, Pit Lords cast Doom, and Spirit Walkers and Necromancers link and frenzy
  the units fighting beside them. A Paladin's Resurrection and a Death Knight's Animate Dead wait for six corpses, an
  Alchemist sprays a friend under 60% of its life, in a fight and after it, a Footman raises Defend at the first shot
  of a Piercing attacker, and a Demon Hunter lights Immolation once three enemies stand around him.
- **Computer and creep casters pick their moment as in Warcraft III 1.29.2.** A Blood Mage no longer drops Flame
  Strike on a melee where his own units outnumber the enemy, and Blizzard, Rain of Fire and other storms end once the
  enemies have left them. Paladins raise Divine Shield at full life as a fight starts, Tauren Chieftains wait for
  three enemies in War Stomp while Flame Strike still goes on two, and Blademasters Wind Walk away under a third of
  their life, also in the middle of a fight.
- **Computer and creep healers choose whom to heal as in Warcraft III 1.29.2.** A Paladin's Holy Light and a Shadow
  Hunter's Healing Wave go to the friend an enemy hit last, the caster too, and otherwise to the friend that came
  first, instead of always the one with the least life. A creep healer heals its first camp mate as the fight begins,
  before anyone is hit; Holy Light waits for a friend missing the whole heal, and Healing Wave goes to any wounded
  friend.
- **Computer and creep healers wait for a fight.** As in 1.29.2, the Shadow Hunters and Furbolg Shamans of a camp or
  of a computer player no longer heal out of combat, and a Paladin lights a wounded ally out of a fight only at full
  mana, once, instead of after every cooldown.
- **Lost Temple's creep priests heal again.** The map's own script turns off the Heal of its Forest Troll Shadow
  Priests at the start; as in 1.29.2, a script switching a creep's autocast off no longer stops it, so a Shadow Priest
  told `creephealoff` heals its camp on and a Kobold Geomancer told `slowoff` still slows.
- **Computer Heroes use their scrolls, wands, Inferno Stones and escape items.** A computer's Hero reads its Scrolls of
  the Beast, Protection and Speed, uses its Wands of the Wind and Lightning Shield and drops the Infernal on the
  enemies when a fight starts, and drinks a Potion of Invulnerability or Invisibility or uses its Staff of
  Teleportation when it is nearly dead with an enemy at it. It no longer reads Town Portal when it flees, which
  1.29.2's computers never do.
- **Computer Heroes drink potions and pick up items when Warcraft III 1.29.2's do.** A healing potion or Scroll of
  Healing waits for a fight and for the Hero to miss the whole heal; Healing Salve goes on at any wound between fights,
  Clarity once the whole 200 mana is missing, a Scroll of Regeneration for a wounded group, and a Potion of
  Restoration at the last 100 hit points, while mana potions stay in the pack, as retail's did. An idle Hero takes an
  item lying up to 1000 past its edge instead of only within 600.
- **Wounded computer units back away from the enemy instead of walking home.** As in Warcraft III 1.29.2, a fleeing
  unit steps 189 straight away from its attacker and a fleeing Hero moves 1200 away, whichever way its base lies.
- **Groups march in Warcraft III 1.29.2's formation.** A right-clicked group stands in retail's grid round the point
  (12 Footmen 188 apart across the travel and 142 along it, not packed 70 apart), melee in front and ranged behind,
  each kind in rows of its own, in as many columns as retail's: 5 Footmen and 5 Riflemen three across, 3 Footmen and
  4 Riflemen four across, 4 and 4 in two rows of four, and Tauren and other large units at most three to a row with
  the smaller units behind spreading to the same edge. The group walks at its slowest member's pace, on attack-move
  too, and a few seconds in its front waits for a straggler up to about 1300 behind.
- **Formation movement can be turned off.** The minimap's Formation button and Alt-F switch it: off, each unit in a
  group walks at its own speed instead of the slowest one's. Hold Alt on a move order to flip it for that order; the
  Enable Formation Movement toggle in the Gameplay options turns that Alt off, as in 1.29.2.
- **Units step round each other as in Warcraft III.** A slower walker stands aside for about 0.6 s while a faster one
  of yours steps round it, so a block of Footmen sent to one point files into a column and arrives when retail's does.
  Two units meeting head-on step apart instead of walking side by side far off their route, and a unit sent onto a
  spot others already stand on stops beside them a second or two after it gets there instead of circling the crowd.
- **A unit sent where it cannot stand stops where Warcraft III 1.29.2 stops it.** Ordered onto a building, a cliff or
  into a closed ring, it stops at the face toward it and walks round only when that face is much nearer the spot and
  the walk is short. Ordered into a walled-off pit, it takes the long way to the ground nearest the point, and where
  no way leads in it stops at the wall with its order done instead of pacing there for good.
- **Allies come to help, workers stay at work.** When an enemy hits one of your units, your teammates' idle units
  nearby join the fight as in Warcraft III, idle workers no longer run at the attacker, and a unit set not to acquire
  targets by itself still answers.
- **Idle flying units of one player push each other apart, as in 1.29.2.** Four Gryphon Riders ordered to a point now
  spread to 150 apart instead of standing 96 apart, and Frost Wyrms and Chimaeras to 205.
- **Attacks keep Warcraft III's rhythm.** A fast-attacking hero such as a Blademaster with high agility no longer
  waits for his whole swing animation and hits once per attack cooldown. A 0.3-second damage point hits on time, so
  ranged units such as the Forest Troll release their missile a tenth of a second sooner, and a unit that turns to
  attack swings the moment it faces its target, in 1.29.2's 0.03 s turning steps.
- **Autocast waits for a fight, as in Warcraft III 1.29.2.** A Sorceress slows an enemy attacking your units, not one
  walking by, and Curse, Faerie Fire and a Priest's Inner Fire go to units that are fighting. A caster you order to
  attack (or right-click onto) an enemy in reach attacks it without casting between shots, while one that picks its
  own target or attack-moves still casts, and a freshly made Sorceress, Banshee or Druid of the Talon casts no Slow,
  Curse or Faerie Fire in its first 3 seconds; heals and buffs are not held back.
- **A Blademaster under Wind Walk stays hidden.** He stops attacking when he casts it and leaves enemies beside him
  alone, as in 1.29.2. Creep Blademasters no longer recast it every few seconds in a fight.
- **Divine Shield and invulnerability turn enemy spells away, as in Warcraft III 1.29.2.** A shielded Paladin counts
  as spell immune when spells pick their target, so Abolish Magic and Death Coil pass him by while an ally's heals
  still reach him. An enemy's Death Coil or Holy Light is refused on a unit made invulnerable by a script or a Potion
  of Invulnerability; Death Coil still heals an invulnerable undead ally.
- **Priests, Paladins, Druids and Shadow Hunters can heal spell-immune allies.** Heal, Holy Light, Rejuvenation and
  Healing Wave reach Spell Breakers and Avatar'd heroes again, as in Warcraft III 1.29.2; other spells stay refused.
- **Abolish Magic takes Banish and Unholy Frenzy off the units Warcraft III takes them off.** A friendly Dryad now
  ends a Banish on your unit and an enemy's ends an Unholy Frenzy; Berserk stays, as in 1.29.2.
- **Blink takes its own 0.33 s, as in Warcraft III.** The Warden used to wait her half-second cast point before
  blinking; a map's Blink with a changed duration waits that duration.
- **Raise Dead reaches the corpses it reaches in Warcraft III.** It measures from the caster's edge to the corpse's
  by the caster's acquisition range, so large corpses are found a little farther away, and a script's
  `SetUnitAcquireRange` no longer changes it.
- **Monster Lure keeps drawing creeps for its whole minute and wakes sleeping camps.** As in Warcraft III, the ward
  pulls every 2 seconds from 7 seconds after it is placed, so creeps that wander in later come too.
- **Units walk through Sentry Wards and Stasis Traps, and buildings go up over them.** Ghost (Visible) now does
  what it does in Warcraft III: a ward no longer blocks a path or a building site.
- **Blight spreads and covers ground as in Warcraft III.** A new Necropolis or Ziggurat grows its Blight 800 units a
  second instead of 640, a blighted spot counts over the four tiles round it, and triggers and Ziggurats blight the
  same rings of ground as the original, so Undead buildings fit where they did. A Ziggurat, Necropolis or Haunted
  Gold Mine a map creates lays its first Blight at once, while one being built lays none until it is finished.
- **Reviving a Hero needs free food, as in Warcraft III.** At the food cap the Altar and the Tavern refuse to bring a
  dead Hero back, and an Altar takes the Hero's food as soon as the revival starts instead of when the Hero stands.
- **Cancelling a damaged building under construction refunds less, as in Warcraft III.** The refund shrinks by the
  share of the building's life that attacks took while it was being built; a map's gameplay constants can turn this
  off.
- **Handicap works on upgrades as in Warcraft III.** A player at 50% now gets half of an upgrade's hit points too
  (Animal War Training, Imbued Masonry), while items and spells still give their whole bonus, and hit points stay
  whole numbers.
- **Enhanced Tooltips is back in the Gameplay options.** Turned off, tooltips show what Warcraft III 1.29.2 shows
  then: a command's or an item's name and cost without its description, the attack and armor icons without the
  type's description, the Hero attributes without their effects, and no resource-bar tooltips. The short tooltip sits
  in a small box sized to its text at the button's top-right, kept on the screen.
- **A locked command lists everything it still needs.** Hovering a button whose requirements are unmet shows
  "Requires:" and each missing building or research under its name, as Warcraft III does, and no longer shows a cost.
- **Ctrl can order just the Tab subgroup.** Turn on Subgroup order modifier key in the Gameplay options and hold Ctrl
  while you right-click, click an order's target, or press a command: only the units of the highlighted type take it,
  as in 1.29.2.
- **CustomKeys.txt works.** With Custom Keyboard Shortcuts on in the Gameplay options, your grid layout or other
  `CustomKeys.txt` moves command buttons and changes their hotkeys and tooltips, as in 1.29.2; a map's own edits
  still win. In a LAN game each player's own file sets that player's command card, where before only the host's
  counted.
- **The in-game Options' Gameplay page works.** Mouse and keyboard scroll speed, Disable Mouse Scroll, Always show
  Health Bars and Automatically Save Replays change in a game as in the main menu, the Game Speed slider's Slow,
  Normal and Fast change a single-player game's speed unless the map locks it, and Difficulty shows only in a
  campaign mission, which names its difficulty. The Sound page adds Mono Audio and Sound in Background.
- **Choose how much performance information to show in Options → Video → FPS Display.** It starts off by default.
  Simple shows FPS, Medium adds frame time and draw calls, and Full adds the slowest frame and geometry counts.
- **The Game Menu's Help and Tips open, and Load Game works before your first save.** Help shows Warcraft III's
  menu-key help, every command down to Alt-F4, and Tips steps through its 60 tips with Back and Next, set as closely
  as 1.29.2 sets them, so Tip1 fits without a scrollbar. Escape on a menu page, from Help to End Game Options, goes
  back to the main panel, and a second Escape closes the menu.
- **Dialogs and the Game Menu, Quests and Log darken the world behind them, as in Warcraft III 1.29.2.** Difficulty
  and mode dialogs such as Gem TD's, and the game's own menus, now sit over a dimmed battlefield instead of a fully
  lit one; the HUD and the minimap stay as bright as before.
- **A map's dialog pauses a single-player game until you answer it, as in 1.29.2.** Gem TD no longer sends its first
  wave while you are still choosing the mode. Messages on screen still fade after their time while a dialog or the
  game menu holds the game.
- **The Message Log lists only the game's text, laid out as in Warcraft III 1.29.2.** Chat lines no longer fill the
  single-player Log (F12); a multiplayer game's Chat History still lists them. The Log opens just under the top bar,
  where it sat about 50 pixels lower at 800x600, and lists its entries without a blank line between them, its lines
  set as closely as 1.29.2's.
- **The Quests dialog reads and sits as in Warcraft III 1.29.2.** It is headed "Quests" (or the map's loading-screen
  title and subtitle), the selected quest's title labels its description, an undiscovered quest can be selected, and
  a quest without a usable icon shows the green square. It and the Game Menu, with its Options and Save Game pages,
  open where 1.29.2 puts them instead of about 60 pixels lower at 800x600.
- **After a game, OK goes back to where you made it.** The score screen's OK returns to Custom Game or the Local Area
  Network screen, as in Warcraft III, instead of the main menu, and at the end of a replay to the Single Player menu;
  a custom game's Quit Mission shows the score screen.
- **The score screen saves the replay.** Save Replay opens 1.29.2's panel: the replays you have, a name to save this
  game's replay as, a question before one is overwritten, and Delete; afterwards the button reads Replay Saved. Save
  Replay and Save Game frame their file list and name box, and the list waits for you to pick a file before
  highlighting a row.
- **View Replay opens folders, and Automatically Save Replays keeps them where 1.29.2 does.** Autosaved replays go to
  `replays/Autosaved/Custom` or `Autosaved/Multiplayer` as `Replay_YYYY_MM_DD_HHMM`, the list shows folders first with
  "(up one level)", its buttons read View Replay and Back, and leaving a replay returns to the Single Player menu.
- **Ally Color Mode recolours units, buildings and chat names.** Its third state (Alt+A twice) draws your own units
  blue, allies teal, enemies red and creeps maroon in the world, not only on the minimap, and a new chat line names
  you in blue, an ally in teal and an enemy in red, as in Warcraft III 1.29.2. A single-player game's chat lines read
  "[All] name: text" as retail's do.
- **The minimap starts in ally colours and draws the neutral players dark blue, as Warcraft III 1.29.2 does.**
  Enemies show red and creeps, shops and other neutral units dark blue from the first frame; Neutral Passive is black
  in player colours instead of grey, and the Ally Color Mode button shows the right picture for each mode.
- **Minimap pings look, open and last as in 1.29.2.** A finished building pings green, an attack red and a signal in
  the pinging player's colour, for as long as in the original game, instead of every ping flashing white or red for a
  second. An attack alert opens with red wedges converging from the minimap's corners, and an extra-effects ping or
  an Alt-click signal with a "!" and a large expanding circle.
- **Hero symbols on the minimap are as in Warcraft III 1.29.2.** Only players' Heroes get the Hero symbol, so Hero
  Arena X's Hero stalls no longer cover the minimap with a white blob, and the symbol is large on small maps and small
  on big ones instead of one size everywhere.
- **Units with Locust stay off the minimap, as in 1.29.2.** Maps' invisible helper units, such as Pudge Wars' lamp
  posts, no longer show up as neutral-building icons or dots.
- **Creep camp markers leave the minimap while the camp is in sight, as in Warcraft III 1.29.2.** You see the creeps
  themselves instead; the marker comes back once the camp is under fog, and maps that turn fog off show no camp
  markers at all.
- **Attack alerts come as often as in Warcraft III 1.29.2.** A unit under attack alerts again after 18 seconds
  instead of 30, and an attack on a building alerts even right after one on a unit.
- **Hero buttons stack in the order the Heroes came into play, as in Warcraft III 1.29.2.** A Hero's level or type
  no longer moves its button, and F1-F7 follow the same order.
- **Hero and idle-worker counts sit in their gold box again.** A Hero's unspent skill points and the number of idle
  workers show in the small gold-framed box in the button's corner, as in 1.29.2, instead of a bare digit.
- **The idle-worker button counts and shows workers as in 1.29.2.** Only units classified as workers light it, so
  Wintermaul's builder no longer does and Hero Line Wars' hero-picking Wisp does while it stands idle. It shows your
  race's worker icon, so a Human player sees the Peasant even for Footman Wars X's Wisp builder; a map's skin can
  still set its own icon.
- **Command buttons that share a cell move as in Warcraft III 1.29.2.** On every unit's card, not only on producers,
  a button whose cell is taken goes to the next free cell after it, then the nearest one before it, and one with no
  free cell is not shown, so a map's or CustomKeys.txt's moved buttons no longer cover each other.
- **The inventory cover matches your race, as in 1.29.2.** Night Elf, Orc and Undead players saw the Human lion and
  crest beside the portrait when nothing with an inventory was selected; they now see their own race's cover.
- **Invulnerable buildings show no hit points under the portrait.** A shop, the Fountain of Health or DotA's Circle of
  Power shows none, as in 1.29.2, and hit points or mana too wide for the portrait are left out instead of cut off at
  both ends.
- **A game message pushed past the top of the message area now goes away whole, as in 1.29.2.** Burbenog TD's long
  welcome no longer stays on screen, trimmed, under the vote results for a minute after retail has dropped it.
- **Maps hear the arrow keys.** Pressing or releasing an arrow key fires the map's arrow-key triggers for the player
  who pressed it, as in Warcraft III, so maps steered by the arrow keys (choosing a map in Troll And Elves, racing and
  snake maps) respond. The camera still scrolls.
- **Spell triggers fire on every phase of a cast, as in Warcraft III 1.29.2.** Maps whose triggers react when a unit
  begins channeling, casts, finishes or stops casting a spell see them run at the moments 1.29.2 fires them, also
  when a channel is cut short. "Starts the effect of an ability" triggers run before the spell lands, with the
  caster's mana unspent and the cooldown not started, and one that kills the caster, or stops it in its cast point,
  cancels the effect. A creep's or a computer's spell issues its order first, as a player's click does, so a trigger
  on issued orders sees a creep Blademaster's Wind Walk, and a unit made with its autocast on issues that autocast's
  on order, such as a new Priest's `healon`.
- **Map triggers run when 1.29.2 runs them.** A map's order and unit triggers no longer fire at the start for what its
  preplaced units did before the triggers were registered, and a unit a script kills fires its death triggers at
  once, so Battleships Crossfire no longer declares the South Alliance victorious at the start when nobody plays the
  Goblins.
- **Custom spells built on Channel work as in Warcraft III 1.29.2.** With Disable Other Abilities on, as most maps
  leave it, the caster ignores other orders until the spell ends, and Universal and Physical spells target
  spell-immune and ethereal units. A map's no-target Channel button casts with each selected unit of that type, or
  with one when the map sets Unique Cast, and that one is the unit of the group 1.29.2 picks, whatever order the units
  were selected in.
- **Map scripts can switch autocast, revive Heroes and cancel buildings by order.** As in Warcraft III 1.29.2,
  `raisedeadon`, `slowoff`, `healon` and the other autocast orders turn a spell's autocast on or off, an Altar ordered
  to `revive` a dead Hero queues its revival, a Tavern ordered to `awaken` one brings it back at once, and a
  construction site ordered to cancel refunds and goes, as the Cancel button does. A target spell ordered without a
  target, such as `IssueImmediateOrder(unit, "slow")`, returns true and stops the unit when the spell could be cast,
  and false before its research, on cooldown or without mana.
- **Scripts can no longer order Raise Dead, Carrion Beetles or Cannibalize, or use a Rod of Necromancy.** As in
  Warcraft III 1.29.2, a script's order of these corpse spells is refused and `UnitUseItem` of a Rod returns false and
  raises nothing; the command card, autocast and a click on the Rod in the inventory still work.
- **A map's group orders move groups as in Warcraft III.** A group a script moves with one order stands in a loose
  grid round the point, sized to its units, and keeps to its slowest member's pace instead of crowding onto one spot.
  A group move, attack-move or target order reaches the group's first 12 units and leaves the rest standing, as in
  1.29.2; orders without a target still reach every unit.
- **Map scripts that set a unit's speed get Warcraft III's limits.** A speed set below 150 or above 400 now reads
  back and walks at 150 or 400; a unit set to 0 no longer walks on at its normal speed.
- **Map scripts get Warcraft III 1.29.2's answers about buffs, orders and enums.** `GetUnitAbilityLevel` on a buff
  answers 1 while a rank 2 or 3 aura, Wind Walk or Frost Armor is on the unit; `GetHandleId` gives an enum's number
  (2 for Fast) for a stored game speed, difficulty, player colour or event; and `GetUnitCurrentOrder` reads 0 once a
  unit stands idle after a move, a repair or a build, so maps that look for idle units find them.
- **Group enums round an entangled Gold Mine find only the Entangled Gold Mine.** A unit hidden by a trigger, or the
  mine a Tree of Life has entangled, is no longer picked by a map's area searches, as in 1.29.2; a search of its
  owner's units still finds it.
- **Maps can ask what a player sees.** `IsVisibleToPlayer`, `IsFoggedToPlayer`, `IsMaskedToPlayer` and their
  location forms now answer from the player's fog of war, as in Warcraft III, instead of always saying no.
- **Fast map timers run at their real rate.** A custom map's periodic timer shorter than a tenth of a second
  (missiles, knockbacks, slides) fires as often as it asks instead of ten times a second at most, and one of 0 s or
  under 0.1 ms fires every 0.1 ms, 10000 times a second, as in 1.29.2.
- **Map text tags are as large as in Warcraft III, stand beside their point, wrap and rise at its speed.** Hero-pick
  hints and other floating map texts are a fifth larger, start a little right of the spot they mark, grow upwards
  from it and wrap their words at the width 1.29.2 does, instead of running in one line down and right from it, and
  bounties, damage numbers and hints no longer rise about 1.7 times too fast.
- **Maps that look up the game's host find it, as in 1.29.2.** A map that stores each player's own value in a game
  cache and syncs it now reads the host's value, so Troll And Elves names the host as its map chooser instead of
  "Player 28", and the host can choose the map.
- **The camera starts where the map's script puts your start location, as in 1.29.2.** In DotA v6.78c it now opens
  on the taverns, where you pick your hero, instead of on your team's base.
- **A camera looking straight down keeps north up.** Maps that set the camera's angle of attack to 270 showed the
  scene turned 180 degrees; it now faces the way 1.29.2 does.
- **A map's picture filter is as solid as in Warcraft III 1.29.2.** Cinematic filters whose texture has its own alpha
  channel drew at half strength, so Battleships Crossfire's title picture showed as a pale, see-through overlay; they
  now draw at the strength the map asks for.
- **Custom maps can write their save codes.** A map that saves a code or a log with `PreloadGenEnd` now writes it to
  your user folder's `CustomMapData`, in the same text Warcraft III writes, instead of nothing.
- **Maps print numbers as Warcraft III 1.29.2 does.** A countdown written with `R2SW` reads "53.0" instead of "53",
  `R2S` shows three decimals instead of six, and halves round up, so Pokemon Defense's wave timer and other map
  scoreboards show the same figures as the original game.
- **Map texts show as the map wrote them, as in 1.29.2.** Hero Line Wars' "EASY", "NORMAL", "HARD" and "INSANE"
  difficulty buttons keep their capitals instead of turning into the game's own "Easy" and "Normal", DotA v6.78c's
  single-player message, game-mode line and hero and item names print no stray quotation marks, and DotA's version
  label in the upkeep box is white again, while the stock No, Low and High Upkeep labels keep their green, yellow and
  red.
- **Empty player slots are named "Player 2", "Player 3" and so on, as in 1.29.2.** A map's scoreboard (Tree Tag's
  Status board, for one) no longer lists a slot nobody plays as "Open" or "Closed".
- **A leaderboard moves below a timer dialog instead of covering it, as in 1.29.2.** With no multiboard beside it, a
  map's leaderboard sits narrowed under its timer dialogs (Map Tong Hop's "zMidouz" under "Duel in:"), its right edge
  reaching the edge of the board column (Burbenog TD), and goes back to the top at full width once they are gone.
- **Leaderboard rows with equal scores are listed in 1.29.2's order.** A sorted board no longer keeps tied rows in
  the order the map added them, so boards such as Cube Defense's show their rows as in the original game.
- **A timer dialog made after a multiboard draws over it, as in 1.29.2.** Tree Tag's "Time left" timer now covers the
  end of its Status board instead of hiding under it; a board made after a timer still covers the timer.
- **A minimized multiboard shrinks to its title, as in 1.29.2.** Folded boards such as Poke War's "Duel Time"
  counter no longer stretch across the top of the screen.
- **Structures a map creates stand on the build grid, as in Warcraft III.** A building made by a trigger now snaps to
  the same grid as a placed one and moves aside when its spot is blocked, so scripted bases and walls line up as the
  map maker saw them in Warcraft III instead of sitting a few steps off.
- **Units made on a crowded spot spread out as in 1.29.2.** Tower-defence waves whose units have collision 0, such as
  Wintermaul's Shades, appear spread over their spawn instead of stacked on one point, and units made side by side
  keep the spacing 1.29.2 gives them.
- **Units with movement type None stay where the map places them.** Scripts can stack them on a point, and walking
  units can share that spot. Buildings still block movement.
- **Enhanced lighting brings out detail in shaded units and terrain.** Grass and paving catch light across their
  painted surfaces. With Real-time shadows, edges stay crisp at the ground and soften under high branches.
- **Wisps glow again.** A Wisp shows a bright core over a dark halo, as in Warcraft III, instead of a black hole:
  particles meant to sit behind a model now draw under its glowing layers.
- **Terrain transitions draw only the ground types on their own corners, as in 1.29.2.** A ground type listed between
  two others no longer shows through at their border, so Dalaran checkerboards keep their separate grass diamonds and
  square-tile rims instead of grass arms.
- **Text sets its letters as closely as Warcraft III 1.29.2.** Each letter takes the room of its ink, not of the
  font's spacing, and pairs such as "AV" and "17" sit closer, so lines are 5-10 % shorter, as in 1.29.2.
- **Every buff shows its model.** A buff's own art now appears on the unit for as long as the buff lasts, as in
  1.29.2, also where no ability asks for it: the marker over units slowed by Earthquake is one.
- **Stun stars sit on the head.** Art over a unit, such as the stun of Storm Bolt or Thunder Clap, Inner Fire and
  Curse, now sits at the model's own overhead point instead of a fixed height, as in 1.29.2.
- **Immolation burns.** Units hurt by Immolation, Permanent Immolation or Cloak of Flames now show the burn on their
  head with each pulse, as in 1.29.2.
- **Ground effects take Player 1's colour.** Team-coloured models placed on the ground by spells or map scripts now
  show the first player's colour, as in 1.29.2, instead of always red.
- **Floating combat text rises at retail's speed.** Critical strike, Shadow Strike and Mana Burn numbers rise at their
  own speed, a little faster than miss, gold and lumber texts, and at the same rate at every resolution, as in
  1.29.2.
- **Spells and buffs play the sounds their data names.** A cast plays its ability's effect sound, such as Banish's
  and Inner Fire's, and a buff such as Banish, Liquid Fire, Cyclone, Sleep or the Tornado's loops its sound while it
  lasts, also where the buff has no art to play it from.
- **The campaign screens play their ambient sound.** Each campaign's screen loops the ambience its campaign names, on
  the Ambience volume, as in 1.29.2; it stops when you leave the screen, start a mission or watch a cinematic.
- **Find the right download for your machine on the new Open Work Work homepage.** Compare features with Warcraft
  III 1.29.2, see the editor in action and get setup instructions for your platform; existing wiki bookmarks lead to
  the relocated documentation. The page brings each edition to life in 3D, the snowy spire of The Frozen Throne or a
  storm over a windswept banner in Reign of Chaos, with pause and reduced motion for a still view, and the selected
  platform's download stands out. Its parity report shows campaign results, spell comparisons, open issues and
  questions that still need testing, with release dates back to the December 1 fork and a search through the
  reports, code changes and retail checks behind each count.
- **You can choose to share Open Work Work usage statistics.** The launcher asks before sending anything to
  Umami. Select **No thanks** to keep sharing off, or change your choice later under **Settings → Usage statistics**.
- **There's a small Buy me a coffee link beside Release Notes.** It opens the project's support page in your
  browser when you select it.
- **The Trigger Editor finds what uses what, and says which triggers the script leaves out.** A References tab lists
  every use of a variable, region, trigger or object id and opens it; renaming a variable rewrites its uses, and
  deleting one still in use asks first. Triggers the script cannot be written from are marked in the tree and named
  before Save and Test Map, script errors name their trigger and line, the trigger tree has a filter and functions
  are picked by searching.
- **Saves load again once a unit the map watches is gone.** A game saved after a unit, trigger or timer the map set
  up at its start had been removed (on Lost Temple, 25 s into the game) was refused at load; such saves, single
  player and LAN alike, now load.
- **LAN guests no longer drop out while the host loads.** A guest now waits on the loading screen for a host still
  loading the map or a saved game, instead of leaving with "Connection to host timed out." after 10 seconds.
- **The LAN screens keep their lists after a game.** Back from a game, the LAN game list and Create Game showed no
  game or map list and no map details, and hosting again showed an empty lobby without player rows or the map.
- **Archers and Riflemen ordered onto a prison gate walk up and break it.** On NightElfX01 units ordered onto the
  north prison gate from afar stood still and never damaged it; they now walk to the gate's outer face and attack.

## 0.9.0 (2026-12-13)

Replays you can record, list and watch, the lobby's Advanced Options playing as in 1.29.2, spells with a cast point
and a backswing, and a map editor whose Inspector, Outliner, Object Editor and search speak names. Every player in a
LAN or online game needs 0.9.0, and saves from earlier versions do not load.

- **Watch your replays from the main menu.** Single Player's View Replay lists your recorded games, newest first, with
  the map, its players and races, the game's length and when it was played. Options, Gameplay has Automatically Save
  Replays back: when on, every finished game is also kept under its date and map instead of only the last one.
- **Replays play with pause, speed and any player's view.** Type `replay` in the console to watch the last game:
  pause, play at 0.5x to 8x, drag the seek bar, jump back or ahead 10 seconds, follow any player with their fog of war
  or with full vision. The HUD shows what that player saw and takes no orders.
- **Every game is recorded.** The game you host or play alone is saved as `replays/LastReplay.owr` in your home
  folder, from every player's own view and with full vision.
- **Advanced Options take effect.** Lock Teams, Teams Together, Full Shared Unit Control, Random Races, Random Hero
  and Visibility can be set on the custom game and LAN create screens and play as in 1.29.2: lobby teammates are
  allied, start locations are drawn (near each other with Teams Together), and allies can still share units under
  Lock Teams.
- **Spells now have a cast point and a backswing, as in Warcraft III 1.29.2.** A caster turns to face its target,
  waits out its cast point before the spell lands and its mana is spent, then holds its follow-through; a stop before
  the spell lands cancels it for free. Divine Shield, Wind Walk, Berserk and the other instant spells, and every item,
  still work at once.
- **The editor shows what an AI assistant does, request by request.** A new Agent tab beside the Console lists each
  request the AI sends through the editor's bridge as a card: working or done, what it touched (+2 doodads,
  terrain), and Show, Revert, Restore and Keep. The status bar says "AI working..." while one runs, the Edit menu
  names its undo step ("Undo AI: Shop area (3 edits)"), the AI's undo no longer takes back your own edits unless it
  insists, and Pin selection tells the AI what you are pointing at ([the Agent panel](docs/editor/agent-panel.md)).
- **The editor's workspace looks and feels like a modern editor.** Docked panels sit flush with hairline
  splitters and tabs that join their panel, the workspaces are one segmented switcher beside a search field for the
  Command Palette, Test Map sits at the toolbar's centre, the terrain palette fills its dock, the Outliner tints
  each layer, and the status bar marks unsaved edits; the Light theme no longer leaves the panels dark
  ([the workspace chrome](docs/editor/chrome.md)).
- **The editor's Inspector and Outliner speak names, not ids.** The Outliner lists every placed object, however many,
  by its palette name with an owner badge such as `P1` or `NP` in the player's colour, and a click (with Ctrl or
  Shift for several) selects it and shows the Inspector. The Inspector opens with the type's icon and name and an
  Edit button for the Object Editor, picks the owner from World Editor's player names and colours, shows Default in
  place of `-1`, and gold only for gold mines ([the Inspector](docs/editor/inspector.md),
  [the Outliner](docs/editor/outliner.md)).
- **The Object Editor filters its fields and marks what the map changes.** Ctrl+F types into a filter that keeps the
  fields whose name or id holds the words; a changed field has a bar and a button that resets it, "Show only
  modified" and "Modified objects" hide the rest, Undo names the edit ("Footman: Hit Points 420 -> 500"), requirement
  and ability lists show names instead of ids, and the tree's triangles no longer cover the first letter. Find moved
  to Ctrl+Shift+F.
- **Ctrl+K finds anything in the map by name.** The editor's search now finds unit, item, doodad, ability, buff and
  upgrade types by the names the Object Editor shows (or their four-letter ids), placed units and doodads, regions,
  cameras, triggers and trigger variables, each row with its kind; picking one opens the Object Editor, the Trigger
  Editor or the Inspector on it. Word starts rank first, nothing is cut off at 256, and Open and Save As
  (Ctrl+Shift+S) are in it too ([search everywhere](docs/editor/search.md)).
- **World Editor's icons read on the editor's dark theme.** Undo, Redo, Cut and the other toolbar icons, the terrain
  palette's brushes and cliffs and the trigger editor's icons were drawn dark for Windows' light grey bar and almost
  vanished on the dark panels; they are now lifted to light strokes with their colours kept, and the Light theme
  shows them as before ([the workspace chrome](docs/editor/chrome.md)).
- **The editor no longer loses work in the Trigger Editor or to an AI request.** Pressing OK on an existing trigger
  function keeps its array index, its nested call and the actions inside it; an AI request that places a unit no
  longer crashes the editor on a fresh map, reports the unit it made, and leaves your chosen brush alone.
- **The Founding of Durotar carries Rexxar, his companions and his stash from act to act.** A campaign mission
  started from the campaign menu now restores what the previous one stored, also after a restart, as the retail
  profile's campaign cache does; custom maps still keep theirs to one session.
- **Team shops owned by an allied computer sell to the team.** In maps such as Battle Tanks, selecting your team's
  tank factory or a weapon shop shows what it sells, and your tank can buy there.
- **Shockwave now hits units as the wave reaches them.** Units far along the line took their damage the moment the
  Tauren Chieftain cast it, before the wave got there; the wave now travels, hits each unit once as it passes, also
  units that step into its path, and shares its damage limit as in Warcraft III 1.29.2.
- **Units cast their autocast spells while chasing a target.** A Priest ordered to attack a distant enemy heals a
  wounded ally on the way instead of walking up and swinging first, as in Warcraft III 1.29.2.
- **Computer players order their free first Hero as soon as their Altar stands.** They used to save up the Hero's
  full price first, although the hero token pays for it, and trained nothing for about two minutes; 1.29.2 orders it at once.
- **Night Elf computers keep building past 30 food.** A Night Elf computer stopped building at its first Moon Wells:
  it gave a building to a Wisp inside its Entangled Mine, which never came out, and found no place to build from Wisps
  gathering in the trees. It now goes on to more Moon Wells, Ancients and its army.
- **Computers keep building once they want a second mine.** A Human computer stopped building at about minute 10
  with gold piling up, waiting for an expansion it never found a place for when trees stood near the mine. It now
  puts its Town Hall on the mine's open side, then goes on to its Houses, Keep and army.
- **A map started from the editor's Test Map or the command line has only you in it.** As in Warcraft III, the
  other User slots stay empty instead of filling with players nobody controls, so a tower defense such as Element TD
  lists one player and builds one lane.
- **A map that sets the camera's angle no longer turns your view around.** Maps such as Battle Tanks that tilt the
  camera at the start of a round turned the view to face south, so the game showed the opposite of what the minimap's
  camera box marked; the view now keeps facing north.
- **Map dialogs sit where 1.29.2 puts them.** Choice dialogs such as a map's mode or difficulty vote are centred a
  little above the middle of the screen, as in the original game, instead of on the middle.
- **A map's message to one player shows once.** A text a map sends one player whose words differ per player, such as
  a camera readout, appeared once for every player in the game; it now shows once, with that player's words.
- **Units and buildings with more than 65535 hit points show their real hit points.** The numbers under the portrait
  read "65535 / 65535" for Battle Tanks AI Evolution's 100000-hit-point weapon shops; they now show the full value, as
  in the original game, and the same holds for mana.
- **Invulnerable units show their hit points.** The health under the portrait stays visible for invulnerable units, such
  as Element TD's Builder, as in the original game; only gold mines leave it out.
- **Hero, Divine and unarmored units show the right armor icon.** Units with these armor types use the same armor icon
  as in the original game, so a custom map's own Divine icon (Element TD's Builder) shows.
- **The selected unit's name sits where Warcraft III puts it.** The name, the Hero's experience bar and the Training
  bar in the info panel moved down to retail's line instead of hugging the panel's top edge.
- **Disabled buttons without their own grey icon show the normal icon, darkened.** A map's custom icons no longer
  turn into a magenta checkerboard while you cannot afford them.
- **Multiboards are as tall as in 1.29.2.** A board's rows are spaced as retail spaces them, with icons of retail's
  size, and its backdrop ends where retail's does: a 4-row board no longer ends a little short, and a long board no
  longer comes up shorter with every row.
- **The loading bar says PRESS ANY KEY TO CONTINUE in single player, as in the original.** Custom maps with
  several player slots, such as Sheep Tag, Cube Defense and Legion TD, said WAITING FOR OTHER PLAYERS when you were
  the only player.
- **The LAN lobby chat keeps its newest line in view.** Once the box is full, older lines scroll up instead of the
  newest ones falling behind the chat field; the wheel and the scrollbar bring older lines back, and 128 are kept,
  as in Warcraft III 1.29.2.
- **Words in angle brackets show again.** A map's text such as `-givegold <amount> (-gg)` lost its `<amount>`, and a
  text with a lone `<` stopped there; both now read as written, as in the original. Item and upgrade tooltips now
  fill in their numbers, such as the Sentry Wards' charges and the Spiked Barricades' damage, where they were blank.
- **Known differences from 1.29.2 are now GitHub issues.** Every difference the What plays and what differs page
  listed is an issue labelled `parity` with a priority, so it can be followed, discussed and closed; the page links
  them by area ([What plays and what differs](docs/games/warcraft-3/progress-report.md)).

## 0.8.0 (2026-12-12)

Korean and Chinese custom maps you can read, timers and scoreboards laid out as in 1.29.2, weather that fills its
area, a Classic or Reforged player-colour setting, and a reworked map editor that an AI assistant can build maps in
beside you. Every player in a LAN or online game needs 0.8.0, and saves from earlier versions do not load.

- **Korean and Chinese map text reads instead of showing boxes.** Player names, multiboards, messages, unit names and
  buttons in Asian maps draw their Hangul and Han from the East Asian fonts in your own Warcraft III data, the ones
  retail lists for its Chat Support menu, with no setting to change.
- **Long Chinese and Japanese lines wrap at the edge of their frame.** Quest texts, messages and tooltips written
  without spaces break before the first character that no longer fits, as in 1.29.2, instead of stacking one
  character per line; an over-long word or link in any language breaks the same way.
- **Emoji and rare Chinese characters no longer draw as unrelated characters.** Text beyond the common range of
  Unicode, such as emoji or CJK Extension B ideographs, draws its own glyph where a font has it and a box where none
  does, and map text with broken UTF-8 shows one replacement mark per broken character instead of garbage.
- **Player Colors is a setting: Classic or Reforged.** Options → Gameplay → Player Colors picks the colours of
  player names on leaderboards and multiboards and of the minimap's ally colours, in the main menu and in game, and
  applies at once. Reforged stays the default; Classic now matches 1.29.2's own colours, all 24 of them.
- **RecompLauncher shows Reign of Chaos and The Frozen Throne as two games.** Each has its own tile and play time and
  starts its own edition in one click, from the same Warcraft III folder and saves; the Edition setting is gone.
- **A LAN game counts down before it starts, as in the original.** After the host presses Start Game, every
  player's chat shows "Game starting in 5", then 4, 3, 2 and 1, with a tick each second. The slots lock at once,
  Cancel locks from 3 and the races from 2. New players can't join while the count runs.
- **Generalized modern map editor platform.** The map editor now runs on a reusable pure-C platform (`editor/`)
  with Obsidian Dark and Studio Light themes, dockable and resizable panels, workspace presets (Terrain, Objects,
  Triggers, Assets), a `Ctrl+K` Command Palette with scene search, a searchable Scene Outliner, a Live Selection
  Inspector, a collapsible Console drawer, multi-tab map editing, and an anti-aliased 32-bit-index OpenGL backend
  ([docs/editor/platform.md](docs/editor/platform.md)).
- **Live AI map-building bridge in the editor.** Open the map editor and co-build maps live with an AI assistant over
  MCP (`editor_launch`, `editor_run`) or `tools/oww.py editor`, with high-level undoable commands for inspecting the
  map, sculpting terrain, placing and editing units, doodads, regions and cameras, creating custom objects and writing
  custom triggers ([Live AI bridge](docs/editor/ai-bridge.md)).
- **Maps whose masked areas are partially visible show never-explored ground dimmed, not black.** The minimap and the
  world dim it as 1.29.2 does, trees and neutral buildings stay faintly visible there, and the minimap shows gold mines
  and neutral buildings over creep camps; Legion TD's minimap banner can be read from the start.
- **The minimap lines up with its picture on maps with a border.** Fog, unit dots, the camera box and clicks now
  cover the map's playable area, which the minimap picture shows, instead of the whole terrain: the black ring of the
  never-explored border is gone and dots sit where the picture shows them.
- **Timer windows and scoreboards appear as in Warcraft III 1.29.2.** A scoreboard or leaderboard shown while a
  timer window is up now waits until the timer window closes, and a timer window opened over a scoreboard sits on top
  of it instead of pushing it down.
- **Every displayed timer dialog shows.** Several countdowns now stand side by side in one row at the top right, the
  first one rightmost, each at the stock width, as in 1.29.2; only one of them was drawn before.
- **Timer dialogs show hours.** Countdowns read hours, minutes and seconds ("00:19:29") as in 1.29.2, instead of
  minutes and seconds alone.
- **Boards shown during map setup stay hidden, as in 1.29.2.** A timer dialog, leaderboard or multiboard that a map
  displays while it is still setting up no longer appears; the same board displayed a moment later still does.
- **Multiboards and leaderboards sit under the resource bar on wide screens, as in 1.29.2.** On a 16:9 window they
  hang at the right edge of the centered HUD instead of the screen's edge, and a leaderboard shown with a multiboard
  now sits below it. With the Modern HUD layout both follow the resource bar to the screen's edge.
- **Multiboard columns line up as in 1.29.2.** Cell widths a map sets are no longer a fifth too narrow, unsized cells
  are 0.03 wide, and only the first row sizes the board, so Castle Fight's round timer sits under "Wins" again.
- **Leaderboards keep their stock width, as in Warcraft III 1.29.2.** A long row label no longer stretches the board
  off the screen: it shows the first line it fits, before its value, and the title starts at the left.
- **Leaderboard rows in player colours.** A leaderboard row shows its player's colour, as in 1.29.2, instead of
  every row in gold.
- **Custom maps' loading-screen texts no longer overlap.** A long loading text or a subtitle that wraps now pushes the
  text below it down instead of running over the subtitle (Cube Defense, Gem TD, Footman Frenzy), and the text stops
  after twelve lines, as in the original.
- **Map texts keep their line breaks.** Messages, quest texts and map descriptions a map writes over several lines
  (Sheep Tag's credits) ran together as one paragraph; they show line by line again, as in 1.29.2.
- **Map messages and quests no longer show a box at each line end.** Text a map wrote with Windows line ends, such as
  the opening messages and quests of Fight Of Characters, breaks its lines as in Warcraft III instead of drawing the
  carriage return as a box.
- **Units can upgrade into units.** A unit's "Upgrades To" list now shows its buttons and works, as in 1.29.2, so
  Legion TD's Race Picker offers its races instead of an empty command card.
- **Upgrade buttons that share a place all show.** A unit's "Upgrades To" buttons authored on the same command card
  cell now spread over the free cells, as in 1.29.2, so Legion TD's Race Picker shows all ten races.
- **Map-authored button tooltips show their text.** A map's own unit, item and ability tips read
  "TRIGSTR_2691"-style placeholders on the command card; they now show the map's words, as in Footman Frenzy's
  hero taverns.
- **Custom maps show their own interface texts.** A map's Game Interface texts (`war3mapSkin.txt` `[FrameDef]` and
  `[Errors]`) replace the stock ones, as in Warcraft III: Castle Fight's armor and damage tooltips, its upkeep line
  and its "Not enough food" message now read as the map wrote them.
- **Maps' own attack and armor descriptions show in the unit panel.** A map that rewrites the damage table and
  describes its own types (Pokemon Defense's "200% to Fighter Type") now shows that text on the attack and armor
  icons, as in Warcraft III, instead of a generic multiplier table.
- **Custom maps' attack and armor icons show in the unit panel.** A map that names its damage or armor icon as a
  `.tga` but ships it as a `.blp` (Pokemon Defense) now shows that icon beside Damage and Armor, as in Warcraft III.
- **Units in optimized maps get the map's own hit points, mana and armor.** A map that ships its object data as its
  own `UnitBalance.slk` keeps World Editor's stale preview columns beside its edits, and units spawned with those:
  Fight Of Characters3's 30-life dummies lived 420 seconds and piled up by the hundred.
- **Custom maps' destructables keep the hit points the map gives them.** A destructable's Hit Points edited in the
  map (stored as a real number) were ignored, so Castle Fight's 20000-HP lane walls fell like ordinary trees.
- **Destructables show their tint.** A destructable's tinting colour, from the game's data or set by a map, now
  colours it as in Warcraft III: Castle Fight's "Lava" environment builds red lane walls instead of plain ones.
- **Maps that spin the camera round a point no longer stop their own triggers.** `SetCameraRotateMode` was missing,
  so a trigger that called it ended there: Angel Arena Allstars' duel never announced its fighters or started its
  timer. The camera now turns round the point as the map asks.
- **Camera spins round a point turn as in Warcraft III 1.29.2.** The camera now circles the point from where it was
  instead of jumping onto it, keeps the turned view when the spin ends until the map pans, and the map still reads
  the rotation it last set, so cinematics such as Angel Arena Allstars' duel intro frame what their authors saw.
- **Custom maps that pause on startup or snap the camera with a Z offset now render cleanly.** Maps such as Green
  Circle TD no longer open to a black screen and black minimap, an instant camera pan with a Z offset leaves the
  camera height as 1.29.2 does, and turning fog of war off clears the minimap's fog as well as the world's.
- **Map scripts can order every stock spell by name, and casting from the command card counts as an order.**
  `IssueImmediateOrder(u, "berserk")`, `"slow"`, `"heal"`, `"cloudoffog"` and some 150 other stock spell orders cast
  their spell instead of being refused. Clicking a spell now fires "a unit is issued an order" triggers before the
  cast, with the spell's order, target and point, so maps that catch a cast by its order see clicks too.
- **Map scripts can switch toggles on and off by order, and toggle clicks count as orders.**
  `IssueImmediateOrder(u, "immolation")` and `"unimmolation"`, `"defend"`/`"undefend"`, `"magicdefense"`, and the
  arrows' `"flamingarrows"`, `"blackarrowon"`, `"incineratearrowon"` and `"poisonarrows"` now turn their ability on
  or off instead of being refused; an order that finds it that way already leaves it so. Clicking a toggle or
  right-clicking an autocast fires "a unit is issued an order" triggers with the matching on or off order.
- **Map scripts can fire a single arrow at a target, and Incinerate Arrow's button works.**
  `IssueTargetOrder(u, "blackarrow", t)`, `"flamingarrowstarg"`, `"incineratearrow"` and `"poisonarrowstarg"` now
  attack once with the arrow instead of being refused, and clicking any arrow fires "a unit is issued a target order"
  triggers. Clicking Incinerate Arrow used to do nothing; Poison Arrows now autocasts and costs mana per shot like
  Searing Arrows, as in the game's data.
- **Map scripts can order Cold Arrows, and its button fires one arrow.** `IssueImmediateOrder(u, "coldarrows")` and
  `"uncoldarrows"` turn the autocast on and off, and `IssueTargetOrder(u, "coldarrowstarg", t)` fires one cold arrow,
  by name or id, for the hero, creep and Sea Witch versions alike, instead of being refused. Clicking or
  right-clicking Cold Arrows now fires "a unit is issued an order" triggers, and its button opens target mode like the
  other arrows.
- **Custom maps' Channel-based spells answer their Base Order ID.** A map's spell built on Channel is cast when a
  script, the computer or a dummy caster orders it by the order its Base Order ID names (such as `berserk`), by name
  or by id, with no target, on a unit or at a point, and its spell triggers fire. Before, every such order was refused.
- **Maps can ask whether an item is sellable or pawnable.** `IsItemSellable` and `IsItemPawnable` were missing, so
  a trigger that called them stopped: in Thien Kiem v6.5 an item ordered by a hero with a full bag was never sent
  back to the base.
- **A player counts among its own allies in map scripts.** Maps that hand out gold or units to "all allies of
  Player 1" now include Player 1 itself, as in Warcraft III; Cube Defense's host no longer starts with no gold.
- **Units stand as close to walls as in the original game.** How much room a unit needs now follows Warcraft III's
  collision size classes, so a unit sent into a wall stops right beside it: Pokemon Defense's lane 3 creeps now walk
  into the leak region under its force wall and cost lives like every other lane.
- **Maps with many unit types keep their sounds.** The game ran out of sound slots after about a thousand unit voice
  lines, and every sound after that stayed silent: in Legion TD Mega the map's own alerts never played from the
  first half minute on. It now holds all of retail's voice lines with room to spare.
- **Rays of light, dungeon fogs and Ashenvale rain blend as in Warcraft III.** Weather whose `Weather.slk` row has
  `alphaMode` 1 now adds its light as retail does, so rays of light are bright shafts instead of dark streaks
  ([weather](docs/games/warcraft-3/weather.md#retail-weather-alpha)).
- **Weather fills its whole area as in Warcraft III.** Rain, snow, fog and rays of light now emit from every 512-unit
  patch of ground a weather region covers, as the original game does, instead of from a single emitter for the whole
  region; sparse effects such as the rays of light over Sheep Tag's pen no longer almost vanish.
- **Weather emits only where the camera looks, and overlapping weather keeps the original game's quirks.** Weather
  patches out of view no longer spend particles, so heavy fog or rain keeps its density on screen, and a weather
  effect removed by a map script leaves the patches it shared with others drawing as they did in Warcraft III.
- **A map's weather runs once, as its script creates it.** Weather named in a map's properties or on a region also
  started a second copy of itself, so maps such as (2)Echo Isles rained twice as heavily; as in Warcraft III 1.29.2,
  only the weather the map script creates now runs.
- **Models now throw their model particles.** Dying flying units burst into bones and guts, Medivh and the Druid of
  the Talon shed feathers, Treants drop leaves, and the Dryad's Poison Sting trails green smoke, as their models
  author it (MDX ParticleEmitter1).
- **Multi-line button text now matches Warcraft III 1.29.2 alignment and line spacing.** Centered and right-aligned
  button labels align each line independently, two-line dialog choices stay inside their borders, and overflowing
  labels are centered vertically.
- **The Quests, Menu, Allies and Chat buttons show their tooltips.** Hovering them names the dialog and its hotkey
  with a line about it, as in Warcraft III, and maps that rename them (Pudge Wars' "Map Info") show their own text.
- **The idle-worker button has Warcraft III's tooltip.** It reads "Idle Workers (F8)" with its line of help, or the
  map's own wording, instead of "Select Idle Worker".
- **The quest log opens on the first quest.** Opening it showed the last required quest (Pudge Wars' "Credits")
  instead of the first one at the top of the list, as Warcraft III does.
- **The food counter stays white on maps without supply.** Maps where nothing provides food (Sheep Tag, many arena
  maps) showed the food used in red, as if over the cap; it is white now, as in 1.29.2.
- **Heavy weapon hits always make a sound.** Units with heavy metal weapons (knights, tauren, abominations, ...)
  were silent on about one hit in four; every hit now plays one of its three impact sounds, as in Warcraft III.
- **The launcher refuses Warcraft III folders older than 1.29.** A 1.27 or 1.28 install (or an original CD install
  with its own `Warcraft III.exe`) is no longer started half-working: the launcher and the folder chooser name its
  version and ask for the 1.29.2 Legacy folder from Battle.net instead.
- **No more launcher startup freeze from the automatic update check on Windows.** The launcher now checks for
  updates after its first frame, controller scan and audio setup, and gives up on a slow connection after 10 seconds.
- **The AI assistant sets a map's mood.** `ed_atmosphere` sets the terrain fog, global weather, light and sound
  environments and water tint of Map Properties, one undoable step each, so a scripted map can be misty, rainy or
  green-lit ([A map's atmosphere](docs/editor/ai-atmosphere.md)).
- **The AI assistant plants forests and meadows.** `ed_scatter` strews trees, rocks, flowers or lily pads over an
  area in one undoable step, keeping them off water, cliff edges and each other, with lily pads on the water only
  ([Scattering doodads](docs/editor/ai-scatter.md)).
- **The AI assistant makes ponds and small seas.** `ed_terrain ... pond` and `sea` dig smooth basins under one flat
  surface, with soft shores and an optional sand or dirt bed, instead of the blocky cliff-edged holes `water` made
  ([Ponds and seas](docs/editor/ai-ponds.md)).
- **The AI assistant can set up a map's players and its name.** Over the editor's AI bridge it now turns player
  slots on and off with their controller, race and name, and sets the map's name, author, description and suggested
  players, so it can build a multiplayer map end to end ([Players and map texts](docs/editor/ai-players.md)).
- **The AI assistant can open up or close a map's unplayable margin.** `ed_bounds` shows a map's camera margins,
  playable area and camera bounds, and `ed_bounds margins` sets the margins as Map Properties' Size page does, with the
  map edge and its pathing following, one undoable step ([A map's camera bounds](docs/editor/ai-bounds.md)).
- **The AI assistant can give a map tiles from other tilesets.** `ed_tileset add` and `remove` change the map's ground
  tiles as Modify Tileset does, so a Cityscape map can get Lordaeron's dark grass and paint it, one undoable step each
  ([A map's tile list](docs/editor/ai-tileset.md)).
- **The AI assistant turns triggers off and deletes them.** `ed_trig_set` switches a trigger's Enabled or Initially On,
  such as a new map's Melee Initialization for a map that is no melee game, and `ed_trig_delete` removes one, each one
  undoable step ([Turning triggers off](docs/editor/ai-triggers.md)).
- **The AI assistant makes global variables and shared script functions.** `ed_trig_var` adds or changes a global as
  the Variable editor does, and `ed_trig_header` sets the map's custom script code, so the triggers an agent writes
  keep state and share functions, each one undoable step ([Global variables](docs/editor/ai-trigger-vars.md)).
- **The AI assistant deletes custom objects it made by mistake.** `ed_obj_delete` takes a custom unit, item, ability
  or upgrade out of the map as the Object Editor's Delete does, one undoable step, and refuses a standard object
  ([Deleting custom objects](docs/editor/ai-obj-delete.md)).
- **The AI assistant places creeps and critters without knowing the neutral player numbers.** `ed_spawn` and
  `ed_unit_prop ... owner` take `hostile` and `passive` for Neutral Hostile and Neutral Passive, which a map numbers
  12 and 15 or 24 and 27 depending on the editor that saved it.
- **One Ctrl+Z takes back a whole AI request.** Every request the AI assistant sends to the map editor is now one
  step of the undo history, however many trees, units or terrain edits it made, and a big request no longer pushes
  older edits out of reach ([One undo step per AI request](docs/editor/ai-batch.md)).
- **Redo works in a request from the AI assistant.** A redo inside one request was refused while its undo step was
  still open; it now redoes the edit undone before it ([One undo step per AI request](docs/editor/ai-batch.md)).
- **The editor's AI bridge now sees what you change while it works beside you.** `ed_changes` lists every edit, undo
  and redo since a revision, yours and the AI's, and `ed_expect` stops an AI request made for a map you have changed
  since. Placed units, doodads and regions can be named by their creation number (`#N`), so the AI no longer moves or
  deletes the wrong object after you delete one.
- **The editor's AI bridge re-skins cliffs without flattening them.** `ed_terrain ... clifftype <cliff>` changes only
  the cliff type over an area, its cliff heights kept, so square city cliffs can become dirt cliffs in one undoable edit.
- **The editor's AI bridge refuses a cliff type the map's tileset lacks.** `ed_terrain ... cliff <layer> <cliff>` and
  `water <depth> <cliff>` now answer an error and change nothing, instead of reporting success while keeping the old
  cliff type.
- **Rivers the AI paints keep one depth.** Water the AI assistant paints in overlapping strokes no longer digs a
  layer deeper with each stroke under a sinking surface; a river stays shallow water below its banks
  ([Live AI bridge](docs/editor/ai-bridge.md)).
- **One editor answers each AI bridge.** A second editor started on the folder a running one serves leaves it to
  that one and says so, instead of sharing its requests at random and removing its session on quit
  ([Live AI bridge](docs/editor/ai-bridge.md)).
- **Map editor: instant palette search, Alt+Click eyedropper, and View Entire Map.** The Doodad and Unit palettes
  now filter across all categories and races by name or 4-character raw ID, `Alt+Click` in the viewport samples
  tiles, cliffs (`Alt+Shift+Click`), placed doodads, or placed units with their owner, and `View > View Entire Map`
  (also in `Ctrl+K`) frames the whole map at once.
- **Map editor: GUI trigger Event/Condition/Action authoring and JASS code generation.** The Trigger Editor now lets
  you add, edit, enable/disable, and delete GUI Events, Conditions, and Actions with parameter editors backed by
  `TriggerData.txt` and `TriggerStrings.txt`, and generates matching `war3map.j` code (events, condition functions,
  parameterized actions, `SetVariable`, `IfThenElseMultiple`, and loops) on save.
- **Trigger Editor global variable authoring.** Create, edit (name, type, array size, initial value) and delete global
  `udg_*` variables directly inside the Variables dialog with full undo/redo and automatic `war3map.j` generation, and
  dismiss the Trigger Editor's context menu with Escape ([Trigger Editor: Variables](docs/editor/trigger-variables.md)).
- **The editor writes the script of maps with For Each and filter triggers.** Triggers that pick every player or
  unit, filter them, join conditions or run loops are written into `war3map.j` as World Editor 1.29.2 writes them, so
  such a map's script follows its changed triggers instead of keeping the old one
  ([the nested functions](docs/editor/trigger-callbacks.md)).
- **The editor's script declares the placed units and destructables a trigger names.** A map whose GUI triggers name
  a placed unit or destructable now gets a `war3map.j` that declares them and creates the unit into its variable,
  as World Editor 1.29.2 does, instead of a script the save's check refuses
  ([the generated script](docs/editor/map-script.md#placements-a-trigger-names)).
- **Validating catches errors in changed triggers.** File > Validate Map Triggers and the AI assistant's
  `ed_validate` now check the script the changed triggers make, so broken custom code is reported there instead of
  passing validation and then stopping the save ([Map script](docs/editor/script.md)).
- **A renamed map shows its new name in the map list.** The editor now writes the map file's header from the map's
  properties at every save, as World Editor does, so a new name, player count or map flags reach it too
  ([docs/editor/map-header.md](docs/editor/map-header.md)).
- **The editor draws new cliffs on a map that had none.** Water and cliffs made on a new map, by the AI bridge or a
  brush, showed black holes where the cliff faces belong until the map was opened again; they now draw at once.
- **Fishing-village huts placed in the editor no longer leave a long dark band beside them in game.** The editor's
  baked map shadows now cast only what a doodad's Stand shows, so the huts' portrait background (and such geosets of
  city buildings, barns, statues and other doodads) no longer shades the ground, as World Editor bakes it.
- **Scenery at the edge of the view no longer shows geometry its animation hides.** Doodads at the top corners of the
  view or under a zoomed-out camera drew their portrait or death geometry, like the fishing-village huts' backdrop
  quad; they now keep the last frame they were shown with.
- **LAN games between Windows and Linux show text again.** The player who joined saw no tooltips, an empty game menu
  and no other interface text, because a Windows and a Linux build read each other's text settings at different
  places. Both players now see every label.
- **Maps that blank a HUD button's label no longer crash on load.** Battleships Crossfire 4.70 hides the Menu
  button's text, and the game crashed on its first frame; the button now shows without a label, as in Warcraft III.
- **Spells cast in a very crowded game no longer crash it.** With every entity slot in use, Flame Strike, Dark
  Portal, Inferno, Rain of Chaos, Flare, Far Sight, Chemical Rage and Metamorphosis, Incinerate's explosion, a
  delayed `UnitDamagePoint` and a Reincarnation or Ankh used to crash the game; now the effect is skipped and logged,
  a morph does not start without the timer that ends it, and a hero that cannot be brought back dies as usual and
  can be revived at an altar.
- **A game error now ends the game cleanly instead of carrying on.** A broken server message, a save the game cannot
  restore, a map it cannot read or a record it has run out of now sends you back to the menu with a "Game Error"
  message, as in Quake 2. Before, the game printed the error and played on in a broken state, which could crash
  later, or quit outright ([runtime: errors](docs/architecture/runtime.md#errors)).

## 0.7.1 (2026-12-11)

First published 0.7 release (fixing macOS internet-play bundle packaging that stopped 0.7.0 from publishing). Ships
macOS (Apple Silicon) `.dmg` and RecompLauncher `.zip` releases, RecompLauncher Easy Setup archive verification, and
Steam Deck LAN party polish. Compatible with 0.6.0 in LAN and online games.

- **macOS internet-play bundle packaging fixed.** Packaging the universal EOS runtime on Apple Silicon no longer trips
  the self-containment check on multi-architecture headers, so macOS `.dmg` and RecompLauncher `.zip` releases publish
  with internet play enabled.

## 0.7.0 (2026-12-11)

Native macOS (Apple Silicon) releases with a drag-to-Applications `.dmg` and RecompLauncher `.zip`, RecompLauncher
Easy Setup archive verification before first Play, and Steam Deck LAN party polish for multi-interface discovery, Game
Mode battery life, controller menu scrolling, and on-screen keyboard focus. Compatible with 0.6.0 in LAN and online
games.

- **macOS (Apple Silicon) releases and RecompLauncher support.** Releases now ship a drag-to-Applications `.dmg`
  (`Open-Work-Work-0.7.0-macos-arm64.dmg`) and a RecompLauncher-ready `.zip` (`open-work-work-0.7.0-macos-arm64.zip`)
  with bundled SDL2, FFmpeg movies and music, the map editor preview, OpenGL 3.2 Core rendering, native `.app`
  launcher Play/Editor launching, and the in-game Online Maps browser.
- **RecompLauncher Easy Setup verifies your Warcraft III archives before first Play.** Setup now checks every classic
  MPQ archive end-to-end before launching, catches Reforged, truncated, missing-locale, or corrupt folders directly in
  the folder picker with a plain reason, pre-creates the `Maps` and `saves` folders, and ships `recomplauncher.json`
  across Windows, Linux, and macOS release archives.
- **Steam Deck & LAN party polish.** LAN discovery now broadcasts to every active network subnet (fixing empty game
  lists on docked Ethernet + Wi-Fi or VPNs), the launcher pauses background 3D rendering behind a running game in Steam
  Deck Game Mode and navigates with the Left Stick, the Right Stick scrolls menu lists and lobby chat at the cursor,
  and focusing text boxes or in-game chat raises and positions the SteamOS virtual keyboard cleanly.

## 0.6.0 (2026-12-11)

An opt-in Modern full-width HUD layout for widescreen monitors, 52–120% higher default-settings frame rates, over 50%
lower LAN and online bandwidth, a Maps Folder shortcut with drag-and-drop import, refined launcher release notes and
update controls, and custom-map and UI fixes. Every player in a LAN or online game needs 0.6.0.

- **Opt-in Modern full-width HUD layout in Gameplay options.** Players on widescreen monitors can switch **HUD Layout**
  between **Classic** (the default 4:3 console) and **Modern** in both the main menu and in-game
  **Options -> Gameplay**, docking the top bars, minimap, and command card to the screen edges while keeping the unit
  sheet and clock centered with live battlefield visible between the islands.
- **52–120% higher uncapped frame rate at default graphics settings.** Specialized Classic-mode shaders, fixed
  stationary shadow splat cache hashing, cached MDX animation poses and client scene entities between server ticks, and
  reduced per-frame GL and CPU overhead ([performance notes](docs/games/warcraft-3/performance.md)).
- **LAN and online network traffic cut by over 50%.** Sequenced UDP and online (EOS) packets now use fast stateless
  deflate compression before fragmentation, entity deltas pack position, facing, and animation-frame steps more
  tightly, and per-tick HUD and fog updates coalesce with each snapshot — reducing bandwidth by ~60% in gameplay and
  ~57% at map join.
- **Open your Maps folder or drag maps straight into the game.** Single-player Custom Game and LAN Create Game now have
  a **Maps Folder** button that opens your writable `Maps` folder (matching the subfolder you are browsing) in the
  system file manager, and the map list refreshes automatically when you switch back to the game. You can also drop
  `.w3m` or `.w3x` files directly onto the menu window to copy them into your `Maps` folder and select them immediately.
- **The launcher always shows What's New and refines its version and update UX.** Each build now ships its own bundled
  release notes so freshly installed releases, offline starts, and copies with automatic update checks off display the
  full changelog immediately instead of an empty notice, with an accurate remaining-entry count. The title bar drops the
  dominant version pill in favor of a quiet single-line build and status footer below Play, actionable updates elevate
  to a full-width contextual banner above What's New, and Settings adds a **Check for updates** toggle
  ([the launcher](docs/first-run-setup.md)).
- **Group right-click move alignment.** Right-clicking the ground with multiple units selected now places the green
  move confirmation marker on the clicked spot rather than on the first unit's offset slot, and centers the group's
  formation on that click oriented along the travel direction with frontline ranks ahead of backline ranks.
- **Multiboard borders and cell margins now align cleanly.** Cell text clears the gold frame border on every edge,
  blank separator rows no longer widen narrow boards, and compact bordered frames such as the multiboard title strip
  and minimize button clamp oversized corners instead of pinching their edges.
- **Neutral shop and tavern shared vision.** Neutral Passive buildings with `Aneu`, `Ane2`, or `Aall` now share their
  sight radius with players who have an eligible patron inside activation range, revealing hero-selection taverns in
  custom maps such as Footmen Frenzy where selector wisps have zero sight.
- **Heroes now gain experience as expected in Footmen Frenzy and other Reforged custom maps.** Each region-enter
  filter and trigger condition dispatched synchronously by `CreateUnit` runs in its own error boundary like retail
  Warcraft III so an error in one trigger no longer skips later Hero-tracking triggers or aborts `CreateUnit`;
  `BlzGetAbilityStringLevelField`, `GetSpellAbility`, and `BlzGetUnitZ` are now implemented, trained units notify
  region-enter triggers on exit, and kill XP looks up each Hero owner's client by player number.

## 0.5.0 (2026-12-10)

A redesigned launcher with a custom icon and faster HiDPI startup, broad Warcraft III 1.29.2 gameplay and Fog of War
parity, ally resource trading, and Reforged-era custom map support. Saves from 0.4.1 no longer load.

- **A studio-grade launcher redesign and custom application icon.** The launcher now lets the live 3D Warcraft III scene
  breathe across the full window behind translucent obsidian glass cards, adds authentic Reign of Chaos and The Frozen
  Throne edition crests, a custom forged Open Work Work icon (title bar, taskbar, AppImage, Windows exe/installer, and
  Flatpak), a seamless glowing Play/Settings split button, sculpted rounded controls with smooth hover/press/edition
  animations, pill toggle switches in Settings, and framed news artwork that dissolves cleanly into the card
  ([the launcher](docs/first-run-setup.md)).
- **Faster launcher startup.** Opens the launcher window directly at its final size with no initial resize flash,
  loads only the active edition's skin assets once, defers game controller and audio device initialization until after
  the first frame presents, compiles unused in-game shaders lazily, and bakes TrueType glyph atlases lazily at their
  estimated size on the first pass.
- **HiDPI desktop scaling for the launcher.** Respects the desktop UI scale on high-DPI displays (matching the map
  editor) when sizing the launcher window, resize borders, minimum size, and rounded font sizes so text and controls
  stay crisp and readable instead of shrinking to half size.
- **Desktop launcher behavior polish.** Double-clicking the title bar toggles maximize/restore, the window enforces an
  800x450 minimum size, vsynced launcher windows run at native 60 fps instead of 30 fps, clicking outside Settings or
  Change Folder closes the dialog, `Shift+Tab`, `F5` and `Ctrl+Q` work across the launcher, hover highlights clear on
  pointer leave and focus loss, switching Warcraft III folders reloads the new install's skin archives live, and the
  status line tracks running game/editor instances and reports early launch errors immediately.
- **Linux desktop dock and taskbar icon.** Sets the window class and desktop-entry metadata on Linux and Flatpak so
  GNOME and KDE docks match the running window and display the Open Work Work icon instead of a generic gear.
- **Open Work Work works with RecompLauncher.** Pick your Warcraft III folder once and press Play; the edition is a
  setting on the game's page, saves are backed up, and settings and saves stay in the launcher's own folder for the
  game. Under RecompLauncher the game no longer updates itself: the launcher installs each release
  ([docs/recomplauncher.md](docs/recomplauncher.md)).
- **Release files name their version, and the Linux build runs on older systems.** Downloads are now called
  `Open-Work-Work-X.Y.Z-Setup.exe`, `Open-Work-Work-X.Y.Z-x86_64.AppImage` and so on, so you can tell which one you
  have; older copies still find and install them. The Linux files are built on Ubuntu 22.04 and start on any
  distribution with glibc 2.35 or newer ([docs/releasing.md](docs/releasing.md#the-linux-build)).
- **Fog of War matches Warcraft III 1.29.2 visuals, cliffs, and flying vision, and runs faster.** Flying units now see
  over trees and cliffs, ground units can no longer see uphill onto higher cliffs, explored fog uses Warcraft III's
  cool slate shading with `FogMaskEnable(false)` dark-mask support, and vision borders fade and smooth cleanly without
  blocky 64-unit edges. Cached occluded reveals and delta updates cut CPU, network, and VRAM overhead.
- **Game speed scales the simulation as in Warcraft III 1.29.2.** Slow (0.6x), Normal (0.8x), and Fast (1.0x)
  from the lobby slider and map scripts (`SetGameSpeed`, honoring `MAP_LOCK_SPEED`) now pace simulation ticks and
  client interpolation immediately.
- **Ally resource trading works in the F11 Allies dialog.** Players can stage and send gold or lumber to mutually
  allied players on Accept using the map's small and large trading increments, and maps that set `TradingIncSmall=0`
  in `war3mapMisc.txt` disable trading.
- **Heroes, passives, auras, and hero spells match Warcraft III 1.29.2.** Heroes take 70% damage from normal spells,
  keep Strength and aura regeneration by day and off Blight, preserve health/mana ratios when attributes change, retain
  `SetHeroStr`/`Agi`/`Int` and Robo-Goblin bonuses across level-ups, and spawn with full mana from Altars and Taverns.
  Bladestorm lets the Blademaster move while spinning and grants spell immunity, Big Bad Voodoo channels dynamically in
  its radius, Hex targets Heroes and kills illusions, Level 6 ultimates pierce Spell Immunity, Critical Strike, Shadow
  Strike, and Mana Burn show floating combat text, and passives, auras, and spells across all 24 race and tavern heroes
  match retail targeting, durations, and caps.
- **Unit abilities, status modifiers, and dispels match Warcraft III 1.29.2.** Creep Slam now applies its slow, Troll
  Berserk grants +20% movement speed, Frost Breath slows on attack, frost slow values read the game data's move and
  attack speed decreases, Ensnare and Web pierce Magic Immunity, Purge uses hero duration on heroes and spares friendly
  summons, Wisp Detonate spares timed-invulnerable units, and Priest Heal and Inner Fire autocast can target the caster.
- **Item orbs and Scroll of Town Portal match Warcraft III 1.29.2.** Orb of Corruption reduces target armor by 5, Orb
  of Fire splashes only its bonus fire damage (+5), melee heroes carrying orbs gain a ranged air attack, Orb of
  Lightning and Orb of Slow use separate unit, hero, and summon proc chances, and Scroll of Town Portal channels for
  5 seconds with channel invulnerability and retail arrival clustering.
- **Allies can use shared racial shops, racial shops stock immediately on completion, and charged items pawn proportionally.**
  Arcane Vaults, Voodoo Lounges, Tombs of Relics, and rooted Ancients of Wonders now share purchases and pawning with
  allies using the shop owner's tech tier, stay closed while under construction or uprooted, stock immediately on
  completion, respect hidden shop indicators, and scale pawn refunds by remaining charges.
- **Haunted and Entangled Gold Mines match retail 1.29.2 income scaling and collapse cleanly when depleted.** Haunted
  Gold Mine income now scales linearly with active Acolytes (2/4/6/8/10 gold per second), depleted Haunted and
  Entangled Gold Mines collapse along with their underlying Gold Mine, and gold-mining workers read their own harvest
  carry capacity.
- **Orc Burrow Battle Stations summons working Peons and attack speed matches retail 1.29.2.** Battle Stations calls
  working Peons as well as idle ones, Burrow attack cooldown scales as `cool / (1 + N)` (2.00s / 1.33s / 1.00s / 0.80s
  for 1–4 Peons), and Battle Stations and Stand Down dispatch to all selected Burrows.
- **Building and mechanical unit repair speed matches retail 1.29.2, and stopping a primary Human builder promotes a helper.**
  Repair time scaling now matches retail (fixing repairs that ran 2.25x too fast), and a remaining power-building
  Peasant takes over the free primary build slot when the initial builder leaves.
- **Undead Blight Growth spreads at retail speed and non-Undead buildings dispel Blight.** Fixed swapped Blight radius
  and interval fields that previously prevented Human, Orc, and Night Elf buildings from dispelling Blight and slowed
  Undead Blight Growth by 64x.
- **Vampiric Potion, Orb of Darkness, and carried or scripted Invulnerable work like retail.** Vampiric Potion and
  custom aliases grant timed bonus damage and life steal, Orb of Darkness marks targets before lethal blows and raises
  its authored minion on death, and Invulnerable toggles cleanly when picked up, dropped, or added and removed by
  script.
- **The LAN game list refreshes while open and drops cancelled games.** Open LAN lobbies re-query every two seconds,
  keep the selected game across refreshes, and drop hosts that stop answering after three missed replies so cancelled
  games disappear without reopening the list.
- **Online Maps and menu filter popups apply the chosen option.** Picking Sort or Players in Online Maps, Slots or
  Maps in Internet Games, or a Video, Graphics, Sound, or campaign difficulty popup now applies the chosen value
  instead of passing a literal `%u`, and the last row of a two-option popup is clickable.
- **Reforged 3.0.1 maps load their map info, players, teams, and unit placements cleanly.** Supports newer `war3map.w3i`
  (format 39) and `war3mapUnits.doo` (v13) files and bounds table counts so Reforged 3.0.1 maps such as Direct Strike
  6.5.13f load without runaway allocations.
- **Reforged `war3mapSkin` object overrides load custom unit art, names, and command-card layouts.** Reforged-era maps
  (1.32+) store custom unit names, models, icons, ability tooltips, hotkeys, and button positions in
  `war3mapSkin.w3u/w3a/w3t/w3h/w3q/w3b/w3d`; merging them with `war3map.w3*` restores custom unit art, portraits,
  names, and command-card layouts.
- **Missing custom HUD skin textures fall back to the stock race skin.** Custom and Reforged maps that reference
  unavailable `war3mapSkin.txt` HUD override art show the player's normal console skin instead of magenta
  missing-texture tiles.
- **Reforged `.flac` audio paths fall back to `.wav` and `.mp3` on 1.29.2 archives.** Sound effects and music
  referenced with Reforged `.flac` extensions in modern custom maps now resolve their matching 1.29.2 `.wav` and
  `.mp3` tracks instead of failing to load.
- **Custom maps can load `.toc`/`.fdf` UI templates and manage Reforged frame hierarchies.** Adds `BlzLoadTOCFile` and
  a server-side Reforged `framehandle` registry so custom maps can create, query, configure, and destroy
  `BlzCreateFrame*` and `BlzGetOriginFrame` hierarchies with real geometry and property state.
- **Maps can swap the live minimap background texture with `BlzChangeMinimapTerrainTex`.** Maps that place lobby
  artwork in `war3mapMap.blp` and switch to a terrain minimap at game start (such as Tower Survivors v3.3) now display
  the swapped minimap image under fog of war, unit markers, and the camera box instead of aborting initialization.
- **Synchronous damage events and `BlzSetEventDamage` work like retail.** Pre-mitigation (`EVENT_UNIT_DAMAGING`,
  `EVENT_PLAYER_UNIT_DAMAGING`) and post-mitigation (`EVENT_PLAYER_UNIT_DAMAGED`) triggers run synchronously before HP
  is deducted, allowing custom damage engines (such as Tower Survivors v3.3) to scale, redirect, or block incoming hits
  and distinguish attacks from spell damage.
- **Custom damage engines can read and change event attack, damage, and weapon types.** Implements
  `BlzGet/SetEventAttackType`, `BlzGet/SetEventDamageType`, and `BlzGet/SetEventWeaponType` across `UnitDamageTarget`,
  `UnitDamagePoint`, and combat hits so custom damage engines (such as Direct Strike) can inspect and update damage
  types during damage triggers.
- **Reforged player sync events (`BlzSendSyncData`) synchronize per-player state across triggers.** Implements
  `BlzTriggerRegisterPlayerSyncEvent`, `BlzSendSyncData`, `BlzGetTriggerSyncPrefix`, and `BlzGetTriggerSyncData` so
  maps that synchronize per-player settings or custom UI state fire matching triggers with shared game state.
- **Reforged ability, item, projectile-speed, and frame natives keep maps such as Tower Survivors running.** Adds
  projectile speed (`UNIT_WEAPON_RF_ATTACK_PROJECTILE_SPEED`), `BlzGetAbilityPosX/Y`, `BlzGetAbilityExtendedTooltip`,
  `BlzGetAbilityIntegerLevelField`, `BlzGetItemAbility`, `BlzGetItemExtendedTooltip`, their setter and frame
  companions (`BlzSetAbility*LevelField`, `BlzSetAbilityExtendedTooltip`, `BlzSetItemExtendedTooltip`, `BlzFrameClick`,
  `BlzFrameGetWidth/Height`), and `BlzSetAbility*LevelFieldBJ` wrappers so Reforged-era maps run without
  unimplemented-native aborts.
- **Reforged bit, color, ability-field, group, and queued-order natives support maps such as Direct Strike.** Adds
  `BlzConvertColor`, `BlzBitAnd/Or/Xor`, `BlzGetAbilityManaCost`, `BlzGetAbilityResearch[Extended]Tooltip`,
  `BlzGetAbilityInteger/BooleanField`, `BlzGroupAdd/RemoveGroupFast`, `BlzQueue{Immediate,Point,Target}OrderById`, and
  `BlzSetItemName`/`BlzSetUnitSkin` for maps such as Direct Strike 6.5.13f.
- **Reforged client-dimension, frame, and input natives let maps such as Direct Strike initialize cleanly.** Registers
  `BlzGetLocalClientWidth/Height`, `BlzEnableUIAutoPosition`, `BlzFrameGetParent`, `BlzFrameSetModel`,
  `BlzFrameSetSpriteAnimate`, `BlzGetTriggerFrameEvent`, `BlzGetTriggerPlayerKey/MetaKey/IsKeyDown`, and
  `BlzGetTriggerPlayerMouseButton` so maps like Direct Strike 6.5.13f initialize without aborting.
- **Destructable-with-skin, ability-effect, ability-icon, and text-tag age natives support maps such as Battleships Crossfire.**
  Adds `BlzCreate[Dead]Destructable[Z]WithSkin`, `GetAbilityEffect`, `GetAbilityEffectById`, `SetTextTagAge`,
  `BlzGetAbilityIcon`, and `BlzUnitHideAbility` so maps such as Battleships Crossfire initialize and run their custom
  weapon effects and floating text tags without aborting.
- **Heroes and illusions honor Agility move-speed and illusion bonus constants.** Custom maps that grant
  movement speed per point of Agility (such as Footmen Frenzy) now speed up heroes within the map's speed clamps, and
  illusions inherit held attack, defense, attack-speed, and move-speed bonuses whenever `MiscGame.txt` or
  `war3mapMisc.txt` enables `AgiMoveBonus` or the `IllusionsGet*Bonus` flags.
- **Custom map upgrades resolve string-table effect codes and classes.** Maps such as Footmen Frenzy whose `war3map.w3q`
  stores upgrade effect codes or classes indirectly as `TRIGSTR_*` references in `war3map.wts` now apply every authored
  upgrade effect instead of silently dropping them, and global upgrade flags parse cleanly without load warnings.
- **Custom map units keep their edited default autocast ability and armor sound material.** World Editor stores both
  `udaa` and `uarm` as strings in `war3map.w3u`; they now bind cleanly instead of falling back to the base unit's
  values.
- **Attack-move units stay on their rally point in long multi-player games.** When many players issue movement orders
  in spawn maps such as Footmen Frenzy, attack-moving units waiting at a rally flag, walking to it, or resuming after a
  fight no longer wander off to another player's destination when the shared waypoint pool wraps.
- **Scripted fog-of-war reveals stay visible across the whole match.** Maps that create fog modifiers in a loop (such
  as Footmen Frenzy revealing the center arena for every player) no longer lose visibility on the next tick when
  `bj_lastCreatedFogModifier` is overwritten.
- **Maps that create hundreds of fog modifiers at startup no longer run out of slots.** Raised the concurrent fog
  modifier limit from 256 to 2048 so custom maps such as Direct Strike keep every per-player vision modifier active.
- **Enter-region triggers run synchronously during `CreateUnit`.** Matches retail Warcraft III so `UnitIndexer`-based
  custom maps (such as Direct Strike) assign `SetUnitUserData` before `CreateUnit` returns instead of leaving newly
  created units at index `0`.
- **Unwritten JASS primitive array elements read as zero or false.** Custom maps using linked lists in integer arrays
  (such as MoveSpeedX in Direct Strike) no longer spin to the op limit when reading empty slots.
- **Maps with unsupported Reforged models no longer crash on map unload or exit.** Rejected Reforged models are cleaned
  up safely instead of leaving an empty slot that crashed when leaving a match or quitting the game.

## 0.4.1 (2026-12-08)

Footmen Frenzy with a full house of computer players runs smoothly, and selecting, boxing and sharing units works
as in Warcraft III. Every player in a LAN game needs this same release.

- **The mouse stays in the game window while you play.** As in Warcraft III, the pointer can no longer slip onto a
  second monitor during a game, so pushing it against the screen edge always scrolls the camera. The game menu (F10),
  the victory or defeat dialog, the console and switching away with Alt+Tab let it go.
- **A drag box no longer selects units you don't control.** A box over allied, enemy or neutral units selects one of
  them to look at, as in Warcraft III, instead of the whole group; Shift-click adds your own units to the selection
  or takes them out, and an enemy or ally never joins your group. See docs/games/warcraft-3/selection-rules.md.
- **A drag box over buildings selects one type of building, as in Warcraft III.** A box over a Barracks and a Farm
  selects the Barracks (the first one hit); Shift-dragging adds buildings of the selected building's type. Recalling
  a control group of mixed buildings still selects all of them.
- **Selection and hover rings take Warcraft III's own green, yellow and red.** The circle under the pointer and around
  selected units now uses the game's selection colours, the hover ring at half strength, and the cursor turns green
  over a shared-control ally's units, which you can command, instead of yellow.
- **Shared control works the right way round.** When a player shares units with an ally (Share Units in the Allies
  dialog, or a map's trigger), the ally can now command and group-select them and sees them in green; before, the
  sharing player got control of the ally's units instead. Team Resources and spending an ally's gold under full
  shared control follow the same rule.
- **Units walk around friendly units instead of wiggling.** A unit blocked by standing allies picks one side and
  goes round them, turning smoothly along the group; before, it stepped left and right in front of them and its
  facing jerked back and forth every step, as attack-moving spawns did in Footmen Frenzy.
- **A map's own abilities show with their own icons and tooltips.** A custom ability, such as Footmen Frenzy's
  Summon Skeletons, had no icon and was missing from its Hero's command card; it now shows with the name, tooltips,
  hotkey and button the map gives it, and its base ability's wherever the map leaves them alone.
- **A building a map marks as a revive building revives Heroes.** Footmen Frenzy's Barracks offers Revive Hero
  again: a map's number and yes/no edits to text fields of its units (Revive, Requirements count, looping sound
  fades, special) and destructables (texture) used to be dropped while the map loaded.
- **Footmen Frenzy's Barracks takes a rally point.** A right-click on the ground with it selected places the rally
  flag, and the units the map spawns walk there. The Barracks has its rally point because it revives Heroes, and the
  map's Revive flag used to be dropped while the map loaded.
  Some spawns still stay at the house now and then ([#318](https://github.com/saschb2b/open-work-work/issues/318)).
- **Units you cannot see no longer hang frozen on the map.** A unit the map placed that was invisible to you from the
  start, such as Footmen Frenzy's Spirit Hawks over the center, was drawn standing still in mid-air all game.
- **Games with many computer players stutter less.** Every spell a computer player cast made the game build an
  interface update for nobody and log that it could not be delivered, about 9 ms each on Windows. With eight computer
  heroes in Footmen Frenzy, units hitched every second while the frame rate and the music carried on.
- **The game no longer hitches on Windows when it writes to its log.** Every line in the log cost the game a pause
  while it was written, one character at a time; a warning repeated every game tick made units stutter. The log is
  now written in blocks, at most a tenth of a second behind, and what the game wrote before a crash still reaches
  the file.
- **Maps whose computer players search for units all the time stutter less.** Footmen Frenzy with eight computer
  players is one; a script error inside such a search no longer leaks memory.
- **Maps that react to many events stutter less.** Footmen Frenzy with eight computer players is one. A script error
  in a trigger condition is now reported instead of lost, and a script thread a condition starts no longer goes
  missing.
- **Footmen Frenzy no longer freezes or loses buildings' research after a team is defeated.** A map script that keeps
  removing a unit it already removed, as Footmen Frenzy does with a defeated team's shops every five seconds, now
  leaves alone whatever took that unit's place: other players' units, items and queued research stay, and the game no
  longer hangs when the next research is queued.
- **Buying a Hero no longer freezes maps whose buildings upgrade into one another.** In Footmen Frenzy, the game hung
  after the first Hero purchase while the Tavern checked whether you had a Keep for the next Hero. That check is now
  instant, however many units you own.
- **A map script that keeps a removed unit in a hashtable no longer reaches the unit that took its place.** Loading
  a removed unit, item or destructable back from a hashtable gives the removed object, as in Warcraft III 1.29.2, so
  removing or moving it again leaves alone the unit created after it, also after a save is loaded.
- **The launcher opens as a window, not over the whole screen.** With the game's display on Borderless (the
  default), the launcher filled the screen; it now opens at 1280 by 720 in the middle of it (smaller on a small
  screen) whatever the game's display is, and its maximise button still fills the screen.

## 0.4.0 (2026-12-08)

Internet play, computer opponents that use their spells and their whole economy, fights that turn, miss and call
for help as in Warcraft III, and enhanced lighting, water and sound. Every player in a LAN game needs this same
release, and saves from 0.3.0 no longer load.

- **Internet play in the released game.** The Linux and Windows downloads carry Epic Online Services, so the main
  menu's Battle.net button lists, hosts and joins internet games instead of saying that internet play needs an
  EOS-enabled build. No Epic account is needed ([docs/releasing.md](docs/releasing.md#internet-play)).
- **A better Internet game list.** Battle.net opens a list of its own with Players, Game, Host and Age columns that
  a click on a title sorts, a search box for the game, map or host, Open Games and Maps I Have filters, and the
  selected game's map, description, players, age and whether you have its map. Games whose map downloads when you
  join are blue, games you cannot join for their map are orange, the list refreshes itself, and a guest's lobby says
  whether the connection to the host is direct or relayed ([docs/internet-game-list.md](docs/internet-game-list.md)).
- **Internet games download a missing map from the host.** Joining an internet game no longer needs the map
  installed: as in a LAN game, the map downloads from the host while the lobby shows the progress, and the host can
  start once every player has it. A different version of the same map is still refused.
- **Much smaller downloads.** The Linux and Windows releases bring their own minimal FFmpeg, built only for the
  game's movies, music and map previews, instead of the distribution's full one: the Linux download shrinks from
  69 MB to 15 MB. It is LGPL-licensed, and each release carries its source ([docs/releasing.md](docs/releasing.md#ffmpeg)).
- **An end-user license.** Every download now includes `licenses/EULA.txt`, which covers the game data, Epic Online
  Services and what internet play sends to Epic; the Windows installer shows it before installing.
- **Computer players upgrade their buildings.** The AI now turns its Town Hall into a Keep and a Castle (Stronghold
  and Fortress, Halls of the Dead and Black Citadel, Tree of Ages and Eternity) and its Watch Towers and Ziggurats
  into their upgraded towers, as in Warcraft III; before, it stayed on tier 1 for the whole game.
- **Computer players and creeps cast their area spells.** A Centaur Khan stomps, creeps clap and breathe fire, an
  enemy Tauren Chieftain sends Shockwave and War Stomp, a Dreadlord his Carrion Swarm and a Blood Mage Flame Strike,
  once two enemies or one hero are in reach; ground spells are not spent on flyers. Channelled spells such as
  Blizzard and wards are not cast yet
  ([spells cast by computer players and creeps](docs/games/warcraft-3/ai-spell-casting.md)).
- **Computer players and creeps cast their single-target spells.** An enemy Mountain King throws Storm Bolt, Raiders
  ensnare, golems hurl boulders and creep casters hex, burn mana and entangle the unit they are fighting, where they
  used to only attack; a stunned unit is not stunned again and the caster keeps its target. Area spells, heals and
  summons are not cast yet ([spells cast by computer players and creeps](docs/games/warcraft-3/ai-spell-casting.md)).
- **Computer players and creeps heal, buff and summon.** In a fight an enemy Paladin now heals a wounded friend with
  Holy Light, an Archmage summons his Water Elemental, a Far Seer his wolves and a Blademaster his Mirror Images;
  creep shamans rejuvenate their camp, Priests and creeps dispel buffs, and heroes raise Divine Shield or Wind Walk
  when their life runs low. Channelled spells, wards and transforms are not cast yet
  ([spells cast by computer players and creeps](docs/games/warcraft-3/ai-spell-casting.md)).
- **Computer players and creeps channel their storms, place wards and open with a spell.** An enemy Archmage now
  calls down Blizzard and keeps it up while he is hit, a Lich his Death and Decay, a Priestess of the Moon her
  Starfall, a Keeper of the Grove Tranquility when his army is hurt; Witch Doctors drop a Healing Ward among the
  wounded and a Stasis Trap at their target, Shadow Hunters a Serpent Ward, Shamans Purge an enemy's buffs, Blood
  Mages Banish and creeps use Finger of Death and Drain Life. A Mountain King throws his Storm Bolt from cast range instead of walking up first.
  Any channelling unit, a player's hero included, no longer strikes back at the first hit and loses its channel
  ([spells cast by computer players and creeps](docs/games/warcraft-3/ai-spell-casting.md)).
- **Computer players and creeps heal up between fights.** After a battle a computer's Paladin, Shadow Hunter and
  Keeper heal their wounded army and a creep camp's healer rejuvenates its camp, where before they stood beside the
  wounded until the next fight. Computer heroes also use their Healing Salves, Clarity Potions, Replenishment potions
  and scrolls once no enemy is near, and read a Scroll of Healing or Mana over a wounded group.
- **Undead and Night Elf computer players gather gold and lumber.** Their Acolytes now work the Haunted Gold Mine,
  Ghouls outside the attack wave chop wood, and Wisps enter the Entangled Gold Mine and attach to trees; before,
  these computers played on their starting resources.
- **Computer players take a second gold mine.** An Undead computer now haunts a free mine with an Acolyte and builds
  a Necropolis beside it, a Night Elf computer plants a Tree of Life by one and entangles it, and both send their
  workers there. Before, no computer player expanded at all, the Human and Orc ones included.
- **Computer heroes use their potions and Town Portal scrolls.** A computer player's hero now drinks its healing
  potion when it is badly hurt and its mana potion when it runs dry, and a hero that flees far from home reads its
  Scroll of Town Portal instead of walking back through the enemy; before, it picked up and bought items and died
  with them unused. A hero with six items also still picks up tomes.
- **Computer players revive their heroes.** When a computer player's hero dies, it is now revived at the altar for
  the revival price, as in Warcraft III; before, the hero was gone for the rest of a melee game, and a campaign
  enemy trained a new level 1 hero in its place.
- **Computer Night Elves field Hippogryph Riders.** The AI now mounts its Archers on its Hippogryphs when a script asks
  for riders, as in Warcraft III, so the rider waves of the orc campaign's Night Elf bases (The Hunter of Shadows and
  the chapter before it) arrive with riders. Before, no rider was ever made and those waves left without them.
- **Campaign computer players no longer stop at an AI command the engine did not know.** The Fel Orc bases of
  "Lord of Outland", Illidan's base in the Undead finale of The Frozen Throne and the Undead base of the Night Elf
  mission "Twilight of the Gods" called `SuicidePlayerUnits`, `AttackMoveXY`, `GetBuilding` or `Unsummon`, and their
  whole AI stopped there: no more production, defence or attack waves. These and `CreepsOnMap` now work, and the
  debug natives of `common.ai` are accepted (docs/games/warcraft-3/player-ai-campaign-natives.md).
- **Computer players rebuild a destroyed town hall.** A computer that lost its hall now puts a new one up at the
  same place and goes on building, training and gathering there; before, it kept its workers and gold and built
  nothing for the rest of the game.
- **Computer players no longer stall their build order on one thing that has to wait.** When a hero waited for its
  altar, a hall was busy or a second building had to wait for the first to be placed, the computer skipped
  everything further down its build order until that one thing could start. It now keeps training and building
  the rest with the money left over, as Warcraft III's own scripts expect.
- **Units turn to face a target before they attack it.** A unit ordered onto, or noticing, an enemy behind it swung
  or fired at once while its model was still turning. Now it turns first and attacks once it faces the target within
  the game files' `AttackHalfAngle` (0.5 radians), as in Warcraft III, which is what makes running past or around a
  unit cost it time. Towers and wards never turn and still attack in every direction.
- **Creep casters start with their autocast spell switched on.** Kobold Geomancers slow, Ogre Magi bloodlust, troll
  priests heal and 44 other units cast their default spell by themselves again; a Shaman trained before Shaman Master
  Training gets Bloodlust autocast when the research completes, and an illusion no longer autocasts
  ([autocast](docs/games/warcraft-3/autocast.md#default-active-ability)).
- **Necromancers raise skeletons and Moon Wells replenish by themselves.** Raise Dead and the Moon Well's Replenish
  Mana and Life start with autocast switched on, as in Warcraft III, so a computer player's Necromancers and wells
  use them too; right-click the button to switch it off
  ([autocast](docs/games/warcraft-3/autocast.md#on-without-an-auto-cell)).
- **Casters use their autocast spell in the middle of a fight and on attack-move.** Priests heal, Sorceresses slow,
  Shamans bloodlust and creep casters cast between their attacks instead of only while standing idle, so computer
  armies and creep camps use their spells too; a caster keeps its target and its attack-move through the cast
  ([autocast](docs/games/warcraft-3/autocast.md#in-an-attack-and-on-attack-move)).
- **Abolish Magic, Frost Armor and Parasite can be set to autocast, and Quilbeasts frenzy themselves.** Dryads dispel
  by themselves again (a debuff off an ally, a buff off an enemy, damage to an enemy summon), the Lich's Frost Armor
  (Autocast) and the creep casters armor their side, Naga Sirens, Summoners and Eredar Diabolists infect enemies, and each of
  these units starts with it switched on as in Warcraft III. Abolish Magic is cast on one unit instead of a point,
  and Frenzy can only be cast on the Quilbeast itself
  ([autocast](docs/games/warcraft-3/autocast.md#abolish-magic-frost-armor-parasite-and-frenzy)).
- **Autocast no longer casts a buff again on a unit that already has it.** A Sorceress slows each enemy once and
  moves on to the next one instead of spending her mana on the nearest; Inner Fire, Curse, Faerie Fire, Web,
  Frenzy and the creep versions do the same, and so do a map's own abilities with a buff of their own
  ([autocast](docs/games/warcraft-3/autocast.md#not-on-a-unit-that-has-the-buff)).
- **Abolish Magic dispels every buff of the wrong side, not only the few that were classified.** A Dryad, by hand or
  by autocast, now takes Entangling Roots, Sleep, Drunken Haze and the other debuffs off your units and Frenzy,
  Invisibility and the other buffs off the enemy; before, most buffs stayed on. Each buff's side comes from the
  target lists of the abilities that apply it (`docs/games/warcraft-3/dispel-magic.md`).
- **Creep camps attack from 200, as in Warcraft III.** A melee map sets each of its creeps to the camp range of 200,
  but that was ignored and camps attacked from 500 or 600: walking past at a distance pulled them. A camp now leaves
  you alone until you come close, and still answers when it is attacked from further away.
- **Creeps keep fighting after a kill.** A creep that killed one of your units, or lost it to invisibility or a
  transport, walked back to its camp and ignored everything hitting it on the way. It now turns on the next enemy
  near it or still attacking its camp, and goes home only when nobody is left or the fight has led it too far.
- **Hitting a creep on its way back to camp turns it around, as in Warcraft III.** A creep that gave up a chase
  ignored every attack until it was home, so each leash gave you free hits for the whole walk back. Now an attack
  inside its 1000 leash brings it back into the fight, with its camp; beyond that it still goes home.
- **A creep leaves a target it cannot reach for one it can, as in Warcraft III.** A creep chased the first unit it
  attacked for as long as its camp leash allowed, so pulling one hurt unit back held it while the rest of your army hit
  it unanswered. Now it turns on a unit attacking it, or a clearly closer enemy, when its target runs out of reach.
- **In the map editor, the Doodad palette opens on Trees/Destructibles and offers every tileset's doodads.** The
  category shown first is the one World Editor's data names instead of Props, and a new drop-down above it lists
  the tilesets, the map's own chosen: pick another to place its trees, rocks and props in your map
  ([the Doodad palette's first category and its tileset list](docs/editor/doodad-palette.md)).
- **Editor: tooltips stay inside the window and Map Properties' tabs show their whole names.** The tooltip of a
  palette button at the window's right edge showed one letter, and "Größe und Kameragrenzen" was cut and ran into
  the next tab ([texts that fit](docs/editor/fit.md)).
- **The map editor has a Trigger Editor.** F4 shows a map's categories and triggers as a tree, each trigger's events,
  conditions and actions in words, the variables, the custom script code and custom-text triggers with their JASS.
  Triggers and categories can be made, renamed, moved, deleted and switched on and off, all undoable, and a map's own
  code written into the custom script section or a custom-text trigger is in `war3map.j` after a save. Changing a
  trigger's events, conditions and actions comes next (docs/editor/triggers.md).
- **The map editor has Random Groups and Item Tables in its Advanced menu.** Build the groups that placed "random"
  units come from, with their positions, sets and chances, and the item tables that units and destructibles drop
  from; the map's script is rewritten with them on OK, and one undo takes the whole change back
  ([Random Groups and Item Tables](docs/editor/random-groups.md)).
- **The map editor shows water.** Lakes, rivers and the sea were invisible in the editor, which showed the sea floor
  and its shipwrecks where the minimap showed water; they now draw as in the game.
- **Editor: every player's start location stands on a spot of its own.** A new map shows player 1's start location,
  and a player turned on in Player Properties gets one beside the others instead of on top of player 1's, where a
  test of the map built the town halls into one another ([start locations](docs/editor/start-locations.md)).
- **The map editor's toolbar has the Selection Brush and the module buttons.** The Trigger Editor, Sound Editor,
  Object Editor and Import Manager open from the toolbar, the Selection Brush puts the brush down, the button of
  what is in use is marked, and P switches the pathing view ([toolbar](docs/editor/toolbar.md)).
- **The Object Editor's value dialog replaces the old value as you type and shows a number's limits.** The old
  value is selected when the dialog opens, the allowed range stands beside "Enter Number", and a number past it is
  corrected in the field before OK takes it instead of being cut without a sign (docs/editor/object-value.md).
- **Return and Tab work in the editor's dialogs.** Return presses OK from anywhere in a dialog (in a field of
  several lines it breaks the line), and Tab or Shift+Tab moves to the next or previous field with its text selected,
  so a new value is typed over the old one without the mouse (docs/editor/dialog-keys.md).
- **The map editor shows World Editor's click helpers.** Bird flocks, flowers, fires and circles of power get the
  small translucent box that makes them clickable, and View > Click Helpers hides the boxes
  ([Click helpers](docs/editor/click-helpers.md)).
- **The first hero of a melee game is free.** The game gave every player a hero token and never spent it, so the
  first hero cost 425 gold and 100 lumber, most of the starting gold, for you and for every computer player. A hero
  trained at an altar or hired at a Tavern now takes the token instead, its tooltip shows no price, and cancelling it
  gives the token back ([docs/games/warcraft-3/hero-tokens.md](docs/games/warcraft-3/hero-tokens.md)).
- **Options' Gameplay and Sound pages keep only settings that work.** Mouse Scroll and Keyboard Scroll now set
  separate camera speeds, Disable Mouse Scroll turns off edge scrolling, Subtitles hides cinematic dialogue text and
  Unit Responses mutes units' spoken replies. Rows that changed nothing (Enhanced Tooltips, Subgroup order, Formation
  toggle, Custom Keyboard Shortcuts, Save Replays, Chat Support, Ambient and Movement sounds, Sound Provider,
  Environmental Effects, 3D Positional Audio) are gone and the pages close up
  ([gameplay and sound options](docs/gameplay-and-sound-options.md)).
- **Modern Sound options.** Separate Master, Music, Sound Effects, Voice, Ambience and Interface volumes, an Audio Mode
  for quiet listening (Night), a choice of output device, Mono Audio and Sound in Background replace retail's switches
  for EAX, hardware 3D audio and the sound driver; loud moments bend instead of clipping harshly.
- **Ambient, doodad and movement sounds play.** Maps play their day and night ambience, fires and waterfalls their
  loops, and mounted and mechanical units their movement sounds.
- **Ranged attacks up a cliff miss a quarter of the time.** An Archer, a Rifleman or a tower shooting at a unit on
  higher ground misses 25% of its shots, and a Mortar Team's shell that misses still lands for half damage on the
  unit it was aimed at, as in Warcraft III 1.29.2. Melee and flying units are not affected, and a map's gameplay
  constants can change both numbers.
- **Wide screens show more of the map, and the console is never stretched.** On 16:9, 21:9 and 32:9 windows the
  4:3 console stays in the middle and the map shows beside it down to the bottom of the screen, instead of wall art
  or black bars. With older (1.2x) game files the console no longer stretches on a wide screen either.
- **The unit info panel shows the attacks research enables.** A selected Flying Machine shows its bombs as a second
  damage block after Flying Machine Bombs, and a Chimaera shows only its breath until Corrosive Breath adds the siege
  attack, as in Warcraft III; before, the panel kept the unit type's original attacks.
- **Selling an item to a shop works from twice as far, and a Hero that is too far away walks over.** Right-clicking
  an inventory item onto a shop sells it from 300 away, as in Warcraft III, where it used to need 150 and did nothing
  from farther off; now the Hero walks into range and sells. An item ordered dropped at a point is released from 100
  away instead of 150.
- **Map scripts can change how fast a unit turns.** `SetUnitTurnSpeed` had no effect and the turn speed getters
  returned 0, so cinematics that slow or speed up a unit's turning played at the normal speed and maps that tell
  buildings apart by their default turn speed (Skibi's Castle TD) never matched. `GetUnitDefaultMoveSpeed` now
  returns the unit type's speed instead of a speed a script had set.
- **Map scripts can make units use their items.** `UnitUseItem`, `UnitUseItemPoint` and `UnitUseItemTarget` now use
  the item as a click on its slot would, walking into range when needed; they did nothing before, so Monolith's
  computer ally never used its shard and the paladins of the Undead expansion's first mission never read their Town
  Portal scrolls.
- **Class-less random item drops use the old item levels.** A map script's `ChooseRandomItem` now picks by the
  item's unclassified (Reign of Chaos) level, so WarChasers' level 1 drops are the +1 tomes again and levels 9 and 10
  drop items instead of nothing ([random item natives](docs/games/warcraft-3/random-item-natives.md)).
- **Melee games follow the edition being played.** In The Frozen Throne the computer now also trains the Blood Mage,
  Shadow Hunter, Warden and Crypt Lord; in Reign of Chaos a melee game starts with 750 gold and 200 lumber instead of
  The Frozen Throne's 500 and 150, and a random hero is one of the edition's three.
- **Gryphon Riders throw their hammers, and Storm Hammers and Impaling Bolt pierce.** A Gryphon Rider's attack is a
  hammer that flies to its target instead of an instant hit from range. After Storm Hammers it goes on through the
  enemies up to 200 behind the target, and a Glaive Thrower's bolt does the same after Impaling Bolt, each unit
  pierced taking 20% less than the one before; both researches finished and changed nothing before.
- **Magic attacks no longer hurt spell-immune units.** Priests, Sorceresses, Necromancers, Banshees, Gryphon Riders,
  Chimaeras and Destroyers deal no damage to Dryads, Spell Breakers, Faerie Dragons, Destroyers or a unit under
  Avatar or Anti-magic Shell, and no longer pick them as targets, as in Warcraft III.
- **A missed attack says "miss".** When an attack misses through Evasion, Drunken Brawler, Drunken Haze, Curse or
  the high ground, the red "miss" of Warcraft III rises over the attacker for every player who can see it, in the
  color and for the time the game's own data gives it.
- **A missed splash attack lands at half damage on everyone it hits.** A Mortar Team, Glaive Thrower, splash missile
  or Storm Hammers shot that misses through Evasion, Drunken Haze, Curse or high ground now deals half
  damage to the unit it was aimed at and to every unit around it, as in Warcraft III; before, Evasion, Drunken Haze
  and Curse cancelled the whole shot, and a high-ground miss halved only the aimed unit while the units around it took
  everything. A map's `MissDamageReduction` sets the share.
- **Monster Lure draws creeps from 1750, five seconds after it is placed, as in Warcraft III.** The lure only reached
  camps within 600 and pulled them the moment it landed, and a creep that had further to walk turned around on the
  way. It now uses the item's own area and activation delay, and lured creeps stay at the ward until it is gone.
- **Your units come to each other's help.** A unit hit from beyond its neighbours' sight, such as a Footman
  shelled by a Mortar Team, used to fight back alone while the units beside it stood idle. Idle units of the same
  player within 600 (the game's Call For Help Range) now attack the attacker and return to their Stop position
  afterwards; units on Hold Position, under orders or at work are left alone. Computer players' units do the same.
- **Blizzard and Rain of Fire drop one wave per second.** A level 1 Blizzard now channels its six waves over six
  seconds instead of about twelve, so it deals its damage twice as fast, and the Pit Lord's Rain of Fire no longer
  rushes its waves out every half second; computers' and creeps' casts follow the same timing
  ([wave spell timing](docs/games/warcraft-3/wave-spell-timing.md)).
- **Death and Decay hurts everything in its area.** Like the original, it now damages your own and neutral units
  too, not only enemies; it pulses once a second whatever its building reduction, and buildings take the reduced
  damage.
- **Starfall and Tranquility no longer pulse once more as they end.** Tranquility heals 15 times in its 15 seconds
  and Starfall drops 20 waves in 30 seconds, one fewer than before.
- **Splash damage hits who Warcraft III says it hits.** Mortar Teams, Demolishers, Meat Wagons and Cannon Towers now
  damage a building beside the impact, a Chimaera's splash no longer hurts neighbouring buildings, a Frost Wyrm's
  breath reaches air units next to its ground target, and a dragon's flame also burns its owner's units standing beside
  the target. Each weapon's splash target list was ignored before.
- **Cancelling a structure upgrade returns 75% of its cost.** Stopping a Town Hall's upgrade to a Keep gives back
  240 gold and 157 lumber of the 320 and 210 it cost, as the game files set it. Before, the whole cost came back,
  so starting an upgrade was a free way to hide resources. A map's gameplay constants change the rate.
- **A map's cancel refund rates and Altar revival caps now apply.** Cancelling a building under construction, a unit
  in training, a research or a hero's revival gives back the share the map's gameplay constants set, and an Altar
  charges and takes no more than the map's maximum revive gold, lumber and time. Stock games refund as before: 75%
  of a construction, all of the rest; a map's expensive hero now revives for at most 700 gold in 150 seconds.
- **The Tavern revives dead heroes at once.** With a unit at a Tavern, each of your dead heroes is on its card: for
  twice an Altar's gold, and lumber on top (680 gold and 160 lumber for a level 5 Paladin), the hero is back
  immediately with half its life and no mana, as in Warcraft III; before, only an Altar could revive. The Altar's and
  the Tavern's revive buttons now show their price in the tooltip.
- **Thorns Aura, Spiked Carapace and Spiked Barricades hurt melee attackers only.** Riflemen and Flying Machines
  no longer lose life on every shot at a unit under a Keeper's Thorns Aura, a Crypt Lord with Spiked Carapace or
  an Orc building with Spiked Barricades, as in Warcraft III 1.29.2.
- **A lone hero levels faster once you have a Keep or a Castle.** As in Warcraft III since patch 1.13, a player
  with a single hero gains 15% more experience per kill with a tier 2 hall and 30% more with a tier 3 hall; the
  bonus ends with the second hero. Before, the hall made no difference.
- **Units turn as fast as in Warcraft III.** Every unit turned about three times too slowly: a Footman needed 0.6
  seconds to turn around instead of 0.2, a dragon or a battleship over three seconds instead of one. That made units
  slow to face a new direction when ordered to move and, since they turn before they attack, slow to hit anything
  behind them.
- **Buildings keep the space round a Town Hall clear, as in Warcraft III.** A Farm or any other building can no longer
  be placed flush against a Town Hall or a Gold Mine: the strip round them that units walk through stays unbuildable,
  so players and computer opponents always leave the workers a way round the hall
  ([placement](docs/games/warcraft-3/building-construction/unbuildable-footprint-texels.md)).
- **Hiring from a guarded neutral building provokes its guards.** Mercenaries, Goblin Laboratory units and Tavern
  heroes could be bought beside a sleeping or idle camp with no reaction. The creeps within 600 of the building now
  wake and attack the unit that bought, as the game's own data asks; buying an item still disturbs nobody
  ([docs/games/warcraft-3/neutral-creep-guard.md](docs/games/warcraft-3/neutral-creep-guard.md#neutral-building-sales)).
- **Building beside a sleeping creep camp wakes it.** A camp asleep at night slept on while a building went up
  next to it. The creeps within 600 of a newly started building now wake and attack it, by day or by night, while a
  creep put to sleep by the Dreadlord's Sleep stays asleep
  ([docs/games/warcraft-3/neutral-creep-guard.md](docs/games/warcraft-3/neutral-creep-guard.md#camp-assistance-and-target-eligibility)).
- **Movement speed stops at the limits of the game files.** A slowed unit no longer drops below 150 (a Footman under
  Slow walked at 108) and no unit runs faster than 400 (a Blademaster with Endurance Aura and Boots of Speed ran at
  494). Uprooted Ancients, critters and the Naga Sea Witch keep their own limits, a map's gameplay constants change
  them, and maps in the Reign of Chaos format keep the old minimum of 25.
- **Wind Walk, Potion and Scroll of Speed, and Frenzy give the speed the game files give.** A Blademaster in Wind
  Walk moves 10, 40 or 70% faster by level instead of 0.6%; a Potion of Speed adds 60% (a Peasant runs at 304) and a
  Scroll or Rune of Speed 200%, both stopping at the maximum speed, where they used to set the maximum outright
  even on a Slowed unit; Frenzy speeds a unit up by 25% instead of taking armor away
  ([movement speed bonuses](docs/games/warcraft-3/unit-stat-modifiers.md#which-field-holds-a-movement-speed-bonus)).
- **Ghoul Frenzy speeds up Ghouls' attacks, and Reinforced Defenses makes Burrows and Watch Towers Fortified.**
  Ghoul Frenzy gave Ghouls its movement speed but not the 25% attack rate, and Reinforced Defenses finished and left
  the buildings Heavy, so siege weapons dealt 1.00 times their damage instead of 1.50 and piercing attacks 1.00
  instead of 0.35. The armor icon in the info panel now shows the armor the unit has.
- **Flying Machine Bombs, Corrosive Breath and Impaling Bolt switch on the attack they research.** Flying Machines
  bomb ground units and buildings after Flying Machine Bombs, and Chimaeras use their siege attack on buildings after
  Corrosive Breath; before, both researches finished and changed nothing.
- **Upgraded War Drums, Glyph of Ultravision and Lumber Harvesting now do what they say.** Before, all three finished
  and changed nothing. Now a Kodo Beast's War Drums gives +20% damage instead of +10% after the upgrade, units listed
  for the Glyph see as far at night as by day, and Peasants carry 20 lumber per trip after Improved Lumber
  Harvesting and 30 after Advanced, up from 10.
- **The Hippogryph comes to the Archer, and custom maps' Mount Hippogryph copies work.** An Archer's Mount Hippogryph
  now calls its Hippogryph over, as in Warcraft III, instead of walking to it; and a map's own copy of Mount
  Hippogryph, Pick up Archer or Dismount, with its own unit types, can be used from the command card.
- **The Upgrade line of the damage and armor tooltips names the upgrade once.** A Footman's armor tooltip reads
  "Upgrade: Iron Plating - Level 0" instead of listing all three plating names.
- **The Move Speed word in a unit's armor tooltip shows how fast it moves now.** A Footman under Slow reads "Very
  Slow" and one under Endurance Aura "Fast", as in the original game; the tooltip used to show the unit's speed
  without its buffs, auras and items, so it said "Average" in both cases.
- **Upkeep and the food limit work with the retail game files.** Above 50 food your gold income drops to 70%
  (Low Upkeep) and above 80 to 40% (High Upkeep), and farms no longer raise the food limit past 100; Reign of Chaos
  uses its own 40 and 70 food levels and a limit of 90. Before, an army of any size kept its full income and the
  limit grew with every farm.
- **Enhanced lighting and water.** Options, Graphics has a Lighting row and a Water row; Classic keeps Warcraft III's
  look. Enhanced lighting lights every pixel, with cool blue-grey shade, sun-facing roofs and slopes brighter and the
  far sides of trees, buildings and units darker, so the scene reads as solid; sunlit grass loses its neon edge, pale
  stone and metal catch a soft sheen, rock shows its painted relief, smoke, dust and blood take the time of day instead
  of glowing at night, and distant fog turns into a smooth haze. Enhanced water mirrors the sky, sparkles in the sun,
  turns turquoise in the shallows and foams at the shore. The in-game Graphics page no longer crowds its first row
  against the title, and Texture Filter no longer runs into its menu.
- **Options has a Graphics page, and every video setting now does something.** Video offers a frame-rate limit,
  vertical sync, render scale and AMD FSR 1 upscaling beside Display, and the Gamma slider works; Graphics offers
  particle quality, unit shadows, FXAA anti-aliasing, anisotropic texture filtering and FSR 1 sharpening. Retail's
  Model Detail, Animation Quality, Texture Quality, Lights and Occlusion, which changed nothing, are gone
  ([video and graphics options](docs/video-and-graphics-options.md)).
- **The in-game Options dialog has the main menu's Video and Graphics settings.** Esc, Options now offers Gamma, FPS
  Limit, Vertical Sync, Render Scale and Upscaling on Video and a new Graphics page with Particles, Unit Shadows,
  Anti-aliasing, Texture Filtering and Sharpening, each applied at once; the retail Model Detail, Animation Quality,
  Texture Quality, Lights and Occlusion rows, which changed nothing, are gone. The main menu's Frame Rate Limit row is
  now called FPS Limit.
- **The in-game Options sliders have their track again.** Esc, Options: the Gamma slider on Video and the Sound
  Effects and Music volume sliders on Sound now draw their bordered track instead of a black bar.
- **Workers no longer get stuck returning gold to a hall walled in on one side.** When Farms stood in a row against a
  Town Hall, miners could walk in place beside them with their gold for the rest of the game; they now walk round to
  an open side of the hall. This stopped a Human computer player's gold income on Plunder Isle.
- **A Night Elf's starting Gold Mine looks entangled.** The Tree of Life's mine shows its roots from the first second
  of a melee game; before, it looked like a plain Gold Mine for the first minute while the roots slowly grew in.
- **A Night Elf start entangles its Gold Mine at every start location.** At Lost Temple's north start the Tree of
  Life was moved away from the mine at game start, the mine stayed a plain Gold Mine and a Night Elf computer there
  gathered lumber only; the tree now stands beside the mine as placed and the mine starts entangled.
- **Mana Burn cannot be ordered on a unit without mana.** The order is refused as in 1.29.2 instead of spending the
  caster's mana on nothing.
- **Local Area Network works again after a visit to Battle.net.** Opening Battle.net in a build without internet play
  left its "Internet play requires an EOS-enabled build." message on the LAN game list and kept Create Game disabled
  until the game was restarted. The LAN list now shows its own games label and Create Game every time.
- **Online Maps works after a game.** Opening the map browser again after playing a game no longer crashes the game,
  and its Sort and Players popups keep the choices made before.
- **The game quits when the system asks it to.** Logging out, shutting down or `kill` ended the launcher and the
  editor but left the game running, on the main menu as in a game, until the system forced it closed. It now quits as
  its close button does, and a LAN guest leaves the host's game properly.

## 0.3.0 (2026-12-07)

- **The launcher looks and sounds like Warcraft III.** It has its own title bar you can drag, with minimise, maximise
  and close, and a column of Warcraft III's art with the edition's animated logo, Reign of Chaos or The Frozen Throne
  (remembered) and a large blue Play with its settings attached. The news card shows What's New from the newest release
  over a loading-screen painting, in Friz Quadrata and the edition's gold or ice; the main-menu music plays quietly,
  every button clicks, and the peon greets you with "Work, work." Play reads Starting... while the game opens in its own
  window, and the launcher waits in the background. It works with mouse, keyboard or controller; **Start the game
  directly** in its settings, or `-play` once, skips it, and `-launcher` brings it back. Updates live here only, and a
  folder dropped on the window that is not a Warcraft III folder is refused.
- **The map editor comes with the game as a preview.** The launcher's **Editor** button, or `openwarcraft3 -editor
  [map]`, opens Open Work Work's own map editor in a window of its own, maximised and at your desktop's scale. Its
  menus, toolbar icons, dialogs and messages are World Editor's, read from your Warcraft III files in your install's
  language. It starts with a new map of World Editor's default size and tileset; open a map, edit it with undo and redo,
  save it (a map saved without changes stays the same byte for byte) and start it in the game with Ctrl+F9. Steam Deck
  Game Mode shows no Editor.
- **24 players, as in Warcraft III 1.29.** Maps made for 1.29 and later can fill all 24 player slots: the lobby scrolls
  through them with the mouse wheel and offers 24 colours, and players 13 to 24 own units, join teams and ally like
  everyone else. Older 12-player maps play as before, and their hostile creeps now wear the neutral colour instead of
  maroon.
- **The lobby lists players under their force names and scrolls with a scrollbar.** A map with its own forces (West
  against East, Players against Spawns) shows each force's name over its slots instead of one long list in which every
  row names its team, and a list longer than the screen gets the game's own scrollbar beside it: drag the knob, click
  the arrows or use the mouse wheel. Melee maps keep the plain list where each player picks a team.
- **Computer players can be Easy, Normal or Insane, and every player can take a handicap.** Custom Game's and the LAN
  lobby's name menu offers Computer (Easy), (Normal) and (Insane), and the handicap menu 100% down to 50%, as in 1.29.2.
  The computer then plays at that level, and a handicapped player's units have that share of their hit points.
- **A player left at Random race plays a real race.** In LAN and Custom Games the default race, Random, gave a player
  twelve sheep and no base on melee maps; it now becomes Human, Orc, Undead or Night Elf at the start, while the loading
  screen still shows Random.
- **Single Player has its profiles.** As in 1.29.2, Single Player first asks for a profile name when none is chosen;
  profiles can be created, selected and deleted, the chosen name shows at the top right, and clicking it opens the
  profile list again. Campaign progress and saved games are not kept per profile yet.
- **Blizzard's own maps carry the Blizzard seal, and only they do.** Custom Game and the LAN screens show the seal right
  of the map's name for the maps that came with the game. As in Warcraft III 1.29.2 it checks the map's signature
  against Blizzard's key, so a changed, renamed or forged copy of a Blizzard map shows none. The map size uses 1.29.2's
  nine sizes, so (2)BootyBay is "Extra Small", and the description's lines sit as close together as in 1.29.2.
- **Custom Game's player slots look and start as in 1.29.2.** The slot row has retail's columns and widths, with the
  handicap showing 100%. Your own slot shows your profile name as a plain field, and the map's other player slots start
  as Computer (Normal) instead of Open. Races start at Random unless the map fixes them, and the labels come from the
  game's own strings, so they follow its language.
- **Custom Game has its Advanced Options button.** Under the map description, between the panel's arrow ornaments, as in
  1.29.2; it shows the advanced options (lock teams, teams together, shared unit control, random races and hero,
  observers, visibility) in place of the map information, and Map Info brings that back. The options cannot be changed
  yet.
- **Custom Game's map information sits on its panel.** The right panel now turns to the map frame as in 1.29.2, and the
  map's name, preview, players, size, tileset and description line up inside it; the description wraps instead of
  running off the panel.
- **The display is set in the game.** Options, Video, Display offers a window of each size or Borderless; the launcher's
  settings no longer do. The launcher and the editor always open as normal windows.
- **The main menu shows the game's version.** Like Warcraft III 1.29.2, which prints its build number in the
  bottom-right corner of the main menu, Open Work Work now prints its own version there, in the same white lettering.
- **The map editor places units, buildings, heroes, items and start locations.** Layer > Units (U) opens World Editor's
  Unit palette with the map's players and the two neutrals, the races, Melee or Campaign, and the items by level and
  class, all from your Warcraft III files. A click on the map places the chosen one for the chosen player as World
  Editor 1.29.2 would, buildings on their grid, one start location per player; Ctrl+Z takes it back.
- **The map editor places doodads and destructables.** The Layer menu switches the palette to World Editor's Doodad
  palette: pick a category such as Trees/Destructibles, then an object from the map's tileset by name, and click the map
  to place it. Each one gets World Editor's variation, facing and scale, sits on the ground or floats on water and
  blocks the pathing under it; Place Random Variation and Random Scale under the list let you choose the variation
  yourself or keep the default size. Undo takes it back.
- **The map editor shows trees, doodads and units as their models.** Every placed tree, rock, building and unit stands
  on the map as it does in the game, with its variation, facing, size and team colour, and start locations look as they
  do in World Editor. You click a model to select it and drag it to move it. The object you're about to place shows
  under the pointer, and shadows change on screen as you edit.
- **The map editor shows where an object cannot be placed.** A building held into trees, a cliff or water, a unit on a
  wall or a doodad's wall on another wall turns red with its footprint on the ground and the blocked cells red, and a
  line reads "Cannot be placed here. Hold Shift to place it anyway." A click there places nothing; Shift-click places it
  all the same, as in World Editor. Choosing another player in the Unit palette keeps the chosen unit.
- **The map editor selects, moves, copies and nudges what is placed.** Drag a rectangle from bare ground, Shift-click to
  add or take out an object, or Edit > Select All (Ctrl+A); a white box stands over every selected object. Dragging one
  of them moves them all onto the ground at their new place, and Delete removes them all. Cut, Copy and Paste (Ctrl+X,
  Ctrl+C, Ctrl+V) make the pointer carry copies that every click puts down until Escape. The number pad nudges, turns
  and scales the selection as World Editor's Nudge Selection does, and Ctrl+Page Up and Ctrl+Page Down raise and lower a
  doodad. Each step is one Undo; pan with the right or middle button.
- **The map editor edits what is placed.** Double-click a unit, building, item, doodad or destructable, or use Edit >
  Edit Properties, and World Editor's Unit or Doodad Properties opens with its owner, facing, hit points, mana, hero
  level and attributes, gold, waygate, colour, variation and scale, laid out and worded from your Warcraft III files. OK
  is one edit Ctrl+Z takes back; Cancel changes nothing.
- **The map editor's view moves as World Editor's does, with a minimap and a grid.** The arrow keys pan (with Shift
  three times as fast), and dragging keeps the ground under the pointer at any zoom and angle. A minimap in the lower
  left shows what the view sees and moves the camera where you click. View > Grid draws lines every 512, 128 or 32
  units, the tiles outside the playable area are shaded and Camera Bounds outlines the camera's rectangle. Home (View
  Selection) brings the selection to the middle of the view, Ctrl+Shift+C (Snap to Game Camera) gives the view a game's
  starting camera, and zoomed all the way out the whole map is drawn.
- **The map editor raises and lowers the ground.** World Editor's terrain palette is in the editor, its brushes, shapes,
  sizes and icons read from your Warcraft III files: Raise, Lower, Plateau, Noise and Smooth paint the map's heights
  while the mouse button is held, and the terrain redraws as you paint, as smoothly on a 256x256 map as on a small one.
  One line outlines the ground a brush will change, and the status bar names the point under the pointer, its cliff
  level and the brush, and says why a stroke changes nothing. A stroke is one step of undo, doodads and units move up
  and down with the ground under them, and a saved map keeps the new heights.
- **The map editor paints ground tiles and blight.** The terrain palette's Apply Texture shows the map's own tiles, each
  with its texture's picture and name, and Blight. Painting a tile varies its look the way World Editor does, painting
  blight shows it on the ground at once, and the pathing follows both. Smooth evens the ground with the weights from
  World Editor's data, and with Shift held it uses that data's reverse weights. Raising land beside a cliff keeps the
  cliff's grass or dirt on its edge, and Advanced > Reset Texture Variations draws every tile's variation anew.
- **The map editor builds cliffs, ramps and water.** The terrain palette's Apply Cliff raises and lowers the ground by
  one or two cliff levels, digs shallow and deep water, and lays a ramp down a cliff. Cliff Type picks which of the
  map's cliffs a brush builds. Cliffs never jump more than two levels from one corner to the next, the water's surface
  and shore follow the level you started on, and units walk, swim or stop where the new pathing says.
- **The map editor changes a map's tileset.** The Advanced menu has World Editor's Modify Tileset: pick another tileset
  and the map's ground turns into that tileset's matching tiles and cliffs, or turn on a custom tileset to add, remove,
  reorder and swap in tiles from any tileset, up to 16. Replace Tiles and Replace Cliff Type move everything on one tile
  or cliff type to another. The viewport redraws the map with the new textures, the pathing follows, and undo takes it
  all back. Apply Texture also has Boundary and Remove Boundary, which close the ground to every unit.
- **The map editor resizes a map.** Scenario > Map Size and Camera Bounds with Modify Map Bounds checked adds or takes
  tiles at each side of the map: the terrain, pathing, shadows and camera bounds follow, everything placed stays where
  it is in the world, and what stands on ground the map loses goes with it. It is one step to undo.
- **The map editor keeps a map's pathing, shadows and minimap up to date.** Where you raise or lower the ground, build a
  cliff, or place, move or delete a doodad, the editor rebuilds the map's pathing (where units walk, build and swim) and
  bakes the shadows on the ground again the way World Editor 1.29.2 does, from the terrain, the models and your Warcraft
  III files' tables; Undo puts the old ones back. Saving a changed map draws its preview again with the icons for gold
  mines, neutral buildings and start locations, so Custom Game and the LAN screens show the new picture. A map you only
  open and save keeps its pathing, shadows and preview exactly.
- **The map editor makes new maps.** File > New Map (Ctrl+N) or the toolbar's first button opens World Editor's Create
  New Map dialog, laid out and worded from your Warcraft III files: width and height, tileset and tile, cliff level,
  water and a random height field. OK opens an untitled map with the Melee Initialization trigger that Save puts into
  your own Maps folder.
- **The map editor writes the map script from what you place.** Units, items, regions, cameras and sounds put into a map
  are in `war3map.j` after a save, as World Editor writes them, so a new map plays without a script of its own.
- **The map editor edits the map's script and checks it before saving.** Module > Trigger Editor (F4) shows the map's
  JASS with line numbers; Validate Map Triggers, Save and Test Map check it against your Warcraft III's `common.j` and
  `Blizzard.j`, list each error at its line in World Editor's Script Errors dialog, and save nothing until it compiles.
  A name Warcraft III reserves, such as `code` or `handle`, used for a variable or function is an error too, since such
  a map would not start there. Escape or F4 closes the window.
- **The editor decides whether a map is a melee map, as World Editor does.** A map that gets custom forces, custom units
  or object data, players' units, a script of its own or any other of World Editor's reasons is saved as a custom map,
  so the game takes its forces and its own game data; the status bar says "Melee Map: Yes" or "No" and names the reason
  when an edit ends it, and Undo brings it back.
- **The map editor has World Editor's Object Editor.** Module > Object Editor (F6) opens the Units, Items,
  Destructables, Doodads, Abilities, Buffs/Effects and Upgrades tabs with every field World Editor's data lists, by its
  World Editor name: change or reset a field, make, copy and delete custom objects, each undoable. Abilities and
  upgrades get their levels, and every level its own costs, cooldown, values, name, tooltip and icon (how much Holy
  Light heals at level 5). Custom units, abilities and upgrades made there play in the game, and a map's own upgrades
  now do in maps made with World Editor too.
- **The Object Editor shows raw data and finds objects.** View > Display Values As Raw Data (Ctrl+D) shows every object
  and field with its id and every value as the map stores it; Edit > Find (Ctrl+F) with Find Next and Find Previous
  jumps to the objects whose name, or in raw data id, holds a text. The Unit palette shows a map's custom unit or item
  with its own name and icon instead of its base's.
- **The Object Editor's dialogs say more.** A tooltip, name or description with colour codes shows under the dialog as
  the game draws it while you type. A number's dialog names the field's limits, such as (1 to 90000), and Shift+Enter or
  Edit > Modify Field Without Limits takes any number, as World Editor's Shift does. A new custom object's dialog shows
  the id it will get, such as h002, and takes another, refusing one that is taken. Changing a value no longer stutters,
  and every dialog moves by its title bar.
- **The editor sets up a map's players, forces and tech tree.** The Scenario menu's Player Properties, Force Properties,
  Techtree, Ability and Upgrade Properties and Ally Priorities open World Editor's Scenario dialog: give a slot a
  computer player, drag players into teams with allied victory and shared vision, take units, abilities or upgrade
  levels away, and set ally priorities. The map's script follows on OK, so the saved map plays as set up, and each OK is
  one step to undo.
- **The map editor edits a map's properties.** The Scenario menu opens World Editor's Map Properties dialog on its
  description, options, size and camera bounds, loading screen or prologue screen page. Change the name, author, texts,
  map flags, fog, weather, environments and game data set, or move the camera bounds with the arrows, and OK makes it
  one change that Undo takes back. The texts go into the map's string file as World Editor keeps them, so a saved map
  shows them in the game.
- **The map editor has World Editor's Gameplay Constants and Game Interface.** Advanced > Gameplay Constants lists every
  constant of the game by World Editor's name with its standard value; with "use custom gameplay constants" ticked a
  value is edited or reset, and the map keeps them. Advanced > Game Interface does the same for the interface's texts,
  icons, models and sounds. Each OK is one step that Undo takes back.
- **The map editor has World Editor's Import Manager and Sound Editor.** Module > Import Manager (F12) puts your own
  files into a map, changes their path, exports and removes them; Module > Sound Editor (F5) browses the game's sounds
  and music, plays them, and makes the map's sounds with their properties, which regions and triggers then play. Every
  step can be undone.
- **The map editor draws and edits regions and cameras.** Layer > Regions (R) and Cameras (C) open World Editor's Region
  and Camera palettes: drag out a region, move it, pull its sides, give it a name, colour, weather and ambient sound;
  make a camera from the view, drag it, or set its values with a live preview. A double click opens a region's or
  camera's properties. Each change is one Ctrl+Z, and new ones are named and coloured as World Editor 1.29.2 makes them.
- **The map editor keeps your maps safe and close at hand.** Before Save or Save As replaces a map, the file as it was
  is kept beside it as `<name>.bak`. The File menu lists the last eight maps, and Open lists them first, then your own
  maps, before the install's; it starts in the folder you last used, and typing part of a name and pressing Return opens
  the first match. Save As suggests the folder the last map went to. Escape closes an open menu and cancels a dialog,
  and Save As asks before it replaces a file.
- **A host who leaves the LAN lobby cancels the game.** Cancel and Escape in your own LAN lobby now end the game, so it
  leaves the LAN list, yours and everyone else's, where before it stayed listed with nobody hosting. Players who had
  joined are sent back to the LAN game list with a message that the game was canceled.
- **Ships fire their cannons in BattleShips.** A ship's weapons are cannon items, and none of them fired, so ships could
  not fight. Every carried cannon now fires on its own cooldown, and a cannon that counts double (two of the same
  Phoenix Fire in one item, as in BattleShips Crossfire) fires twice.
- **Wintermaul's waves start.** Maps that react when a player's gold, lumber or food "becomes" a value now do: in
  Wintermaul DV 4 the first level starts and each next level follows when the last creep of a wave is gone, where before
  no wave ever came.
- **Footmen Frenzy's armies march, and computer players attack.** New footmen walk to their base's rally point and the
  computer players of Footmen Frenzy 9.0 and 5.0 send their waves at the enemy bases, where both stood at home. Map
  triggers that pick town halls, workers, sappers, ancients or giants find them again, and computer players see Undead
  and Night Elf bases.
- **Tower defense builders show their towers.** A custom map's builder (Wintermaul, GREEN TD, Legion TD) had an empty
  command card, so no tower could be built; its towers and trained units now show with the map's icons, in the places
  the map puts them, and towers that would share a place move to a free one, as in Warcraft III.
- **Element TD's host gets a builder.** A map that asks whether a player is allied with itself now gets yes, as in
  Warcraft III; Element TD gave the first player no builder and declared them defeated as soon as the vote ended.
- **Legion TD no longer crashes three minutes in.** A unit a map removed that died or expired in the same moment could
  crash the game; Legion TD Mega hit it during its first level.
- **More custom maps run their scripts.** Legion TD Mega no longer stops reading its script at a stray byte order mark,
  Vampirism Fire no longer crashes, DotA's regions keep all their rectangles, and maps that ask for `IsUnitIdType`,
  multiboard titles, construction progress or trigger sync get an answer instead of an error.
- **DotA Allstars 6.61c and JDay keep their pre-1.24 tricks.** Maps made before patch 1.24 that turn a unit or group
  into a number and back get the same thing back, so DotA's triggers no longer stop and it runs several times faster.
- **Hero siege maps let you pick a hero.** Double-clicking one of X Hero Siege's heroes picks it, as in Warcraft III;
  before, the click did nothing because the heroes belong to another player. Map triggers that wait for a player to
  select a unit now see who clicked, and a second click on a selected unit counts.
- **Heroes and units keep the life, mana and armor a map gives them.** A map's own Hit Points and Mana for a hero, and
  its Armor for a unit, were read from the wrong column: BattleShips' ships sailed with 100 life instead of 200, and
  custom units kept the armor of the unit they were copied from.
- **A hero that reincarnates does not die for the map's triggers.** When Reincarnation or an Ankh brings a unit back,
  the map's death triggers stay silent, as in Warcraft III: BattleShips no longer counts a death and makes the ship
  invulnerable when its Ankh saves it. A death the unit does not come back from fires them as before.
- **Gold and lumber go up to 9,999,999, as in Warcraft III.** They used to stop at 65,535, so a hero siege's 50,000-gold
  reward was cut short and long games ran into the ceiling; mined gold at the top now stops there instead of wrapping
  round.
- **Maps can rename units and Heroes, and take research back.** A map's script that names a boss or its Heroes
  (`BlzSetUnitName`, `BlzSetHeroProperName`, umlauts included) now shows those names in the info panel, the hover name
  and the Hero bar, for that one unit only. A round reset that lowers research (`BlzDecPlayerTechResearched`) takes its
  bonuses away and offers it again at its price. Before, the map's start-up stopped at the first of these.
- **Intros and cinematics started from a timer reach every player.** A map that hides the interface, takes control and
  pans the camera from a timer or for all players (KGS TD's intro, `CinematicModeBJ` with all players) now does so on
  every player's screen; before, the interface stayed up, the camera stayed at the base and no speaker appeared. Camera
  and display queries in such code answer each player for their own screen.
- **Script dialogs show their whole title.** A dialog whose title has several lines (`|n`, as in KGS TD's shop, meta
  research and lane vote) or is long enough to wrap now shows every line above its first button and grows to fit,
  instead of hiding the second line behind the first button.
- **UltiFootsSE's kill board fills in.** Maps that set every cell of a multiboard at once (value, colour or icon) no
  longer stop their script there.
- **Multiboards take the sizes maps ask for.** DotA 6.78c's 29 x 21 stats board and Warlock's 31-column scoreboard fill
  every cell instead of stopping at 24 rows and 12 columns.
- **Maps can make as many leaderboards as they like.** Sheep Tag AI Kilroy 2.0 builds a new leaderboard on every rescue;
  after the 32nd its score board stopped updating. Each player now sees the newest board, as in 1.29.2.
- **Custom maps' weapon edits apply.** A map that gives a unit an attack, takes it away or changes its damage, range,
  cooldown or targets now gets that unit. Line Tower Wars 7's towers, built from the Farm, fire at the creeps, and its
  creeps, whose attacks the map turns off, walk the maze instead of breaking it.
- **Line Tower Wars sells towers.** Selling a tower in Line Tower War 25.1 removes the tower and refunds its price,
  instead of removing only the Sell button's unit. Maps that react when a building finishes training a unit now see the
  building as the unit that triggered it, as in Warcraft III.
- **Line Tower Wars: walling a lane off is checked.** The map's referee stops at a wall that closes a lane, breaks the
  towers and walks on, as the map's anti-wall trigger expects; two players over LAN see the same sends, income and
  lives.
- **Units whose attack names no target type fight again.** A map that lets a unit attack "enemies" without saying ground
  or air (Legion TD's King and its wave creeps) now has it attack every enemy, as on retail; before, leaked creeps stood
  next to the King and neither side struck.
- **Trigger damage respects attack and damage types.** Damage that map scripts deal, as tower defense, hero siege and
  BattleShips maps do, now goes through the armor table: pierce hurts small units more than fortified ones, armor
  reduces only normal damage, spell immunity stops magic damage, and banished units take no physical damage but extra
  magic damage. Before, every hit dealt its full amount.
- **Area damage from map scripts lands.** Spells and triggers that hit a spot on the ground (`UnitDamagePoint`), as
  Ultimate Footmen Frenzy's do, now damage every unit there, your own included as in Warcraft III, at once or after
  their delay. Before, the call did nothing.
- **Gloves of Haste, Boots of Speed and Mask of Death work.** Gloves make a hero attack faster and add up when carried
  twice; Boots add 60 movement speed once, however many pairs you carry; Mask of Death heals by half the damage a hit
  does, ranged or melee. Map shops' versions of these items (X Hero Siege sells several) work the same way, and books of
  permanent damage add to a hero's damage. Before, all of them did nothing.
- **Spyglasses widen sight and the Ankh of Reincarnation brings its hero back.** Items with a sight range bonus
  (BattleShips' spyglass) let their holder see farther while carried, and an Ankh revives the hero after its delay with
  the life and mana the item gives, used up at that death.
- **Sobi Mask works.** Carrying one makes a hero's mana come back half again as fast, and a second mask adds as much
  again. Maps' own versions of the mask (Burbenog TD sells one) work the same way. Before, it did nothing.
- **Wand of Illusion works, and illusions fight as weakly as in Warcraft III.** The wand makes an illusion of a friendly
  unit. Its illusions and the Blademaster's Mirror Images now deal no damage and take double, as their ability data
  says, and a dispel destroys them. Before, the wand did nothing and Mirror Images hit as hard as the hero.
- **A map's own items show their base item's icon and texts where the map leaves them unset.** BattleShips' Spyglass and
  Ankh showed a white button in the inventory; they now show the Goblin Night Scope's and the Ankh's icons.
- **Imbued Masonry and Glyph of Fortification raise buildings' hit points.** Their percent life bonus was ignored, so
  buildings kept their base life; X Hero Siege's castle now has the 19000 hit points its upgrades give it instead of
  10000.
- **Maps can stop a unit from using food and retune one unit's cooldown.** X Hero Siege 3.45's `-nofood` command frees
  the food a unit takes, and maps that give one unit its own cooldown for an ability (X Hero Siege F-Day's golems) see
  it on the next cast. Before, both stopped the script that called them.
- **Map scripts can buy from shops.** A map that sends creeps or buys items for a player by script, through the player's
  own shop or a neutral one with a unit of theirs in range, now gets them, as from the shop's button.
- **Maps see a cancelled unit.** When a player cancels a unit in a building's queue, map triggers waiting for that now
  run, with the building as the unit that triggered them and the cancelled unit's type, as in Warcraft III.
- **A Human builder without Repair places a foundation but does not build it, as in Warcraft III.** A custom builder of
  the Human race whose abilities hold Human Build but not Repair now leaves the foundation at its start and stands idle,
  so a map that builds here builds in retail too.
- **Everyone reads who was defeated.** When a custom map defeats a player, every player now reads "Name has been
  defeated." in their own language, where before only the defeated player saw it, with "%s" in place of the name.
- **Footmen Frenzy 9.0 gives Victory only to its winners.** In maps that drop players who left from their list of
  players, as Footmen Frenzy 9.0 does, the winning team stays in the game after its victory, so a player whose base fell
  no longer gets "Victory!" ten seconds later.
- **"All players" holds the players in the game.** Footmen Frenzy no longer gives barracks to empty slots and the
  neutral players, and Footmen Frenzy 9.0 keeps its hero taverns. Maps that loop over all players now reach the players
  who joined, and also those who have since left, as in Warcraft III.
- **Crowded spawns land where Warcraft III puts them.** When a map creates or moves a unit onto a taken spot, the unit
  now goes to the same free spot as in Warcraft III, searched up to about 1000 units away instead of about 540, so waves
  in a full Footmen Frenzy base spread out as they do there.
- **Long custom-map scripts keep up.** Legend of the Dragon gets past its start instead of stalling there, its Heroes
  keep the levels the map gives them, and the thousands of events Dark Deeds, JDay and Legend raise at once all reach
  their triggers instead of being dropped.
- **Scripts that remember the local player show each player their own messages.** Vampirism Fire's tips, vote messages
  and timed notices, and DotA's per-player colours, now reach the right player, and a local-player check with an `else`
  sends everyone else down the other branch.
- **Maps can wall off and open ground by script.** Castle Fight builds the walls along its lanes again, and maps that
  ask whether a point can be walked on (DotA) get the answer Warcraft III gives. The walls stay after loading a save.
- **Custom maps' buildings keep their footprint, and "no model" means no model.** Buildings whose pathing texture a map
  names `.blp` (Footman War, TreeTag) block the ground again, read from the `.tga` the game ships, as in Warcraft III.
  Dummy units and effects a map gives no model (`none`, `_`, `.mdl`) show nothing without a warning in the log, and a
  script's invisible effect stays until the map destroys it.
- **Custom maps' imported sounds play.** A sound plays whatever its file is named: MP3s saved as `.wav`, and WAV files
  holding MP3 audio (Castle Fight's alarm, Run Kitty Run's music), are read by what is inside them. Maps with hundreds
  of sounds, such as Legion TD Mega and Bleach vs One Piece, no longer go silent after the first 512.
- **Blight shows on the largest maps.** On maps bigger than 256x256 tiles, such as Gaias Retaliation (480x256), the game
  now shows the Blight and no longer drops the unit updates that arrived along with it.
- **Maps with an empty minimap picture keep a clean minimap.** Maps such as Uther Party ship an empty minimap image next
  to their own preview picture; the game's minimap no longer shows the missing-texture pattern for it, and the map
  browser hides a preview the map asks to hide, as Custom Game and the LAN screens already did.
- **Roundabout's start locations and gold mines appear.** The melee map (4)Roundabout placed only the first 2 of its 144
  units: its gold mines, start locations and the rest were missing. Every unit is placed now, as in any map that marks
  its units the same way.
- **Game messages stack and fade as in Warcraft III.** A new message joins the bottom of the list and pushes the older
  ones up, and each line fades out over three seconds when its own time runs out; one line used to replace the last, so
  "*Player* has been defeated!" vanished when "Game Victory in 60 seconds!" followed it. The lines sit where Warcraft
  III puts them, at its size and spacing with its black shadow, up to 16 lines, and last as long as there.
- **The minimap, its buttons and the console look like Warcraft III's own.** The minimap's camera outline is a rectangle
  with no grey frame around the map, unexplored ground is black and explored ground stays dimly visible under the fog.
  The buttons beside it are drawn in your race's art with their tooltips: Signal starts a minimap signal, Ally Color
  Mode (Alt-A) cycles the ally colours and Creep Display (Alt-R) hides or shows the creep camps; Terrain and Formation
  Movement show their state greyed. The idle-worker button sits above the console with its count in a small box, the
  inventory shows the race emblem with nothing selected, and Quests and Allies are greyed out where they have nothing to
  show.
- **The minimap shows every gold mine, neutral building and creep camp from the start.** Mines and neutral buildings
  show across the whole map before you explore it, as in Warcraft III, and each creep camp is one circle coloured by its
  difficulty (green, orange or red) that goes away once the camp is cleared.
- **Ramps meet cliffs as in 1.29.2.** The terrain picks each ramp's side piece by Warcraft III's own rule, so a ramp
  that runs beside a deeper drop draws a cliff instead of a black hole: BattleShips Allstars had one next to a player's
  ship. The stock maps' ramps look as before.
- **A tree you send a worker to blinks, as in Warcraft III.** Right-clicking a tree now darkens it twice towards
  Warcraft III's target gold and flashes its circle, and a right-clicked item flashes its circle, like a right-clicked
  unit. The flash takes Warcraft III's own timing, a little longer than before.
- **Multiboards sit in the top-right corner, with retail's title bar and minimize button.** A map's scoreboard (as in
  BattleShips) now hangs from the screen's top-right corner under the resource bar on 4:3 and widescreen alike, with the
  stock title strip, backdrop and arrow button; the button folds the board to its title and back, and columns follow the
  map's widths. Team Resources uses the same board.
- **A worker's tree chop is no longer shown as a second attack.** A selected Peasant, Peon, Ghoul or other worker showed
  a second "Damage: 1 - 1" beside its attack, and siege units a copy of their attack against buildings; the info panel
  now shows their one attack as Warcraft III does. Gryphon Riders, dragons and other units with a real second attack
  keep both.
- **The console's centre sits level again.** With a unit without inventory selected, the lion head and emblem between
  the info panel and the command card stood higher than the wall around them, with a step at the info panel's arch; they
  now line up with the wall as in Warcraft III, and the console covers no more of the battlefield there.
- **The menus keep their 4:3 picture on wide screens.** On a 16:9 or wider screen the menus are shown as in Warcraft III
  1.29.2: the 4:3 picture in the middle with black at the sides, instead of the panels and chains stretching to the
  edges of the screen. The game itself still uses the whole width.
- **Map previews fill their frame.** The bars above and below a wide map's preview are black, as in Warcraft III 1.29.2,
  instead of showing the panel through them, and on Custom Game the preview sits where 1.29.2 puts it. The LAN screens,
  the loading screen and the minimap in game show the black bars too.
- **Map previews show gold mines, neutral buildings and start locations.** Custom Game, the LAN screens and the map
  browser draw them on the map's preview as 1.29.2 does, with each start location as an X in its player's colour; the
  loading screen draws the same X instead of a Circle of Power.
- **The title screen's sea reaches the bottom of the screen.** On The Frozen Throne's main menu a strip of the waves
  left the bottom edge uncovered at some resolutions, such as 2560x1440. Menu backgrounds, campaign backdrops and unit
  portraits now frame their cameras as Warcraft III 1.29.2 does.
- **Shallow water along cliffs no longer shows dark squares.** The ground under shallow water beside a cliff darkened in
  hard-edged, tile-sized blocks, plainest in the fog of war; it now darkens smoothly with depth like the ground around
  it.
- **Building shadows start at the building again.** With Unit Shadows on Classic, the ground a building stands on (the
  Town Hall's stone ring, the gold mine's dirt) covered the part of its shadow that lay there. A Town Hall's shadow
  began some way off, a gold mine had none and sat in a bright ring, and workers on that ground lost theirs. Shadows lie
  on that ground now.
- **Workers enter a Gold Mine from whichever side they reach it.** A worker that came to the mine past its side could
  stop just short of it and walk to and fro there for good; on Booty Bay, Adrenaline, Dragon Mountain, Drywater Gulch,
  Gnoll Wood and Deathrose one of the five starting Peasants of a base never mined.
- **Workers ordered somewhere they cannot reach walk to the nearest point they can.** A Peasant clicked onto a place
  closed off by trees or cliffs far from it, such as the ramp above the north-west base of Tranquil Paths, stood still
  for good; it now walks to the edge, as in Warcraft III.
- **A file in an archive is read whole when one of its uncompressed sectors looks compressed.** A map packed inside an
  archive could come back a few kilobytes short and fail to load.
- **Saving over a save slot on Windows keeps the new control groups.** Loading a game saved a second time to the same
  slot brought back the control groups of the first save.
- **Ideas have their own issue form.** Opening an issue now offers *Feature idea* next to *Bug report*. It asks what you
  want to do, how it would work, and how Warcraft III 1.29.2 does it, if it does. The page also links to the list of
  what is known to be missing, and its link to the download and build instructions works again.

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

