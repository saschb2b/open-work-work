# Pull request descriptions

A pull request's description lets a reader grasp the change and its value in a minute, mostly from the pictures. It
is short. The mechanism (root cause, design, file by file) belongs in the commits and the docs; the description links
the doc section instead of retelling it.

## Template

```markdown
<One or two plain lines: what a player sees change, before and now.> Fixes #41, fixes #42.

**See it**: <the run: map or screen, edition, resolution, frame>.

| Before | After | Retail 1.29.2 |
| --- | --- | --- |
| ![before](https://raw.githubusercontent.com/saschb2b/open-work-work/<pr-media sha>/pr-N/x-before.jpg) | ![after](https://raw.githubusercontent.com/saschb2b/open-work-work/<pr-media sha>/pr-N/x-after.jpg) | ![retail](https://raw.githubusercontent.com/saschb2b/open-work-work/<pr-media sha>/pr-N/x-retail.jpg) |

<One line on what to look at, if it is not obvious.>

**Checked**
- [x] `<reproducer test>` failed before the fix, passes now
- [x] `make test-<suite>`: N/N
- [x] The shots above, ROC and TFT
- [x] CI

**Network and saves:** <unchanged | what changed, the version bumped>.

**Follow-ups:** <if any>.
```

- **Title:** the change in a player's words, under 80 characters.
- **Closing issues:** GitHub closes only a number that follows its own keyword: `Fixes #41, fixes #42`. "Fixes #41
  and #42" closes #41 alone.
- **One idea per row:** each picture row shows one change. Several changes get several rows, each with its caption.
- **Nothing visible changed** (a tool, a refactor, a test): skip **See it** and say in the first lines what it makes
  possible.
