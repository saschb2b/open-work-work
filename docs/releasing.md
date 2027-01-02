# GitHub Releases

## Release flow

Pull requests target `dev`; `main` only fast-forwards at a release. Every pull request adds its
player-facing entry as its own file in `changelog.d/` (`changelog.d/README.md` says why and how). The release skill
([.claude/skills/release/](https://github.com/saschb2b/open-work-work/blob/dev/.claude/skills/release/SKILL.md))
walks an agent through the same steps.

1. On a branch from `dev`, run `python3 tools/changelog.py release X.Y.Z`: it folds every `changelog.d/` file and
   what is still under `## Unreleased` into `## X.Y.Z (YYYY-MM-DD)`, one `### ` heading per area, opens a fresh
   empty `## Unreleased` above it and deletes the files. Pick the release's `### Highlights`, merge near-duplicates,
   and write the players' notes, `docs/releases/<tag>.md`, as [Release notes](releases/overview.md) says.
   Include the [parity evidence review](#parity-release-check) in the release PR.
2. Use a same-repository branch named `release/X.Y.Z` and the exact title `Release X.Y.Z`. **Merging this
   PR into `dev` authorizes publication.** Keep it in draft until the owner has requested publication and the
   parity review is complete. A preparation-only change must not auto-merge under this name.
3. [Release](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/release.yml) starts on
   the merged PR. Follow the run for its merge SHA. There is no separate CI dispatch, local push or Publish button.

   - The candidate job verifies the branch, title, merge commit, newest changelog version and notes page.
     It rejects leftover changelog entries, rebuilds parity from a fresh paginated GitHub snapshot and
     runs the site tests. If another change landed before the release merge, fold its entry into the
     notes and review it in a follow-up release PR.
   - The reusable CI workflow runs scripts, lint, docs, Linux tests, sanitizers and WebAssembly. Release builds
     Linux, Windows, Android and PortMaster packages once with the numbered version, warnings as errors and the configured
     online services. Windows runs its platform tests on that build. No second set of `dev` packages is needed.
   - The publisher [checks the actual Windows ZIP](updates.md#testing) with the 0.16.0 and current updaters.
     Both must extract identical files before the release can go live.
   - Only after those jobs succeed does the publisher prepare the manifest, checksums and notes (with a note at the top
     that the macOS app is still being built and a link to the last release that has it), verify
     ancestry and atomically fast-forward `main` and create the annotated tag. It publishes the tested files.
     The Actions token does not start workflows from its own pushes, so the publisher explicitly dispatches
     `docs.yml` and `macs.yml` on `main`. Later merges on `dev` stay out of this release.
   - [Macs](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/macs.yml) builds the macOS
     Apple Silicon DMG and RecompLauncher ZIP on `macos-15`, runs `make test-macos`, and runs
     `tools/release_macs.py add` to upload them to the existing GitHub release, update `SHA256SUMS.txt` and remove the
     pending notice. Because GitHub's hosted `macos-15` runners can be unavailable for hours and drop jobs before their
     first step, [Macs again](https://github.com/saschb2b/open-work-work/blob/dev/.github/workflows/macs-again.yml)
     automatically reruns failed Macs jobs (up to 48 attempts when GitHub drops a job before step 1, or 3 attempts on a
     real failure). While a release is waiting for its macOS files, the download page offers the last release that has
     them and notes that the newest release is still building for macOS.

   If a runner fails, rerun failed jobs on the same Release run. A retry accepts an existing tag only when
   it is annotated and both it and `main` resolve to the original commit. For a code fix before promotion,
   put the fix in a fresh `release/X.Y.Z` PR with the same title, review the updated scope and merge again.
   After promotion, ship code changes under a new version. Never move a tag or force a push.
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

**Before arming auto-merge**, check the release PR head in a clean checkout. Follow
[Build and check](website.md#build-and-check) in a fresh output directory using the
[paginated GitHub snapshot](website.md#parity-evidence) for assembly.
Run `python3 tools/oww.py build test-site`. The offline build omits the issue chart and area table.
Check the generated homepage and `/parity/` against the snapshot and reviewed sources. Both pages must
agree on the case count, open reports, high priority and measurement totals. Check the UTC snapshot date,
issue chart, area table, history totals, new release marker and changed cases with their proof links.
Stop if any input is missing or stale, or a check fails. Fix source errors through `dev` and repeat the
checks on the new candidate.

**Before declaring the release complete**, set `candidate` to the PR’s full merge SHA. Repeat the local
assembly on that exact commit and confirm both jobs of `docs.yml` succeeded for that SHA on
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
| `Open-Work-Work-X.Y.Z-macos-arm64.dmg` | **macOS (Apple Silicon) download** (attached asynchronously by `macs.yml`). Drag-to-Applications disk image holding the ad-hoc signed `Open Work Work.app` bundle (bundled SDL2, LGPL FFmpeg, map editor preview and optional EOS; [macOS build](macos-build.md)) |
| `Open-Work-Work-X.Y.Z-ipad-arm64.ipa` | **iPadOS (ARM64) download** (attached asynchronously by `macs.yml`). Ad-hoc signed IPA for sideloading (AltStore/SideStore) with launcher, touch controls, minimp3 music and optional iOS EOS (`EOSSDK.framework`, `eos.cfg`, `licenses/`; [iPad packaging](https://github.com/saschb2b/open-work-work/blob/dev/packaging/ipad/README.md)) |
| `Open-Work-Work-X.Y.Z-android-arm64.apk` | **Android ARM64 download** (attached when [Android signing](#android-signing) secrets are set). Signed, 16 KB page-aligned APK for Android 8+ gaming handhelds, tablets, and phones (SDL2, GLES3, MPQ importer, launcher icons, and leanback banner; [Android](android.md)) |
| `Open-Work-Work-X.Y.Z-portmaster-aarch64.zip` | **PortMaster ARM64 download.** Ready-to-install archive for `aarch64` Linux handhelds (ArkOS, muOS, ROCKNIX, JELOS, Knulli): `open-work-work.sh`, GLES3 `openwarcraft3.aarch64`, engine modules, dereferenced LGPL FFmpeg libraries, ISO/MPQ importer tools, cover art, and notices ([PortMaster](portmaster.md)) |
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
- **Contents:** `--disable-everything --disable-autodetect` plus only the AVI, MP3, WAV and Ogg demuxers, the MPEG-4,
  MP3, PCM/ADPCM WAV, WebP, MJPEG, VP9 and Vorbis decoders and their parsers; no assembly (no `nasm`) and no threads. The script stops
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

Only platforms CI really builds are released. The Flatpak (`dist-scripts/flathub/`) has no CI job;
see [Flatpak packaging](flatpak-steam-deck.md). The macOS and iPad jobs run in `.github/workflows/macs.yml`
and attach their artifacts to each release once built.
Retail game assets must never be packaged.

## PortMaster build

The `portmaster` job runs `dist-scripts/portmaster/build.sh` inside the pinned `debian/eol:bullseye`
cross-compilation container (`dist-scripts/portmaster/Dockerfile`, `crossbuild-essential-arm64`, glibc 2.31,
SDL2 2.0.14). It builds the same pinned LGPL FFmpeg tarball (`dist-scripts/ffmpeg/build.sh` with
`CROSS_PREFIX=aarch64-linux-gnu-`), compiles Open Work Work with `BUILD=release GL_BACKEND=gles3 MSAA=0
FFMPEG=1 WERROR=1 OWW_VERSION=$VERSION`, packages `Open-Work-Work-X.Y.Z-portmaster-aarch64.zip` with no
symlinks (for FAT32/exFAT SD card compatibility), and verifies archive layout, ELF `AArch64` headers,
`GLIBC_2.30` ceiling, `NEEDED` library closure, `qemu-aarch64 -version`, and runtime LGPL FFmpeg licenses via
`dist-scripts/portmaster/verify.py` ([PortMaster](portmaster.md)).

## Android signing

The `android` job builds `Open-Work-Work-X.Y.Z-android-arm64.apk` with the pinned SDK (`platforms;android-35`,
`build-tools;35.0.1`, `ndk;28.2.13676358`, `SDL2-2.32.10`) using `tools/android/build_probe.py --game --release`
([Android release signing](android.md#release-apk-builds-and-signing)).

- **Secrets set (`ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, optional `ANDROID_KEY_ALIAS`):** the APK is
  signed with the release keystore, verified with `apksigner verify` and `zipalign -c -P 16 4`, uploaded to `publish`,
  listed in `SHA256SUMS.txt`, and attached to the GitHub Release.
- **Secrets absent:** the job still builds and verifies the release-mode APK with an ephemeral debug key, emits a
  warning, and skips uploading the artifact so an unsigned or debug-signed APK is never published to a GitHub Release.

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
bundled library's package to copy its copyright notice. Release builds use `WERROR=1` on all three platforms.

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

Check that all release assets have nonzero sizes, that all listed checksums pass and that the latest `update.json`
names the new version. Check `./Open-Work-Work-X.Y.Z-x86_64.AppImage -version`, and start it once against your own data
with a bounded `+com_frame_limit` run; install `Open-Work-Work-X.Y.Z-Setup.exe` on Windows and start it from the Start
menu. A copy of the previous release started without
`+com_frame_limit` offers the update in its main menu.

For a failed publication, retry the original Release run so it retains the tested artifacts. The older
tag and manual rebuild paths require separate nightly or manual full CI on the tagged commit to publish.
`publish=true` replaces matching assets. Use `publish=false` for a diagnostic build,
including on older tags without qualifying CI records.

```sh
gh workflow run release.yml --repo saschb2b/open-work-work --ref main -f tag=vX.Y.Z -f publish=true
```
