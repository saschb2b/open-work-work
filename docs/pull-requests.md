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

`tools/pr_merge.py N` merges, never `gh pr merge` by hand. It refuses, and says why, while the branch lacks a
commit of `dev` (merge `origin/dev` into it, push, let CI run on the result), while a check is failing or still
running, while `dev`'s own last CI run is red (`--fixes-dev` for the pull request that repairs it), or while the
description holds an open "Decision for the owner" (`--owner-decided` once the owner has answered).
`tools/pr_merge.py --check N` only reports.

A green pull request proves its own head, not `dev` after the merge. On 2026-12-06 seven green pull requests were
merged within seven minutes; one had renamed a struct field another one used, and `dev` stopped compiling while
later merges kept going in on top. An hour later a pull request was merged two minutes before its Linux tests
finished: they failed, on a test that another merge had broken (`ForceEnumPlayers` skipping empty slots under a
test that enumerated every player), and `dev` was red again. With several pull requests ready: merge one, merge
`dev` into the next, wait for its CI, merge it.

**When `dev` is red**, nothing else merges until it is repaired. Look for an open repair before writing one
(`gh pr list --base dev --search "Fix dev in:title"`): the first break was repaired twice, by two agents four
minutes apart. A repair is a pull request of its own, titled `Fix dev: ...`, holding only the repair, and merged
with `tools/pr_merge.py N --fixes-dev`.
