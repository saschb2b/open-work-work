# GitHub Releases

## Release flow

Pull requests target `dev`; `main` only fast-forwards at a release. Every pull request adds its
player-facing entry as its own file in `changelog.d/` (`changelog.d/README.md` says why and how). The release skill
([.claude/skills/release/](https://github.com/saschb2b/open-work-work/blob/dev/.claude/skills/release/SKILL.md))
walks an agent through the same steps.

1. On a branch from `dev`, run `python3 tools/changelog.py release X.Y.Z`: it folds every `changelog.d/` file and
   what is still under `## Unreleased` into `## X.Y.Z (YYYY-MM-DD)`, one `### ` heading per area, opens a fresh
   empty `## Unreleased` above it and deletes the files. Pick the release's `### Highlights`, merge near-duplicates,
   and write the players' notes, `docs/releases/<tag>.md`, as [Release notes](releases/overview.md) says. Include the [parity evidence review](#parity-release-check) in the release PR. Merge once CI passes.
2. Record the full SHA of the candidate on `dev`. Start [full CI](checks.md#ci-is-the-gate) unless a nightly
   run already passed for that SHA. Confirm the run's head SHA if another merge landed during dispatch.

   ```sh
   git fetch origin dev
   candidate=$(git rev-parse origin/dev)
   gh workflow run ci.yml --ref dev
   gh run list --workflow ci.yml --branch dev --commit "$candidate"
   # Only after the parity release check, full CI and publication approval
   python3 tools/oww.py release-check "$candidate" --promote X.Y.Z
   ```

   Without `--promote` the command only checks CI. It requires the latest manual or nightly run on this commit
   to pass, including each platform job. A skipped job cannot qualify. Promotion checks that the commit descends
   from `origin/main` and belongs to `origin/dev`, then atomically pushes that SHA to `main` and the annotated
   tag. Later merges stay on `dev`. Stop on an ancestry failure. Never force a push.
3. The tag triggers [release.yml](https://github.com/saschb2b/open-work-work/blob/main/.github/workflows/release.yml).
   Before publication, `candidate` verifies the tagged commit again and pins all checkouts to it.
   Its `linux`, `windows` and `macos` jobs build with `OWW_VERSION=X.Y.Z` (the version the game reports and its updater
   compares, [The game's own updates](updates.md)), check that the build carries it, and package it with
   `dist-scripts/linux/package.sh`, `dist-scripts/windows/package.sh` and `dist-scripts/macos/package.sh` (the same
   scripts used by full CI).
   The `publish` job then writes `update.json` (`tools/update_manifest.py`) and `SHA256SUMS.txt` and publishes
   the release as GitHub's latest. Its notes are the players' page `docs/releases/<tag>.md` with its pictures at
   the tag, else the `## X.Y.Z` section of `CHANGELOG.md` (`tools/release_notes.py`). It fails if there is
   neither or the tag is not `vX.Y.Z`.
4. Every copy of the game that looks for updates finds the release at its next start
   (`releases/latest/download/update.json`) and offers it. LAN players need the same network protocol, so a
   release that changes `BZ_PROTOCOL_VERSION` says so in its notes; the game's offer says it too.

## Parity release check

**In the release PR**, review the merged PRs and parity issues since the last tag, including comparisons
that needed no code change. Reconcile them with the [case history](website.md#parity-history) in
`web/parity/history/*.csv`. Record missing gaps, changes and measured 1.29.2 matches with dates and source
links. A closed issue or passing regression test alone cannot establish a match. Review campaign results
and examples in `web/parity/index.html` too. Keep historical measurements tied to their build and show
the current outcome alongside them when newer evidence supersedes them.

**Before promotion**, check that `git rev-parse HEAD` equals `$candidate` in a clean checkout. Follow
[Build and check](website.md#build-and-check) in a fresh output directory using the
[paginated GitHub snapshot](website.md#parity-evidence) for assembly.
Run `python3 tools/oww.py build test-site`. The offline build omits the issue chart and area table.
Check the generated homepage and `/parity/` against the snapshot and reviewed sources. Both pages must
agree on the case count, open reports, high priority and measurement totals. Check the UTC snapshot date,
issue chart, area table, history totals, new release marker and changed cases with their proof links.
Stop if any input is missing or stale, or a check fails. Fix source errors through `dev` and repeat the
checks on the new candidate.

**Before declaring the release complete**, confirm both jobs of `docs.yml` succeeded for that SHA on
`main`. Fetch the published HTML directly. The version badge can update from GitHub independently of
the static report.

```sh
gh run list --workflow docs.yml --branch main --commit "$candidate"
base=https://saschb2b.github.io/open-work-work
curl -fsSL "$base/?check=$candidate" -o build/live-home.html
curl -fsSL "$base/parity/?check=$candidate" -o build/live-parity.html
diff -q site/index.html build/live-home.html
diff -q site/parity/index.html build/live-parity.html
```

Investigate differences against a fresh snapshot. Issues can change between the local build and deployment.
If Pages skipped the release or served stale data, confirm `origin/main` still points at the candidate,
run `gh workflow run docs.yml --ref main` and verify again. Keep the release check open until both pages
agree with the deployment's evidence. Report the Pages run URL, snapshot date and totals.

## What a release holds

Players download one file and start it: the AppImage on Linux and the Steam Deck, the installer on Windows. The two
archives are what copies update themselves from, and stay for copies unpacked from them (every 0.1.0 copy).

| Asset | Contents |
| --- | --- |
| `Open-Work-Work-X.Y.Z-x86_64.AppImage` | **Linux and Steam Deck download.** One executable file: the tarball's files plus SDL2, `AppRun`, the menu entry and icon, in a zstd SquashFS behind the pinned [type2 runtime](https://github.com/AppImage/type2-runtime) (no FUSE library needed). Updates itself by replacing the file ([AppImage](updates.md#an-appimage)) |
| `Open-Work-Work-X.Y.Z-x86_64.AppImage.zsync` | The AppImage's zsync description, which its embedded update information names: AppImageUpdate, AppImageLauncher and Gear Lever update the file from it ([AppImage](updates.md#an-appimage)) |
| `Open-Work-Work-X.Y.Z-Setup.exe` | **Windows download.** Installs for the current user without an administrator prompt, with Start menu and desktop shortcuts and an uninstaller in Settings > Apps ([installer](windows-build.md#installer)) |
| `Open-Work-Work-X.Y.Z-macos-arm64.dmg` | **macOS (Apple Silicon) download.** Drag-to-Applications disk image holding the ad-hoc signed `Open Work Work.app` bundle (bundled SDL2, LGPL FFmpeg, map editor preview and optional EOS; [macOS build](macos-build.md)) |
| `open-work-work-X.Y.Z-linux-x86_64.tar.gz` | `bin/`, `lib/` with [the release's FFmpeg](#ffmpeg), `share/`, and `licenses/` (the end-user license `EULA.txt`, FFmpeg's LGPL and source note); with [internet play](#internet-play) also the EOS runtime, `eos.cfg` and `licenses/EOS/`. ustar format, which the game's updater unpacks |
| `open-work-work-X.Y.Z-windows-x64.zip` | Executable, game modules, MinGW runtime closure and share tree: what every Windows copy, installed or unzipped, updates from |
| `open-work-work-X.Y.Z-macos-arm64.zip` | `Open Work Work.app` and `recomplauncher.json` side by side at the top level, for [RecompLauncher](recomplauncher.md) and portable Apple Silicon installs |
| `ffmpeg-A.B.C-source.tar.xz` | The exact FFmpeg source the bundled libraries were built from, as the LGPL asks ([FFmpeg](#ffmpeg)) |
| `update.json` | The version, tag, network protocol, each update file's name, size and SHA-256, and the launcher's What's New from the notes page ([format](updates.md#the-releases-updatejson)) |
| `SHA256SUMS.txt` | `sha256sum` lines for the release files above and `update.json`, for `sha256sum -c` |

Every file names its version (since 0.4.2): the archives `<project>-<version>-<os>-<arch>`, the downloads
`Open-Work-Work-<version>-…` for players. Launchers that install from GitHub releases, such as
[RecompLauncher](recomplauncher.md), pick each system's file by the words `linux`/`windows` and `x86_64`/`x64`, so the
installer's name has neither and is never taken for the Windows build, and the FFmpeg source says `source`, which they
skip. `tools/update_manifest.py` (`FILES`, `{version}`) and both `package.sh` name them the same, and
`tests/test_update_manifest.py` checks that against `release.yml`. The game's updater reads each name from
`update.json`, so copies from before 0.4.2 find the new names. The executable inside keeps its name `openwarcraft3`.
CI's packages say `dev` where a release says its version.

`dist-scripts/linux/package.sh <version> <out>` and `dist-scripts/windows/package.sh <version> <out>` make them from a
`BUILD=release FFMPEG=1` build against [the release's FFmpeg](#ffmpeg), on Ubuntu with `tools/ci/apt-packages.txt` and in MSYS2 MINGW64 with `zip`, `unzip`
and `mingw-w64-x86_64-nsis`. They copy every module in `build/lib` except the test libraries, the map editor's `libeditor` included
([editor](editor.md), decision 4), and stop when `libeditor` is missing. Each archive is checked against the entries the updater accepts (`UPD_SafeEntry`): the
0.1.0 Windows zip carried the build stamp `.wc3-sc2api-build-config` at its top level, which every copy's updater
refuses, so the next release built the old way could not have updated any Windows copy.

## FFmpeg

The release's movies (AVI with MPEG-4 Part 2 video and MP3 audio, [movies](games/warcraft-3/pre-rendered-movies.md)),
music and map-browser previews decode through FFmpeg. Ubuntu's and MSYS2's FFmpeg packages are GPL builds
(`--enable-gpl`, `avcodec_license()` "GPL version 2 or later"), and a GPL library may not ship beside the proprietary
EOS SDK ([EOS licensing](architecture/epic-online-services.md#github-release-builds)). So both release jobs, and CI's
`release build` jobs that package the same way, build their own before `make`:

```sh
bash dist-scripts/ffmpeg/build.sh   # build/ffmpeg, runtime libraries into build/lib, ~30 s
PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig make -j BUILD=release FFMPEG=1 build
```

- **Source:** the upstream tarball, pinned by version and SHA-256 in the script, kept in `build/ffmpeg-src/`.
  `release.yml` attaches it to the release, which is how the LGPL's offer of the source is met.
- **Contents:** `--disable-everything --disable-autodetect` plus only the AVI, MP3 and WAV demuxers, the MPEG-4, MP3,
  PCM/ADPCM WAV, WebP and MJPEG decoders and their parsers; no assembly (no `nasm`) and no threads. The script stops
  unless `config.h` says "LGPL version 2.1 or later". The libraries get `$ORIGIN` as their run path, so one never
  loads a distribution FFmpeg of the same soname.
- **Licence:** `build/ffmpeg/licenses/ffmpeg/` (`COPYING.LGPLv2.1`, `SOURCE.txt` with the configure line) goes into
  every package's `licenses/ffmpeg/`, and both `package.sh` run `dist-scripts/ffmpeg/check_license.py`, which loads
  each packaged library and stops unless it reports LGPL (`tests/test_ffmpeg_license.py`).
- **Size:** the Linux tarball fell from 69 MB (0.3.0, Ubuntu's FFmpeg and its codec closure) to 5.6 MB, the
  AppImage from 69 MB to 15 MB.

Each workflow puts `PKG_CONFIG_PATH="$PWD/build/ffmpeg/lib/pkgconfig"` on the `make` command line itself. Through
`GITHUB_ENV` it never reached the Windows jobs: they run MSYS2's login shell, whose `/etc/profile` resets
`PKG_CONFIG_PATH` to `/mingw64`'s, so make stopped with "FFMPEG=1 requires pkg-config packages" although FFmpeg had
built. On MSYS2 the install prefix is a `C:/...` path, which the native gcc reads in the `.pc` files; the
`PKG_CONFIG_PATH` itself stays in `/c/...` form, as MSYS2 converts such lists for native programs.

Raising the version means a new tarball and hash in `build.sh`; a format the game starts to play means its demuxer
or decoder in the script's list. CI's `build and test (Linux)` job keeps the distribution's FFmpeg: it ships nothing.

Only platforms CI really builds are released. The Flatpak (`dist-scripts/flathub/`), the PortMaster port
(`dist-scripts/portmaster/`), Android and iPad have no CI job; see [Flatpak packaging](flatpak-steam-deck.md).
Retail game assets must never be packaged.

## Internet play

The main menu's Battle.net button plays over Epic Online Services (EOS) only in a build linked against Epic's
proprietary C SDK (`EOS=1`). Both release jobs build with it when the repository has the EOS inputs, and without it
otherwise:

- **Not set up** (no `EOS_SDK_REPOSITORY` variable): the jobs build `EOS=0`, the run shows the warning "No internet
  play", and the release's Battle.net button says "Internet play requires an EOS-enabled build."
- **Set up**: each job checks out the private SDK mirror with a read-only deploy key, runs
  `dist-scripts/eos/prepare_release.py`, which accepts only the pinned SDK archive and writes the player config
  `data/eos/eos.cfg` from the five `OWW_EOS_*` secrets, and builds with `EOS=1 EOS_CONFIG_FILE=data/eos/eos.cfg`.
  `package.sh` calls `dist-scripts/eos/bundle.sh`, which adds the SDK runtime (`lib/libEOSSDK-Linux-Shipping.so`,
  `EOSSDK-Win64-Shipping.dll` beside the exe), `share/warcraft-3/eos.cfg` and Epic's notices in `licenses/EOS/` to
  every archive, the AppImage and the installer, and fails if one of them is missing. All of them are entries the
  updater accepts, so existing copies get internet play with their next update. A missing secret, a wrong archive
  or a mirror that cannot be read fails the job; it never quietly releases without EOS.

What the owner sets up once, and the names of the variables and secrets, are in
[EOS packaging](architecture/epic-online-services.md#github-release-builds). `bundle.sh` also refuses an `EOS=0`
package whose `build/` still holds a runtime or `eos.cfg` from an earlier EOS build, so a developer's credentials
never ship by accident.

On Linux, Epic's `libEOSSDK-Linux-Shipping.so` prints `Shutdown handler: initialize.` to stdout from its own
initializer, before `main` runs, and `Shutdown handler: cleanup.` at exit, so an EOS build's `openwarcraft3 -version`
prints three lines with the version in the middle. The release job's version checks therefore look for a line that is
exactly the version (`grep -qx`) instead of comparing the whole output; v0.4.0, the first EOS release, failed the old
check. Seen with `gdb -batch -ex 'break printf' -ex run -ex bt --args build/bin/openwarcraft3 -version`: the caller is
the SDK's init code, called from `_dl_init`.

The Linux job installs its packages with `apt-get` rather than `.github/actions/linux-deps`: that action's cache
restores files without registering their packages, and `dist-scripts/linux/bundle_media.py` asks dpkg for each
bundled library's package to copy its copyright notice. A release build has no `WERROR=1`: CI gates warnings on the
same runner images, and a tag should not fail because a runner's compiler changed since the last CI run.

## The Linux build

A Linux program needs the glibc it was built against or a newer one, so the Linux files are built on an old system:
`release.yml`'s `linux` job runs in the `ubuntu:22.04` container (glibc 2.35; the runner's own Ubuntu 24.04 has 2.39),
and full CI's `release build (Linux)` job builds and packages in the same image. Both install
`tools/ci/apt-packages.txt` with plain `apt-get` (the container starts bare and as root, without `sudo` or the
`linux-deps` cache); the release job first installs `git` and `openssh-client` for its checkouts. The AppImage
bundles that image's SDL2 (2.0.20). The other CI jobs and `tools/ci/Dockerfile` stay on Ubuntu 24.04.

The same build in Docker, as the job runs it:

```sh
docker run --rm -v "$PWD:/src:ro" ubuntu:22.04 bash -c 'apt-get update && \
  grep -v "^#" /src/tools/ci/apt-packages.txt | xargs env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends && \
  cp -r /src /work && cd /work && rm -rf build && bash dist-scripts/ffmpeg/build.sh && \
  PKG_CONFIG_PATH=$PWD/build/ffmpeg/lib/pkgconfig make -j"$(nproc)" BUILD=release FFMPEG=1 WERROR=1 build && \
  bash dist-scripts/linux/package.sh dev dist'
```

`recomplauncher.json`'s `system.linux.glibc` says 2.35, the image's glibc; it changes with the image.

## Verification

```sh
gh run list --repo saschb2b/open-work-work --workflow release.yml --limit 5
gh release view vX.Y.Z --repo saschb2b/open-work-work --json assets,url
gh release download vX.Y.Z --repo saschb2b/open-work-work --dir DIR
(cd DIR && sha256sum -c SHA256SUMS.txt)
curl -sL https://github.com/saschb2b/open-work-work/releases/latest/download/update.json
```

Check that all seven assets are listed with nonzero sizes and their checksums pass, and that the latest `update.json`
names the new version. Check `./Open-Work-Work-X.Y.Z-x86_64.AppImage -version`, and start it once against your own data
with a bounded `+com_frame_limit` run; install `Open-Work-Work-X.Y.Z-Setup.exe` on Windows and start it from the Start
menu. A copy of the previous release started without
`+com_frame_limit` offers the update in its main menu.

To rebuild an existing tag after fixing the workflow, dispatch it manually. `publish=true` requires the same
full CI evidence on the tagged commit and replaces matching assets. Use `publish=false` for a diagnostic build,
including on older tags without qualifying CI records.

```sh
gh workflow run release.yml --repo saschb2b/open-work-work --ref main -f tag=vX.Y.Z -f publish=true
```
