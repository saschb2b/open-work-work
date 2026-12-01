---
name: release
description: Cut an Open Work Work release - CHANGELOG's Unreleased section becomes the version, dev is fast-forwarded into main, the annotated tag vX.Y.Z triggers release.yml, which builds the Linux and Windows archives with the version baked in and publishes the GitHub release with update.json (what the game's own updater reads) and SHA256SUMS.txt. Use when the owner asks to release, publish, tag or ship a version.
---

# A release

Publishing is the owner's call: prepare everything, then ask for the go-ahead before pushing `main` or the tag,
unless the request already gave it. AGENTS.md ("Pull requests") has the branch model; this is the order.

## 1. What ships

- `git fetch origin && git log --merges --first-parent vPREV..origin/dev` lists every pull request since the last
  tag (`git describe --tags --abbrev=0 origin/main` finds vPREV; the first release has none).
- `## Unreleased` in CHANGELOG.md has an entry for every player-facing change: a bold lead sentence, then a line or
  two for players who know Warcraft III. Developer-only work stays out unless it changes what players get
  (platforms, LAN compatibility).
- Version: `0.MINOR.PATCH`. A feature since the last tag is a minor release; only fixes, a patch release.
- Say when LAN compatibility changes: if `BZ_PROTOCOL_VERSION` (common/net.h) moved since vPREV, the notes tell
  players that everyone on a LAN needs the new version.
- Stale pages are release bugs: README.md and docs/games/warcraft-3/progress-report.md say what the build does.

## 2. The release commit on dev

On a branch from `origin/dev`, rename `## Unreleased` to `## X.Y.Z (YYYY-MM-DD)` (today's date) and open a fresh
empty `## Unreleased` above it. Open the pull request against `dev` titled "Release X.Y.Z", wait for CI, merge it
(`gh pr merge N --merge --match-head-commit <sha>`).

## 3. main and the tag

```bash
git fetch origin
git checkout main && git merge --ff-only origin/dev   # main only ever fast-forwards
git tag -a vX.Y.Z -m "Open Work Work X.Y.Z"
git push origin main vX.Y.Z
```

If the fast-forward fails, main has commits dev lacks: stop and ask the owner; never force.

## 4. Check what was published

- `gh run watch` on the Release workflow (`.github/workflows/release.yml`): the Linux and Windows jobs (each builds
  with `OWW_VERSION=X.Y.Z` and checks the build carries it), then `publish`, which writes `update.json` and
  `SHA256SUMS.txt` and takes the notes from CHANGELOG.md's `## X.Y.Z` section (it fails if the heading is missing).
- `gh release view vX.Y.Z` lists `open-work-work-linux-x86_64.tar.gz`, `open-work-work-windows-x64.zip`,
  `update.json` and `SHA256SUMS.txt`; `gh release download vX.Y.Z` and `sha256sum -c SHA256SUMS.txt` pass, and
  `releases/latest/download/update.json` names X.Y.Z (docs/releasing.md, Verification).
- Unpack the Linux archive, check `bin/openwarcraft3 -version` prints X.Y.Z, and start it once against your data
  (`bin/openwarcraft3 -data "$(cat .wc3data)" -tft +menu_main +com_frame_limit 300`).
- Every copy of the previous release now offers X.Y.Z at its start (docs/updates.md). If `BZ_PROTOCOL_VERSION`
  changed, the notes say LAN players need the new version.
- Report the release URL, the version and anything that failed.
