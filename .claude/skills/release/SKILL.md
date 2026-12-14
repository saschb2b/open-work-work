---
name: release
description: Cut an Open Work Work release - the changelog.d/ entries fold into the version's CHANGELOG section by area, the players' notes page docs/releases/<tag>.md shows a handful of pictured highlights, every other entry as one line in a folded area and the fixes, dev is fast-forwarded into main, the annotated tag vX.Y.Z triggers release.yml, which builds the Linux and Windows archives with the version baked in and publishes the GitHub release with those notes, update.json (what the game's own updater reads) and SHA256SUMS.txt. Use when the owner asks to release, publish, tag or ship a version, or to prepare one (changelog, notes, pictures).
---

# A release

Publishing is the owner's call: prepare everything, then ask for the go-ahead before pushing `main` or the tag,
unless the request already gave it. AGENTS.md ("Pull requests") has the branch model; this is the order. It
follows Cyberworld Endless's release skill, without its trailer, store and Discord steps.

## 1. What ships

- `git fetch origin && git log --merges --first-parent vPREV..origin/dev` lists every pull request since the last
  tag (`git describe --tags --abbrev=0 origin/main` finds vPREV; the first release has none). Open pull requests
  the owner wants in are merged first.
- `python3 tools/changelog.py` prints the release's entries by area: the pull requests' files in
  `changelog.d/<area>/` (areas in `changelog.d/README.md`), then `### Unsorted` for files without an area and what is
  still under `## Unreleased` in CHANGELOG.md. There is an entry for every player-facing change, in its voice: a bold
  lead sentence that reads on its own, then a few lines for players who know Warcraft III, never explaining the
  original's own mechanics. Developer-only work (CI, lint, agent tools, file renames, release process) stays out.
- Merge near-duplicates: many pull requests fixing one behaviour (a dozen minimap fixes, three Rock Golem changes)
  become one entry. A release of 170 files should read as about 80 entries.
- Pick the **Highlights**: 8 to 12 entries a player would go and try (a new way to play, a new option, a big editor
  feature, a fix that changes how a popular map plays). They move under `### Highlights`, the version's first
  heading; every other entry stays under its area, most noticeable first, and `### Unsorted` is emptied into the
  areas. The Highlights are also the launcher's What's New.
- Entries name no build internals a player cannot use: no save or protocol numbers, no profiling cvars or tools.
  LAN compatibility is said once, in the version's opening line: if `BZ_PROTOCOL_VERSION` (common/net.h) moved
  since vPREV (or for the first release), every player in a LAN game needs the new release.
- Version: `0.MINOR.PATCH`. A feature since the last tag is a minor release; only fixes, a patch release.
- Stale pages are release bugs: README.md and docs/games/warcraft-3/progress-report.md say what the build does.
- Review every parity change and retail comparison since vPREV against the
  [parity release check](../../../docs/releasing.md#parity-release-check). Include updated evidence in the
  release PR. GitHub issue closures alone cannot update the reviewed history or the examples on the page.

## 2. The notes and their pictures

`docs/releases/<tag>.md`, written as [Release notes](../../../docs/releases/overview.md) says: one picture, a
short title line and one paragraph of the news, then the Highlights, each a `###` with its own picture; then every
other area folded (`<details>`), each entry one line, its lead sentence; then Fixes as plain lines. Only the
Highlights are `###` headings. The GitHub release opens with this page (`tools/release_notes.py`). Pictures are
needed only for the lead and the Highlights.

- Pictures come from real runs: each pull request's own shots on the `pr-media` branch
  (`git show origin/pr-media:pr-N/NAME.jpg`), or a scripted run (docs/rendering-scene-workflow.md, `tools/oww.py`).
  They go to `docs/images/<tag>/`, each under 1 MiB (`make lint`).
- Look at every picture, at full size where text matters. Alt texts say what is really there (counters, names);
  shots from test builds say so. Capturing has found real bugs before: raw string keys on screen, a stale line.
  Fix them or keep that shot out of the notes' lead picture, and report them.
- Add the page to `docs/releases/overview.md`'s list and to `mkdocs.yml`'s Release Notes.
- `python3 tools/release_notes.py vX.Y.Z` prints what the release will show: every picture and link at the tag.

## 3. The release commit on dev

On a branch from `origin/dev`, run `python3 tools/changelog.py release X.Y.Z`: it folds the `changelog.d/` files
and `## Unreleased` into `## X.Y.Z (YYYY-MM-DD)` (today's date), one `### ` heading per area, opens a fresh empty
`## Unreleased` above it and deletes the files (`git add -A CHANGELOG.md changelog.d`). Write the opening paragraph,
merge, pick the Highlights and sort as step 1 says, and add the notes page and its pictures. Run `make lint` and
`mkdocs build --strict`. Open the pull request against `dev` titled "Release X.Y.Z", wait for CI, merge it
(`gh pr merge N --merge --match-head-commit <sha>`).

## 4. main and the tag

Record the candidate SHA after merging the release PR. Request full CI unless the nightly run already
passed on that SHA. Confirm the run covers the intended release commit before promotion.

```bash
git fetch origin dev
candidate=$(git rev-parse origin/dev)
gh workflow run ci.yml --ref dev
gh run list --workflow ci.yml --branch dev --commit "$candidate"
```

**Before promotion**, rebuild the homepage and `/parity/` from a checkout of `$candidate` with a fresh,
fully paginated GitHub snapshot. Follow the [parity release check](../../../docs/releasing.md#parity-release-check)
and record the results. Stop if evidence is stale, incomplete or unavailable. Once parity review and full
CI pass and publication is authorized, promote that same commit.

```bash
python3 tools/oww.py release-check "$candidate" --promote X.Y.Z
```

The command verifies all platforms on that SHA, checks ancestry and pushes main and the annotated tag
atomically. Stop on failure. Never force or substitute a newer untested commit. Pushing main also runs
`docs.yml` for changes that affect the site or browser build.

## 5. Check what was published

- **Before announcing or closing the release**, verify the `docs.yml` deployment for the candidate SHA
  and compare both live pages with the [parity release check](../../../docs/releasing.md#parity-release-check).
  Resolve discrepancies and report the Pages run URL, snapshot date and verified totals.
- `gh run watch ID --exit-status` (in the background) on the Release workflow (`.github/workflows/release.yml`):
  the Linux and Windows jobs (each builds with `OWW_VERSION=X.Y.Z` and checks the build carries it), then
  `publish`, which writes `update.json` and `SHA256SUMS.txt` and takes the notes from `tools/release_notes.py`.
- `gh release view vX.Y.Z` lists `Open-Work-Work-X.Y.Z-x86_64.AppImage`, `Open-Work-Work-X.Y.Z-Setup.exe`,
  `open-work-work-X.Y.Z-linux-x86_64.tar.gz`, `open-work-work-X.Y.Z-windows-x64.zip`,
  `ffmpeg-A.B.C-source.tar.xz`, `update.json` and `SHA256SUMS.txt`, and
  its page shows the notes with their pictures. `gh release download
  vX.Y.Z` and `sha256sum -c SHA256SUMS.txt` pass, and `releases/latest/download/update.json` names X.Y.Z
  (docs/releasing.md, Verification).
- Check `./Open-Work-Work-X.Y.Z-x86_64.AppImage -version` prints X.Y.Z, and start it once against your data
  (`./Open-Work-Work-X.Y.Z-x86_64.AppImage -data "$(cat .wc3data)" -tft +menu_main +com_frame_limit 300`) with its
  own `XDG_DATA_HOME`. On Windows, install `Open-Work-Work-X.Y.Z-Setup.exe` and start it from the Start menu.
- Every copy of the previous release now offers X.Y.Z at its start (docs/updates.md).
- Issues fixed since vPREV get "In vX.Y.Z." once on main.
- Sweep merged branches and worktrees: keep `main`, `dev` and `pr-media`.
- Report the release URL, the version and anything that failed.
