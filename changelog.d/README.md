# Unreleased changelog entries

One file per pull request. A pull request that changes what a player sees adds `changelog.d/<its-topic>.md`
(lower case, dashes, any name no one else will pick: `ships-fire-cannons.md`). Nobody edits `CHANGELOG.md` by
hand, so two pull requests never conflict over it; the release folds every file here into `CHANGELOG.md` and
deletes them (`python3 tools/changelog.py release X.Y.Z`, the [release skill](../.claude/skills/release/SKILL.md)).

The file holds the entry as players will read it, without a list marker:

```markdown
**Ships fire their cannons in BattleShips.** A ship's weapons are cannon items, and none of them fired, so ships
could not fight. Every carried cannon now fires on its own cooldown.
```

- A bold lead sentence, then a line or two for players who know Warcraft III. No save or protocol numbers, no
  cvars, no file names: say "Saves from earlier versions don't load" or "LAN games need this version on every
  machine" when that is so.
- Two unrelated player-facing changes in one pull request: two paragraphs with a blank line between them.
- Developer-only work (CI, lint, tools, refactors, docs) gets no file.

`python3 tools/changelog.py` prints the unreleased entries as the release will show them; `make lint` checks each
file's shape.
