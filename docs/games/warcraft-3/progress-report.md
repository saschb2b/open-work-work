# What Plays and What Differs

Open Work Work plays Reign of Chaos and The Frozen Throne from the 1.29.2 Legacy data; older patches are refused
([first-run setup](../../first-run-setup.md#older-versions)). It is a
rewrite, not a decompilation of Blizzard's executable, so anything nobody has measured against the original can
behave differently.

## What plays

- Both campaigns, The Founding of Durotar, and the Exodus of the Horde prologue (Tutorial, in the Reign of Chaos
  edition). Not every mission has been played to the end; see [campaign status](#campaign-status).
- Skirmish against computer players, with all four races.
- Custom maps, including maps saved by the Reforged World Editor, played on 1.29.2 data
  ([Reforged maps](reforged-maps.md)).
- LAN games between Linux, Windows, macOS and the Steam Deck, with map download in the lobby and
  [rejoin after a crash](../../architecture/network.md#lan-rejoin-protocol-29).
- Internet games through [Epic Online Services](../../architecture/epic-online-services.md), with the
  [internet game list](../../internet-game-list.md) and map download from the host; no Epic account is needed.
- Single-player save and load, cinematics, music, unit voices and the score screen.

## What differs

Every known difference from 1.29.2 is a GitHub issue labelled
[parity](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity), and each has a
priority:
[high](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3A%22priority%3Ahigh%22),
[medium](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3A%22priority%3Amedium%22)
or
[low](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3A%22priority%3Alow%22).
Where the original's own behaviour has not been measured yet, the issue also carries
[needs-measurement](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aneeds-measurement).

| Area | Open differences |
|---|---|
| Computer players | [parity, ai](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Aai) |
| Units, abilities and items | [parity, gameplay](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Agameplay) |
| Effects | [parity, renderer](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Arenderer) |
| Sound | [parity, sound](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Asound) |
| Lobby, multiplayer and replays | [parity, network](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Anetwork) |
| Interface and options | [parity, ui](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Aui) |

When you find another difference, open an [issue](https://github.com/saschb2b/open-work-work/issues/new/choose). Name
the campaign and mission or the map, your Warcraft III data version and your Open Work Work version. Work that goes
past the original is labelled
[beyond-retail](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Abeyond-retail) and
gathered in the [roadmap](https://github.com/saschb2b/open-work-work/issues/577). The
[ability coverage](architecture/ability-coverage.md) tables give the status of the abilities audited one by one.

## By design

- Pathfinding is Open Work Work's own, because Blizzard's router was never recovered from `Game.dll`
  ([pathfinding](pathfinding.md)).
- Retail save games (`.w3z`) do not load: Open Work Work has its own save format ([save and load](save-load.md)).
- Retail replays (`.w3g`) cannot play: they replay each player's input through Blizzard's exact simulation. Open
  Work Work records its own games and plays them back instead ([replays](../../architecture/replays.md)).
- World Editor is not included. Open Work Work's own map editor ships as a preview ([the editor](../../editor.md)),
  and its open work is labelled
  [editor](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aeditor). Maps made with
  Blizzard's World Editor play.
- The browser and Android builds inherited from OpenRealm are still in the source but are not part of the releases.

## Campaign status

Nobody has confirmed that every mission can be finished: the automated map audit only checks that a map runs for 60
simulated seconds without an error ([map audit](map-audit.md)). Playing every mission to its end, starting with the
missions that have known open questions, is [#576](https://github.com/saschb2b/open-work-work/issues/576).
