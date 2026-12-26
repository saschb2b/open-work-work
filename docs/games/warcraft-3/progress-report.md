# What Plays and What Differs

Open Work Work plays Reign of Chaos and The Frozen Throne from the 1.29.2 Legacy data; older patches are refused
([first-run setup](../../first-run-setup.md#older-versions)). It is a
rewrite, not a decompilation of Blizzard's executable, so anything nobody has measured against the original can
behave differently.

## What plays

- Both campaigns, The Founding of Durotar, and the Exodus of the Horde prologue (Tutorial, in the Reign of Chaos
  edition); an automated run has played every mission to its end, see [campaign status](#campaign-status).
- Custom campaigns (`.w3n`) from your Campaigns folder, through Single Player's Custom Campaign.
- Skirmish against computer players, with all four races: Warcraft III's own Easy, Normal and Insane, and
  [Hard and Master](master-computer.md), which play a script of ours.
- Custom maps, including maps saved by the Reforged World Editor, played on 1.29.2 data
  ([Reforged maps](reforged-maps.md)). Custom maps can opt into [up to twelve inventory slots](inventory-size.md).
- LAN games between Linux, Windows, macOS, the Steam Deck, Android and PortMaster handhelds, with map download in the lobby, observers and
  referees (who can also join a running game, held a minute or more behind if the host likes),
  [campaign missions played together](coop-campaign.md) from the campaign screen, pause, save
  and load, a replay for every player,
  [rejoin after a crash or a dropped connection](../../architecture/network.md#lan-rejoin-protocol-29), and a game that
  [goes on when its host leaves or crashes](../../architecture/host-migration.md).
- Internet games through [Epic Online Services](../../architecture/epic-online-services.md), with the
  [internet game list](../../internet-game-list.md), map download from the host, observers who join a running game
  and [rejoin](../../architecture/internet-rejoin.md); no Epic account is needed.
- Single-player save and load with [automatic saves](automatic-saves.md), cinematics, music, unit voices and the score
  screen.
- [Free cursor aiming and command shortcuts](gamepad-controls.md#free-cursor-and-command-shortcuts) on controllers,
  optional Steam Controller layouts and [HDR on Linux](../../video-and-graphics-options.md#hdr-calibration).
- Map scripts can run deeply recursive functions, change ability tooltips by rank and adjust sound groups
  per player. The [Trigger Editor](../../editor/triggers.md) lets map authors create rules with blocks.

## What differs

The [tower benchmark](tower-defense.md#tower-benchmark) compares weapons and effects independently of map
scripts. The [wave checks](tower-defense.md#wave-checks-on-other-maps) track movement, damage and kills together.

GitHub tracks reports under [parity](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity).
Filter by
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
| Map scripts | [parity, jass](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity+label%3Ajass) |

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
- The browser build is not a release download: an experimental preview on the website plays single-player custom
  games from your own files, without LAN ([the browser build](../../platform/browser-run.md)). Signed ARM64 Android APKs
  ([Android](../../android.md)) and PortMaster `aarch64` archives ([PortMaster](../../portmaster.md)) ship in releases.

## Campaign status

The [campaign completion check](campaign-completion.md) has played every mission of both campaigns, the prologue and
The Founding of Durotar to its end: all 84 maps finished and handed over to the next one or the menu, 51 by their own
victory and 33 by a scripted win where the run's plan fell short, and none is blocked by the game
([completion results](map-audit.md#completion-results)). A scripted win checks the hand-over to the next mission, not
the mission's objectives, so those 33 have not yet been won by playing them.
