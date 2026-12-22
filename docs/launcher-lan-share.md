# Copy the game files from another launcher

A player who owns Warcraft III and plays Open Work Work on several computers at home sets the game files up once. Every
other computer's launcher finds that one on the local network and copies the files from it, instead of the player
carrying a folder around on a stick. It is the [install chooser](first-run-setup.md#the-chooser)'s third way to a
folder, beside the found installs and Choose Folder.

It is for the player's own computers on one local network. It never crosses the Internet, never runs unless the player
switched it on, and never touches files outside the game folder.

| File | Holds |
|---|---|
| `common/lan_share.c`, `common/lan_share.h` | The protocol, the host, the search and the copy, with their worker threads |
| `client/cl_launcher_share.c` | The settings row's work, the prompt, the copy view, the status line |
| `client/cl_setup.c` | The chooser's network rows, the folder picker for the copy's place |
| `common/wc3data.c` | `WC3Data_IsShareable`: which files of an install are copied |

## What the player sees

**On the computer that has the files**, Settings has **Share files on my network**, off by default. While it is on and
the launcher is open, other launchers find this one. A request opens a prompt over the page: "LAPTOP (192.168.1.23)
wants to copy your Warcraft III files (1.37 GB).", with **Decline** and **Allow**, focus on Decline. **Always allow this
computer** spares the next prompt from that computer. The line under Play reads "Checking shared files..." and then
"Sending files: 82 MB", and the settings row's hint names the other computer. Closing the launcher or switching sharing
off stops the copy.

**On the computer without them**, each sharing launcher is a row in the chooser's list after the found installs: "Copy
from DESKTOP", its install's description and size, and the tag **On your network**. With no install to play, the first
such row is already chosen, so the first button reads **Copy...** instead of a grey Select. It opens the copy view:

- where the files go, `<home>/Warcraft III` at first. **Change Folder...** picks another place, and a folder whose
  name does not start with "Warcraft" gets a `Warcraft III` folder inside it.
- **Copy**, then what happens in words: connecting, waiting for the other computer's player, that computer checking its
  files, and the progress with MB, speed and time left. **Cancel** stops it.
- A copy that was cancelled, declined or cut offers **Copy Again**, which goes on from where it stopped.

When the files are in and verified, the launcher uses the folder as **Select** does.

The empty state ("Find Warcraft III") has a **Network** line, so a player who doesn't know about the feature learns it
there. Mouse, keyboard and controller reach everything.

Friction matches the stakes (game-design skill, `guidance-and-feedback.md`): the sender confirms once per computer,
because files leave the machine. The receiver confirms nothing, because the copy only adds files and Cancel stops it.

A request nobody answers declines by itself after 60 s (`LS_ASK_MS`), and one the other computer cancels leaves the
screen at once. Nothing alerts the player to a request while the launcher is minimized behind the game.

## Settings

| Cvar | Default | Holds |
|---|---|---|
| `cl_share` | `0` | The settings row |
| `cl_share_allow` | empty | The ids of the computers that are always allowed, separated by spaces. Empty it to be asked again |
| `cl_share_id` | made once | This launcher's id, 16 hex digits |
| `cl_share_port` | `27912` | The UDP and TCP port. Every computer needs the same one |

## Discovery

The chooser broadcasts a small UDP query to every local network every 2 s while it is open, using
`NET_BroadcastTargets` (`common/net_interfaces.c`), as the LAN game search does. It also asks its own computer. A
launcher with sharing on answers with its computer name, the install's description and the total size. A launcher with
sharing off does not listen at all. Answers and requests from addresses outside the loopback, private and link-local
ranges (127/8, 10/8, 172.16/12, 192.168/16, 169.254/16) are dropped.

A host is listed until 6 s after its last answer. The system's folder picker stops the launcher's frames, so the time it
was open does not count.

The answer carries a hash of the launcher's id, not the id itself: everyone on the network hears the answers, and
"Always allow this computer" trusts the id. Only a computer the player asks for a copy gets it. The id is not a password
and the connection is not encrypted. It keeps honest computers apart on a home network and no more.

## Transfer

The receiver opens a TCP connection and says hello with its id and name. The host asks its player and answers
`declined` or `allowed`. Then it hashes its files, which takes some seconds the first time, and sends a manifest: each
file's size, SHA-256 and path relative to the install. The receiver asks for files by their manifest index and an
offset, so nothing it sends names a path on the host, and an interrupted copy resumes. The exact lines are at the top of
`common/lan_share.c`. A worker thread on each side does the socket and disk work, so both launchers keep drawing. One
host serves one receiver at a time; the next one waits.

What is copied is fixed (`WC3Data_IsShareable`): the archives the install check reads (`War3.mpq`, `War3x.mpq`,
`War3Local.mpq`, `War3xLocal.mpq`, `Deprecated.mpq`), `.build.info` so the version shows, and the `Maps` and `Movies`
folders. A 1.29.2 Battle.net install shares 202 files, 1,369,051,494 bytes. Executables, Battle.net's own files, saves
and anything else stay behind. A file whose name a receiver would refuse (a control character, a colon) stays behind
alone, with a line in the log.

## Verification

The receiver writes only paths `LS_SafePath` accepts: relative, no `..`, and shareable by the same rule. Each file lands
as `<name>.part` and takes its name once its size and SHA-256 match the manifest. A file that fails its hash is fetched
again once, then the copy stops and says which file is wrong.

A hash of a whole archive takes seconds, so both sides hash with `UPD_Sha256FileUntil`, which ends when sharing is
switched off, the copy is cancelled or the launcher closes: the window waits for the worker thread then. A check cut
short this way says nothing about the file, so its `.part` stays for the next copy.

A file already there with the right content is kept and not fetched. One of the same name with other content is the
player's own, such as another patch's `War3.mpq`: it is never written over. The copy stops and asks for another folder.

The finished folder goes through `WC3Data_Probe`, the check a picked folder goes through, before the launcher uses it.

## Platforms

Windows, Linux, macOS and the Steam Deck. Windows asks the player to let the launcher through its firewall when
sharing is first switched on; the settings row's hint says so. When the port is taken, the hint says that instead.

A send to a computer that hung up raises SIGPIPE. SDL blocks it in the threads it starts, which is enough on Linux, but
macOS sends it to the whole process, and it ended the launcher there. Every socket therefore goes through `ls_prepare`
(`SO_NOSIGPIPE`), and sends pass `MSG_NOSIGNAL` where the system has it.

## Tests

- `make test-lan-share` (`tests/test_lan_share.c`): both ends in one process over loopback, with made-up files under
  `build/tests/`. It covers the answers, a declined and a cancelled request, always allowed computers, a resumed copy, a
  damaged file, a file of the player's own, a stop inside a long hash, and hosts and receivers that hang up, stall, ask
  for files that are not listed or send a path outside the folder. Its files stay at 1 MB: CI's sanitizer job hashes and
  writes many times slower, and 48 MB files ran into the time limits there.
- `launcher.copies_the_files_from_a_launcher_on_the_network` and
  `launcher.asks_before_another_computer_copies_its_files` (`games/warcraft-3/tests/test_launcher_share.c`,
  `make test-commands`): the rows, the copy view, the prompt and the settings row through the launcher's real input.

To see it on one computer, start two launchers with their own homes and the same free `cl_share_port`, one with
`+set cl_share 1`, as [the launcher's own page](first-run-setup.md#testing-it) shows. The second one needs a `HOME`
without Warcraft III in it. On 2026-12-22 all 202 files of a real install arrived identical this way.

## Decisions

The owner chose on 2026-12-22 ([project decisions](project-decisions.md#launcher-and-editor)):

1. **Consent:** a prompt per request with "Always allow this computer". The Settings switch alone was the other choice.
2. **Transport:** TCP with a worker thread. The game's UDP map transfer (`cl_mapxfer.c`, `sv_lan.c`) is proven but moves
   a 38 KiB burst per round trip; at one burst a frame (not measured) that would be about ten minutes.
3. **Port:** one new launcher port for discovery and transfer, 27912. It is the launcher's own protocol: the game's
   `BZ_PROTOCOL_VERSION` and its packets don't change.
4. **What is copied:** the archives with `.build.info`, `Maps` and `Movies`, not the archives alone (1.12 GB, no stock
   maps or cinematics).
