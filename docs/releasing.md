# GitHub Releases

## Release flow

Pull requests target `dev`; `main` only fast-forwards at a release. Every pull request that changes what a player
sees adds its entry as a file of its own, `changelog.d/<topic>.md` (the folder's `README.md` has the format), so
no two pull requests edit the same lines; `python3 tools/changelog.py` prints the unreleased entries and
`make lint` checks each file's shape. The release skill
([.claude/skills/release/](https://github.com/saschb2b/open-work-work/blob/dev/.claude/skills/release/SKILL.md))
walks an agent through the same steps.

1. On `dev`, run `python3 tools/changelog.py release X.Y.Z`: it moves every entry (the files in `changelog.d/`
   and what `CHANGELOG.md` still holds under `## Unreleased`) into a new `## X.Y.Z (YYYY-MM-DD)` below a fresh
   empty `## Unreleased` and deletes the files. Write the players' notes, `docs/releases/<tag>.md`, as
   [Release notes](releases/overview.md) says. Merge that release commit through a pull request once CI passes.
2. Fast-forward `main` to `dev`, then push an annotated tag:

   ```sh
   git fetch origin
   git merge-base --is-ancestor origin/main origin/dev
   git push origin origin/dev:refs/heads/main
   git tag -a vX.Y.Z -m "Open Work Work X.Y.Z" origin/dev
   git push origin vX.Y.Z
   ```

   This needs no checkout of `main`. If `origin/main` is not an ancestor of `origin/dev`, `main` has commits `dev`
   lacks; stop and resolve that instead of forcing.
3. The tag triggers [release.yml](https://github.com/saschb2b/open-work-work/blob/main/.github/workflows/release.yml).
   Its `linux` and `windows` jobs build with `OWW_VERSION=X.Y.Z` (the version the game reports and its updater
   compares, [The game's own updates](updates.md)), check that the build carries it, and package it with
   `dist-scripts/linux/package.sh` and `dist-scripts/windows/package.sh` (the same scripts CI runs on every push).
   The `publish` job then writes `update.json` (`tools/update_manifest.py`) and `SHA256SUMS.txt` and publishes
   the release as GitHub's latest. Its notes are the players' page `docs/releases/<tag>.md` with its pictures at
   the tag, else the `## X.Y.Z` section of `CHANGELOG.md` (`tools/release_notes.py`). It fails if there is
   neither or the tag is not `vX.Y.Z`.
4. Every copy of the game that looks for updates finds the release at its next start
   (`releases/latest/download/update.json`) and offers it. LAN players need the same network protocol, so a
   release that changes `BZ_PROTOCOL_VERSION` says so in its notes; the game's offer says it too.

## What a release holds

Players download one file and start it: the AppImage on Linux and the Steam Deck, the installer on Windows. The two
archives are what copies update themselves from, and stay for copies unpacked from them (every 0.1.0 copy).

| Asset | Contents |
| --- | --- |
| `Open-Work-Work-x86_64.AppImage` | **Linux and Steam Deck download.** One executable file: the tarball's files plus SDL2, `AppRun`, the menu entry and icon, in a zstd SquashFS behind the pinned [type2 runtime](https://github.com/AppImage/type2-runtime) (no FUSE library needed). Updates itself by replacing the file ([AppImage](updates.md#an-appimage)) |
| `Open-Work-Work-Setup.exe` | **Windows download.** Installs for the current user without an administrator prompt, with Start menu and desktop shortcuts and an uninstaller in Settings > Apps ([installer](windows-build.md#installer)) |
| `open-work-work-linux-x86_64.tar.gz` | `bin/`, `lib/`, `share/`, the bundled FFmpeg media libraries and their notices in `licenses/`. ustar format, which the game's updater unpacks |
| `open-work-work-windows-x64.zip` | Executable, game modules, MinGW runtime closure and share tree: what every Windows copy, installed or unzipped, updates from |
| `update.json` | The version, tag, network protocol, each update file's name, size and SHA-256, and the launcher's What's New from the notes page ([format](updates.md#the-releases-updatejson)) |
| `SHA256SUMS.txt` | `sha256sum` lines for the four files above and `update.json`, for `sha256sum -c` |

The archives' names follow Cyberworld Endless's `<project>-<os>-<arch>` scheme; the downloads are named for players.
The executable inside keeps its name `openwarcraft3`.

`dist-scripts/linux/package.sh <version> <out>` and `dist-scripts/windows/package.sh <version> <out>` make them from a
`BUILD=release FFMPEG=1` build, on Ubuntu with `tools/ci/apt-packages.txt` and in MSYS2 MINGW64 with `zip`, `unzip`
and `mingw-w64-x86_64-nsis`. They copy every module in `build/lib` except the test libraries and the map editor's
`libeditor`, which ships from the editor's version 1 ([editor](editor.md), decision 4). Each archive is checked against the entries the updater accepts (`UPD_SafeEntry`): the
0.1.0 Windows zip carried the build stamp `.wc3-sc2api-build-config` at its top level, which every copy's updater
refuses, so the next release built the old way could not have updated any Windows copy.

Only platforms CI really builds are released. The Flatpak (`dist-scripts/flathub/`), the PortMaster port
(`dist-scripts/portmaster/`), macOS, Android, iPad and EOS-enabled builds have no CI job; see
[Flatpak packaging](flatpak-steam-deck.md) and [EOS packaging](architecture/epic-online-services.md#github-release-builds).
Retail game assets must never be packaged.

The Linux job installs its packages with `apt-get` rather than `.github/actions/linux-deps`: that action's cache
restores files without registering their packages, and `dist-scripts/linux/bundle_media.py` asks dpkg for each
bundled library's package to copy its copyright notice. A release build has no `WERROR=1`: CI gates warnings on the
same runner images, and a tag should not fail because a runner's compiler changed since the last CI run.

## Verification

```sh
gh run list --repo saschb2b/open-work-work --workflow release.yml --limit 5
gh release view vX.Y.Z --repo saschb2b/open-work-work --json assets,url
gh release download vX.Y.Z --repo saschb2b/open-work-work --dir DIR
(cd DIR && sha256sum -c SHA256SUMS.txt)
curl -sL https://github.com/saschb2b/open-work-work/releases/latest/download/update.json
```

Check that all six assets are listed with nonzero sizes and their checksums pass, and that the latest `update.json`
names the new version. Check `./Open-Work-Work-x86_64.AppImage -version`, and start it once against your own data
with a bounded `+com_frame_limit` run; install `Open-Work-Work-Setup.exe` on Windows and start it from the Start
menu. A copy of the previous release started without
`+com_frame_limit` offers the update in its main menu.

To rebuild an existing tag after fixing the workflow, dispatch it manually. `publish=true` uploads the assets to
that tag's release (replacing those with the same name); `publish=false` only builds:

```sh
gh workflow run release.yml --repo saschb2b/open-work-work --ref main -f tag=vX.Y.Z -f publish=true
```
