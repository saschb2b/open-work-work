# Unreleased changelog entries

Every pull request writes its player-facing entry into its own file here, not into `CHANGELOG.md`. When every pull
request added a line at the same place of that one file, each merge put every other open pull request into conflict;
separate files never conflict.

- **Name:** `changelog.d/<area>/<topic>.md`: the area the player meets the change in, then the branch's topic in a
  few words (`ai/sobi-mask-mana.md`, `editor/new-map.md`). Create the area's folder if it is not there yet.
- **Area:** one of these folders; the release lists them in this order, each under its own heading
  (`AREAS` in `tools/changelog.py`):

  | Folder | Heading | For |
  |---|---|---|
  | `multiplayer` | LAN, internet and replays | lobbies, game lists, rejoin, observers, replays |
  | `interface` | Interface, options and minimap | menus, HUD, options, dialogs, minimap, camera, text |
  | `ai` | Computer players and creeps | the AI, creep camps' behaviour |
  | `gameplay` | Units, combat and sight | movement, pathing, combat, abilities, fog and sight |
  | `maps` | Custom maps and scripts | JASS natives, triggers, map loading, custom map behaviour |
  | `looks` | Looks and sound | models, effects, lighting, terrain, sounds, music |
  | `editor` | Map editor | the editor |
  | `launcher` | Launcher and website | the launcher, downloads, updates, the homepage |
  | `fixes` | Fixes | a crash or a broken thing made to work again, with nothing new to see |

- **Content:** the entry as `CHANGELOG.md` shows it: `- **Bold lead sentence.** A line or two for players.`, with
  continuation lines indented by two spaces and links written from the repository's root (`docs/editor.md`). A file
  may hold several entries; no blank lines. The lead sentence reads on its own: the release notes may show only it.
- **Check:** `python3 tools/changelog.py check` (also part of `make lint`) names a malformed file or a folder that is
  no area. `python3 tools/changelog.py` prints what the next release holds.
- **Release:** `python3 tools/changelog.py release X.Y.Z` folds every file into `CHANGELOG.md` under
  `## X.Y.Z (date)`, one `### ` heading per area, and deletes them ([docs/releasing.md](../docs/releasing.md)). The
  release then picks its `### Highlights` from all areas ([release notes](../docs/releases/overview.md)); an entry
  never names itself a highlight.

A file directly in `changelog.d/`, written before the areas, and entries still under `## Unreleased` in
`CHANGELOG.md` fold under `### Unsorted`, which the release sorts by hand. Developer-only work (CI, lint, agent tools)
has no entry.
