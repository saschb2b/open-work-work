# Unreleased changelog entries

Every pull request writes its player-facing entry into its own file here, not into `CHANGELOG.md`. When every pull
request added a line at the same place of that one file, each merge put every other open pull request into conflict;
separate files never conflict.

- **Name:** `changelog.d/<topic>.md`, the branch's topic in a few words (`sobi-mask-mana.md`, `editor-new-map.md`).
- **Content:** the entry as `CHANGELOG.md` shows it: `- **Bold lead sentence.** A line or two for players.`, with
  continuation lines indented by two spaces and links written from the repository's root (`docs/editor.md`). A file
  may hold several entries; no blank lines.
- **Check:** `python3 tools/changelog.py check` (also part of `make lint`). `python3 tools/changelog.py` prints what
  the next release holds.
- **Release:** `python3 tools/changelog.py release X.Y.Z` folds every file into `CHANGELOG.md` under
  `## X.Y.Z (date)` and deletes them ([docs/releasing.md](../docs/releasing.md)).

Entries still under `## Unreleased` in `CHANGELOG.md` were written before this folder existed; the release takes
them too. Developer-only work (CI, lint, agent tools) has no entry.
