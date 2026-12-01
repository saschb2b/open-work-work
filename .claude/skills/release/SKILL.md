---
name: release
description: Cut an Open Work Work release - CHANGELOG's Unreleased section becomes the version, dev is fast-forwarded into main, the annotated tag vX.Y.Z triggers release.yml, which builds the Linux and Windows archives and publishes the GitHub release. Use when the owner asks to release, publish, tag or ship a version.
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

- `gh run watch` on the Release workflow (`.github/workflows/release.yml`): the Linux and Windows jobs, then
  `publish`, which takes the notes from CHANGELOG.md's `## X.Y.Z` section (it fails if the heading is missing).
- `gh release view vX.Y.Z` lists `openwarcraft3-linux-x64.tar.gz` and `openwarcraft3-windows-x64.zip`.
- Unpack the Linux archive and start it once against your data
  (`release/bin/openwarcraft3 -data "$(cat .wc3data)" -tft +menu_main +com_frame_limit 300`).
- Report the release URL, the version and anything that failed.
