# GitHub Releases

## Release flow

Pull requests target `dev`; `main` only fast-forwards at a release. Every pull request adds its
player-facing entry under `## Unreleased` in `CHANGELOG.md`.

1. On `dev`, rename `## Unreleased` to `## X.Y.Z (YYYY-MM-DD)` and open a fresh empty `## Unreleased`
   above it. Merge that release commit through a pull request once CI passes.
2. Fast-forward `main` to `dev`, then push an annotated tag:

   ```sh
   git fetch origin
   git checkout main && git merge --ff-only origin/dev
   git tag -a vX.Y.Z -m "Open Work Work X.Y.Z"
   git push origin main vX.Y.Z
   ```

   If the fast-forward fails, `main` has commits `dev` lacks; stop and resolve that instead of forcing.
3. The tag triggers [release.yml](https://github.com/saschb2b/open-work-work/blob/main/.github/workflows/release.yml).
   It builds the Linux and Windows release archives, then publishes the GitHub release with the
   `## X.Y.Z` section of `CHANGELOG.md` as its notes. The publish job fails if that heading is missing.

| Asset | Contents |
| --- | --- |
| `openwarcraft3-linux-x64.tar.gz` | `bin/`, `lib/`, `share/` and the bundled FFmpeg media libraries |
| `openwarcraft3-windows-x64.zip` | Executable, game modules, MinGW runtime closure and share tree |

The fork's release workflow does not produce Flatpak, macOS or EOS-enabled artifacts yet. See
[Flatpak packaging](flatpak-steam-deck.md) and [EOS packaging](architecture/epic-online-services.md#github-release-builds)
for those runtime contracts. Retail game assets must never be packaged.

## Verification

```sh
gh run list --repo saschb2b/open-work-work --workflow release.yml --limit 5
gh release view vX.Y.Z --repo saschb2b/open-work-work --json assets,url
gh release download vX.Y.Z --repo saschb2b/open-work-work --dir DIR
```

Check that both assets are listed with nonzero sizes, unpack the Linux archive, and start it once against your
own data with a bounded `+com_frame_limit` run.

To rebuild an existing tag after fixing the workflow, dispatch it manually. `publish=true` uploads the assets to
that tag's release; `publish=false` only builds:

```sh
gh workflow run release.yml --repo saschb2b/open-work-work --ref main -f tag=vX.Y.Z -f publish=true
```
