# Pull request descriptions

A pull request's description lets a human reader grasp the problem, the change and its proof in under a minute. Follow
the `pr-description` skill ([.claude/skills/pr-description/](https://github.com/saschb2b/open-work-work/blob/dev/.claude/skills/pr-description/SKILL.md))
and check drafts with `python3 .claude/skills/pr-description/scripts/check_pr_description.py --title "<title>" <draft.md>`.
The mechanism (root cause, design, file by file) belongs in the commits and `docs/`; link the doc section instead of
retelling it.

**Word budget (prose only, excluding URLs, images and code blocks):** 10–50 words for the upfront TL;DR before the
first `##` heading; 80–220 words target total (300-word hard cap); keep paragraphs under 60 words.

## Template

```markdown
<1-2 plain sentences: what was broken or missing, and what a player/user sees now.> Fixes #41, fixes #42.

## What changed

- **<Player- or user-facing change>:** <one crisp line; link to `docs/...` for detail>.
- **<Second logical change>:** <one crisp line>.

## Proof

<!-- Visual change (whole frames on pr-media): -->
<map or screen>, <ROC/TFT>, <resolution>, frame <N>:

| Before | After | Retail 1.29.2 |
| --- | --- | --- |
| ![before](https://raw.githubusercontent.com/saschb2b/open-work-work/<pr-media sha>/pr-N/x-before.jpg) | ![after](https://raw.githubusercontent.com/saschb2b/open-work-work/<pr-media sha>/pr-N/x-after.jpg) | ![retail](https://raw.githubusercontent.com/saschb2b/open-work-work/<pr-media sha>/pr-N/x-retail.jpg) |

<One line on what to look at, if it is not obvious.>

<!-- Performance optimization (measured Before / After / Delta table): -->
| Metric | Before | After | Delta |
| --- | ---: | ---: | ---: |
| Frame time (p95) | 18.4 ms | 11.2 ms | -39% |

## Checked

- [x] `<reproducer test>` failed before the fix, passes now
- [x] `make test-<suite>`: N/N
- [x] `make lint`
- [x] The shots or benchmarks above, ROC and TFT

**Network and saves:** <unchanged | what changed, the version bumped>.
**Follow-ups:** <if any>.
```

- **Title:** the change in a player's words, under 80 characters.
- **Closing issues:** GitHub closes only a number that follows its own keyword: `Fixes #41, fixes #42`. "Fixes #41
  and #42" closes #41 alone.
- **One idea per row:** each picture row or bullet shows one change. Several changes get several rows, each with its
  short caption.
- **Proof by change type:** anything a player can see on screen (HUD/command cards, icons, tooltips, cursors,
  menus/lobbies, unit visuals/animations/deaths, projectiles, VFX, Fog of War, terrain, lighting, editor views)
  **must** include whole-frame Before | After (| Retail 1.29.2) shots or a GIF on `pr-media` — never substitute a
  text-only Before/After table. Performance/memory work gets a measured `Metric | Before | After | Delta` table with
  the exact run command. Text behavior tables or command snippets are only for genuinely non-visual backend,
  networking, audio-only, or tooling changes. `check_pr_description.py` inspects `git diff origin/dev...HEAD` and
  rejects text-only proof when UI, HUD, menu, renderer, or editor files changed (use `--nonvisual-reason "<why>"`
  only for internal refactors or perf changes with identical output, and `--require-media` on visual gameplay PRs).
  Only trivial doc/chore PRs omit `## Proof` (`--no-proof`).
- **Changelog:** a change a player sees adds one new file, `changelog.d/<area>/<topic>.md`, holding its entry (a bold
  lead sentence, then a line or two; the folder's `README.md` has the format and the areas). Never edit `CHANGELOG.md`: a list every
  pull request appends to conflicts with every other open pull request, and a file of one's own never does.

## Pictures

- **Whole frames** of the game, from the same scripted run before and after: same map or screen, edition,
  resolution and frame number (`tools/oww.py shot`, `+screenshot N`, [rendering-scene-workflow.md](rendering-scene-workflow.md)).
  A detail (a zoomed preview, a bottom strip) only as an extra row under its whole frame.
- **Maps a tool built** (`maptool -minimap -save`, `-props -save`) go into a scratch home, not your own user folder:
  `maptool ... -save build/pr-home/warcraft-3/Maps/Rebuilt/x.w3m`, then `tools/oww.py shot --home build/pr-home ...`
  (or `APPDATA`/`XDG_DATA_HOME=build/pr-home` on a hand-rolled launch). #58's shots saved theirs into the player's
  own folder by hand and left `Maps\Minimap` and `Maps\Retail` in `%APPDATA%\warcraft-3`.
- **Before** is the base branch's build, not a guess: `tools/oww.py shot ... --base` shoots the same scene with
  the build of the merge-base with `origin/dev` (or `--base REF`), kept in the main checkout's
  `build/baseline/src`, which every worktree shares, and rebuilt incrementally, and prints both pictures with a
  Before | After compare.
- **Side by side and measured:** `tools/oww.py compare before.jpg after.jpg [retail.jpg] [--crop x,y,w,h --zoom N]`
  writes one labelled JPEG and prints the mean and largest difference and the box of the pixels that changed, so a
  claim like "only the minimap moved" is checked rather than eyeballed.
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
tools/oww.py media 49 before.jpg after.jpg retail.jpg --prefix minimap   # Before, After, Retail 1.29.2
```

`media` shrinks each picture to a JPEG 1280 px wide (a GIF goes up as it is), commits it into `pr-N/` in a private
detached worktree (the main checkout's `build/pr-media-upload`, one for every worktree and taken in turns under a
lock, so no local `pr-media` branch is touched), pushes, starts again from
the new tip when another push won the race, and prints each picture's raw URL pinned to that commit,
`https://raw.githubusercontent.com/saschb2b/open-work-work/<sha>/pr-N/<name>.jpg`, plus the Markdown table for
`## Proof`. A pinned URL never changes when `pr-media` moves on. It refuses files of the game's data folder and of
archive types. More rows: pass the files row by row (`--labels Before,After` for two columns). The pull request
number is known once it is opened: open it, run `media`, then `gh pr edit N --body-file …`.

## Merging

Most open pull requests used to conflict with `dev` at any time, and each merge sent every working agent back to
rebase and re-test. Nearly all of those conflicts were two shared lines: the entry every pull request added at the
top of `CHANGELOG.md`, and the save version every save-changing pull request raised by one. The rules below remove
the first and settle the second once per pull request.

- **The changelog entry is its own file**, `changelog.d/<area>/<topic>.md`
  ([changelog.d/README.md](https://github.com/saschb2b/open-work-work/blob/dev/changelog.d/README.md)).
- **`dev` moving is not an event.** Do not update, re-test or re-review an open branch because another pull request
  merged, and do not tell working agents that `dev` moved. A red `X` on someone else's merge is not yours either.
- **Ship automatically when done:** once a task is verified, always commit, push, open the pull request against `dev`,
  and arm auto-merge without waiting to be asked, unless blocked or holding for a "Decision for the owner".
- **Arm the pull request as soon as it is open:** `python3 tools/pr_merge.py --arm N`. It turns on GitHub's
  auto-merge with a merge commit, and GitHub merges once the checks of the head commit pass. The repository ruleset
  "dev: CI must pass" requires seven checks (changes, scripts, lint, docs, Linux build and test, Linux and Windows
  release builds). [Conditional jobs](checks.md#ci-is-the-gate) report skipped when unnecessary, which satisfies
  the rule. Routine PRs run script and documentation checks inside lint. Drafts get the build checks when
  marked ready. macOS and WebAssembly run on platform PRs and are mandatory for release.
  "Require branches to be up to date" is off. So
  auto-merge waits for the last push's checks, however late they come, and nobody has to stay to press merge. A
  later push keeps it armed and starts the wait again. An open pull request that is not a draft counts as finished:
  one still being worked on is opened with `gh pr create --draft` and marked `gh pr ready N` when done, or a green
  intermediate push merges half of it. `--arm` refuses a draft, another base, a red `dev` and an
  open "Decision for the owner"; arm such a pull request once that is settled.

  Pull requests piled up green and unmerged while the rule was "merge by hand when green, never `--auto`": the
  agent that opened one usually ended its session before CI finished. `--auto` was banned because, without
  required checks, it merged at once; the ruleset (2026-12-06) is what makes it wait.
- **A branch meets `dev` only on a conflict.** GitHub does not merge a conflicting pull request. Merge `dev` in
  once, resolve, run the suites for the files that overlapped and push; the pull request stays armed:

  ```sh
  git fetch origin dev && git merge origin/dev     # never rebase; shared history is not rewritten
  ```

  CI's run on a pull request built the branch merged into `dev` as `dev` was at that push; re-running a job
  repeats that same merge, only a new push takes in a newer `dev`. Two pull requests that change the same file
  without a textual conflict both merge; if together they break `dev`, `dev`'s own run says so and the one that
  merged last fixes forward at once.
- **Save version.** If both sides raised `save_version`, the merging branch takes `dev`'s number + 1 (native and
  browser) and keeps both paragraphs in [save-load.md](games/warcraft-3/save-load.md). This is the one renumbering
  the pull request gets.
- **Entries still in `CHANGELOG.md`.** A branch from before `changelog.d/` conflicts there; `.gitattributes` makes a
  local `git merge origin/dev` keep both sides' lines. Check the result reads as whole entries.
- **The hourly sweep.** A Claude Code cloud routine, "open-work-work: PR sweep" (the owner's, at
  claude.ai/code/routines; at minute 7 of every hour), arms every open pull request into `dev` that is not armed,
  and merges `origin/dev` into each conflicting one, resolves the conflict and pushes. It skips drafts, releases,
  forks and an open "Decision for the owner"; a conflict it cannot resolve with confidence gets one comment naming
  the files. It never force-pushes, rebases or merges without `--auto`. In Claude Code's cloud, GitHub's GraphQL
  API is blocked, so `gh pr ...` and `pr_merge.py` fail there; a cloud session arms a pull request through REST,
  `gh api -X PUT repos/saschb2b/open-work-work/pulls/N/ccr/auto_merge -f merge_method=merge`. Its rules are its prompt on the routine; a
  rule here that changes how conflicts are resolved goes into that prompt too.
- **A red `dev`.** Auto-merge does not look at `dev`'s own run. Whoever's merge turned it red fixes forward at
  once (`gh run list --branch dev --workflow CI --event push --limit 1`). A pull request that depends on another is armed only
  after that one has merged.
- **Merging by hand now** stays possible: `tools/pr_merge.py N` checks and merges at once. It refuses on a
  conflict; on a file both sides changed (it lists them); while a check on the head commit is failing, still
  running or not started; while `dev`'s last push run is red (`--fixes-dev` for its fix); and while the description
  holds an open "Decision for the owner" (`--owner-decided` once the owner has answered). `--check N` only reports.
  **The checks that count are those of the head commit.** A push starts them again, and the green run of the
  commit before says nothing about the new one: on 2026-12-06 `dev` broke twice in two hours, both times by a merge
  made before its own checks had finished. #79 was merged eight seconds after the push that merged `dev` into it,
  and all three builds of that commit then failed; #92 was merged two minutes before its Linux tests failed.