- **Changelog:** a change a player sees adds one new file, `changelog.d/<topic>.md`, holding its entry (a bold lead
  sentence, then a line or two; the folder's `README.md` has the format). Never edit `CHANGELOG.md`: a list every
  pull request appends to conflicts with every other open pull request, and a file of one's own never does.

## Pictures

- **Whole frames** of the game, from the same scripted run before and after: same map or screen, edition,
  resolution and frame number (`tools/oww.py shot`, `+screenshot N`, [rendering-scene-workflow.md](rendering-scene-workflow.md)).
  A detail (a zoomed preview, a bottom strip) only as an extra row under its whole frame.
- **Maps a tool built** (`maptool -minimap -save`, `-props -save`) go into a scratch home, not your own user folder:
  `maptool ... -save build/pr-home/warcraft-3/Maps/Rebuilt/x.w3m`, then `tools/oww.py shot --home build/pr-home ...`
  (or `APPDATA`/`XDG_DATA_HOME=build/pr-home` on a hand-rolled launch). #58's shots saved theirs into the player's
  own folder by hand and left `Maps\Minimap` and `Maps\Retail` in `%APPDATA%\warcraft-3`.
- **Before** is the base branch's build, not a guess: build `dev` (or the commit before the fix) into a separate
  `BIN_DIR`, or shoot before changing the code.
- **Retail 1.29.2** column when the change makes the game match retail: a capture of the owner's own install, same
  screen and resolution ([main-menu-rendering.md](games/warcraft-3/main-menu-rendering.md#camera-field-of-view-issue-41)
  says how to capture it and restore the registry).
- **Motion** (an animation, a transition) as a GIF; GitHub plays it inline.
- JPEG, 1280 px wide, quality about 85: a table cell shows about 400 px, and the release notes reuse these files.
- Only pictures of the running game and of retail. Never extracted assets or archive contents (see Never in
  [AGENTS.md](https://github.com/saschb2b/open-work-work/blob/dev/AGENTS.md)).

## The `pr-media` branch

Pictures live on the orphan branch `pr-media`, one folder per pull request (`pr-N/`), never on `dev`. The release
skill takes its notes' pictures from there (`git show origin/pr-media:pr-N/NAME.jpg`).

```sh
git fetch origin pr-media
git worktree add build/pr-media pr-media        # or: git worktree add -B pr-media build/pr-media origin/pr-media
mkdir -p build/pr-media/pr-49 && cp shots/*.jpg build/pr-media/pr-49/
git -C build/pr-media add pr-49 && git -C build/pr-media commit -m "pr-49: before, after and retail shots"
git -C build/pr-media push origin pr-media
git -C build/pr-media rev-parse HEAD              # the <pr-media sha> in the picture URLs
```

Embed by the raw URL at that commit,
`https://raw.githubusercontent.com/saschb2b/open-work-work/<sha>/pr-N/<name>.jpg`, so a later push to `pr-media`
never changes an old description. The pull request number is known once it is opened: open it, push the pictures,
then `gh pr edit N --body-file …`.

## Merging

Most open pull requests used to conflict with `dev` at any time, and each merge sent every working agent back to
rebase and re-test. Nearly all of those conflicts were two shared lines: the entry every pull request added at the
top of `CHANGELOG.md`, and the save version every save-changing pull request raised by one. The rules below remove
the first and settle the second once per pull request.

- **The changelog entry is its own file**, `changelog.d/<topic>.md`
  ([changelog.d/README.md](https://github.com/saschb2b/open-work-work/blob/dev/changelog.d/README.md)).
- **`dev` moving is not an event.** Do not update, re-test or re-review an open branch because another pull request
  merged, and do not tell working agents that `dev` moved. A red `X` on someone else's merge is not yours either.
- **A branch meets `dev` once, when it is about to merge**, and only if it has to:

  ```sh
  git fetch origin dev
  gh pr view N --json mergeable,mergeStateStatus          # CONFLICTING: merge dev in
  git diff --name-only HEAD...origin/dev | sort > build/dev-files      # what dev changed since the branch point
  git diff --name-only origin/dev...HEAD | sort > build/branch-files   # what the branch changes
  comm -12 build/dev-files build/branch-files                          # any line: merge dev in
  ```

  With a conflict or a file both sides changed: `git merge origin/dev` (never rebase; shared history is not
  rewritten), resolve, run the suites for the files that overlapped, push, wait for CI. With neither: merge as it
  is. CI's run on a pull request built the branch merged into `dev` as `dev` was at that push; re-running a job
  repeats that same merge, only a new push takes in a newer `dev`.
- **Save version.** If both sides raised `save_version`, the merging branch takes `dev`'s number + 1 (native and
  browser) and keeps both paragraphs in [save-load.md](games/warcraft-3/save-load.md). This is the one renumbering
  the pull request gets.
- **Entries still in `CHANGELOG.md`.** A branch from before `changelog.d/` conflicts there; `.gitattributes` makes a
  local `git merge origin/dev` keep both sides' lines. Check the result reads as whole entries.
- **Then** `gh pr merge N --merge --match-head-commit <sha>`. `dev` must be green first
  (`gh run list --branch dev --workflow CI --limit 1`) unless the pull request is what fixes it. Watch `dev`'s run
  for your merge: two pull requests that were each green can break together, and the one that merged last fixes
  forward at once.
- **Several ready pull requests** merge one at a time in dependency order; each later one goes through the same
  check after the one before it has merged.
- **`tools/pr_merge.py N` makes these checks and the merge in one step.** It refuses, and says what is missing: on
  a conflict; on a file both sides changed (it lists them); while a check on the head commit is failing, still
  running or not started; while `dev`'s last CI run is red (`--fixes-dev` for its fix); and while the description
  holds an open "Decision for the owner" (`--owner-decided` once the owner has answered). `--check N` only reports.
  **The checks that count are those of the head commit.** A push starts them again, and the green run of the
  commit before says nothing about the new one: on 2026-12-06 `dev` broke twice in two hours, both times by a merge
  made before its own checks had finished. #79 was merged eight seconds after the push that merged `dev` into it,
  and all three builds of that commit then failed; #92 was merged two minutes before its Linux tests failed.
