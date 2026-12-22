# Copy the game files from another launcher

**Status:** design with the owner's [decisions](#decisions) settled on 2026-12-22, being built.

A player who owns Warcraft III and plays Open Work Work on several computers at home sets the game files up once. Every
other computer's launcher finds that one on the local network and copies the files from it, instead of the player
carrying a folder around on a stick. It is the [install chooser](first-run-setup.md#the-chooser)'s third way to a
folder, beside the found installs and Choose Folder.

It is for the player's own computers on one local network. It never crosses the Internet, never runs unless the player
switched it on, and never touches files outside the game folder.

## What the player sees

**On the computer that has the files**, Settings gets **Share my Warcraft III files with my other computers**, off by
default. While it is on and the launcher is open, other launchers can find this one. A request opens a prompt over the
page: "LAPTOP (192.168.1.23) wants to copy your Warcraft III files (1.35 GB)", with **Allow** and **Decline**, focus on
Decline. An **Always allow this computer** box spares the next prompt from that computer. While a copy runs, the page's
status line reads "Sending to LAPTOP, 40 %". Closing the launcher or switching sharing off stops it, and the other
computer carries on from where it stopped later.

**On the computer without them**, the chooser's list gets a section **On your network** with one row per sharing
launcher: the computer's name, its install's description ("Reign of Chaos + The Frozen Throne (1.29.2)") and size, and
**Copy**. Copy shows where the files go (`<home>/Warcraft III`, **Change…**), checks the free space and waits for the
other computer's answer ("Waiting for DESKTOP to allow it…"). Then it shows the progress (MB, speed, time left) and
**Cancel**. When the files are in and verified the chooser uses the folder, as **Select** does, and the page shows it.
Controller and keyboard reach the rows and buttons as they reach the found installs.

The empty state ("Find Warcraft III") names the feature when nothing is found, so a player who doesn't know about it
learns it there: "Already set up on another computer at home? Switch on sharing in its launcher and it shows here."

Friction matches the stakes (game-design skill, `guidance-and-feedback.md`): the sender confirms once per computer,
because files leave the machine; the receiver confirms nothing, because the copy only adds a new folder and Cancel
stops it.

## Discovery

The chooser broadcasts a small UDP query to every local network every 2 s while it is open, using
`NET_BroadcastTargets` (`common/net_interfaces.c`), as the LAN game search does. A launcher with sharing on answers
with its computer name, the install's description and version, the total size and the transfer port. A launcher with
sharing off does not listen at all. Answers and requests from addresses outside the private and link-local ranges
(10/8, 172.16/12, 192.168/16, 169.254/16) are dropped.

## Transfer

The receiver opens a TCP connection to the sender. The sender asks its player, then sends a manifest: each file's path
relative to the install, size and SHA-256. The receiver asks for files by their manifest index and an offset, so
nothing the receiver sends names a path on the sender, and an interrupted copy resumes. A worker thread on each side
does the socket and disk work, so both launchers keep drawing.

What is copied is fixed: the archives the install check reads (`War3.mpq`, `War3x.mpq`, `War3Local.mpq`,
`War3xLocal.mpq`, `Deprecated.mpq`), `.build.info` so the version shows, and the `Maps` and `Movies` folders. A 1.29.2
Battle.net install is 1.6 GB, of which these are 1.35 GB. Executables, Battle.net's own files, saves and anything else
stay behind. Only an install the sender's launcher plays is offered: `WC3Data_Probe` must say it plays.

## Verification

Each file lands as `<name>.part` and takes its name once its size and SHA-256 match the manifest. Then the finished
folder goes through `WC3Data_Probe`, the check a picked folder goes through, before the launcher uses it. A file that
fails its hash is fetched again once, then the copy stops and says which file is wrong.

## Platforms

Windows, Linux, macOS and the Steam Deck. Windows asks the player to let the launcher through its firewall when
sharing is first switched on; the Settings line says so. The web, iOS and Android builds have their own data flow and
neither share nor receive at first.

## Tests

Headless, with the fixture archives under `build/tests/` (never real game data): two endpoints in one process over
loopback find each other, a request waits for the sender's answer, a copy matches byte for byte, a cut copy resumes at
its offset, a changed byte fails the hash, an index outside the manifest and a public address are refused, and a
launcher with sharing off answers nothing.

## Decisions

The owner chose on 2026-12-22 ([project decisions](project-decisions.md#launcher-and-editor)):

1. **Consent:** a prompt per request with "Always allow this computer". The Settings switch alone was the other choice.
2. **Transport:** TCP with a worker thread, so a gigabit network copies 1.35 GB in under a minute. The game's UDP map
   transfer (`cl_mapxfer.c`, `sv_lan.c`) is proven but moves a 38 KiB burst per round trip; at one burst a frame (not
   measured) that would be about ten minutes.
3. **Port:** one new launcher port for discovery and transfer, 27912. It is the launcher's own protocol: the game's
   `BZ_PROTOCOL_VERSION` and its packets don't change.
4. **What is copied:** the archives with `.build.info`, `Maps` and `Movies`, not the archives alone (1.12 GB, no stock
   maps or cinematics).
