---
name: release
description: Prepare or publish an Open Work Work release. Review parity, fold changelog entries, illustrate the notes, and follow the automatic release from a release/X.Y.Z PR through verified downloads and live Pages.
---

# A release

Publishing is the owner’s call. Confirm authorization before arming auto-merge on the release PR
unless the request already gives it. The merge starts publication automatically.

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

Create `release/X.Y.Z` from `origin/dev` in the same repository. Run `python3 tools/changelog.py release X.Y.Z`,
edit the opening paragraph and Highlights, then add the notes, pictures and reviewed parity changes.
Run lint, strict docs and the [parity release check](../../../docs/releasing.md#parity-release-check).
Open the PR against `dev` titled exactly `Release X.Y.Z`. Its merge is the publication decision. If asked only to
prepare a release, keep it in draft until the owner authorizes publication. Otherwise arm auto-merge.

## 4. Follow automatic promotion

Record the PR’s merge SHA. Watch the Release run for that SHA. It verifies the version, rebuilds parity,
runs the full checks and builds the versioned platform packages once. After success it promotes only the
tested SHA, dispatches Pages and publishes those packages. Do not separately dispatch CI, push refs or
create a release. Follow [Release flow](../../../docs/releasing.md#release-flow) for retries and fixes.
A failed or missing check blocks publication. Never substitute a later commit or force a push.

## 5. Check what was published

- **Before announcing or closing the release**, verify the `docs.yml` deployment for the candidate SHA
  and compare both live pages with the [parity release check](../../../docs/releasing.md#parity-release-check).
  Resolve discrepancies and report the Pages run URL, snapshot date and verified totals.
- `gh run watch ID --exit-status` (in the background) on the Release workflow (`.github/workflows/release.yml`):
  the Linux, macOS and Windows jobs (each checks the built version), then
  `publish`, which writes `update.json` and `SHA256SUMS.txt` and takes the notes from `tools/release_notes.py`.
- `gh release view vX.Y.Z` lists `Open-Work-Work-X.Y.Z-x86_64.AppImage`, `Open-Work-Work-X.Y.Z-Setup.exe`,
  `open-work-work-X.Y.Z-linux-x86_64.tar.gz`, `open-work-work-X.Y.Z-windows-x64.zip`,
  the AppImage zsync file, the macOS DMG and ZIP, `ffmpeg-A.B.C-source.tar.xz`, `update.json` and `SHA256SUMS.txt`, and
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
