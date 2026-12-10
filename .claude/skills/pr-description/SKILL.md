---
name: pr-description
description: Write, review, or tighten a human-friendly Open Work Work pull request description with an explicit word budget, inverted-pyramid hierarchy (short upfront issue/outcome, scannable details, concrete Proof via pr-media screenshots or Before/After performance tables, Checked list, and Network/saves line), and validate it with check_pr_description.py. Use whenever opening, editing, or reviewing a pull request description.
---

# Pull request descriptions

Write PR descriptions for a human reviewer reading in under a minute: **problem and outcome first**, then scannable
details, then **concrete proof** (screenshots on `pr-media` or measured Before/After tables), then checks. The
mechanism (root cause, file-by-file edits, internals) belongs in the commits and `docs/` — link to the doc instead of
retelling it.

## Word budget

Count **human prose words** (excluding URLs, Markdown image tags, table separator rows, and fenced code blocks):

| Section | Budget | Goal |
| --- | --- | --- |
| Title | <= 80 chars | Plain player/user words, no file paths or commit-type jargon |
| Upfront TL;DR (above first `##`) | **10–50 words** (1–2 sentences) | State the actual issue and what changes now; put `Fixes #N` here |
| `## What changed` | **2–6 bullets**, ~40–100 words | Slightly more granular, grouped by behavior/effect with bold lead-ins |
| `## Proof` | Table + 1–2 caption lines | Visual Before/After on `pr-media`, perf Before/After/Delta, or behavior proof |
| `## Checked` | 2–6 ticked checkboxes | Reproducer, test suite counts, visual/perf runs, CI |
| **Total prose** | **Target 80–220 words; hard cap 300 words** | If you hit the cap, cut filler or move detail into `docs/` |

Keep paragraphs under 60 words. If a sentence explains *how* a C function was refactored line by line, delete it — the
diff already shows that.

## Structure and template

```markdown
<1-2 plain sentences: what was broken or missing, and what the player/user gets now.> Fixes #41, fixes #42.

## What changed

- **<Player- or user-facing change>:** <one crisp line; link to `docs/...` for deep detail>.
- **<Second logical change>:** <one crisp line>.

## Proof

<!-- Pick the proof block(s) that fit this PR; delete the others. -->

**Visual (UI / rendering / gameplay)** — `<map or screen>, <ROC/TFT>, <resolution>, frame <N>`:

| Before | After | Retail 1.29.2 |
| --- | --- | --- |
| ![before](https://raw.githubusercontent.com/saschb2b/open-work-work/<40-char-sha>/pr-N/before.jpg) | ![after](https://raw.githubusercontent.com/saschb2b/open-work-work/<40-char-sha>/pr-N/after.jpg) | ![retail](https://raw.githubusercontent.com/saschb2b/open-work-work/<40-char-sha>/pr-N/retail.jpg) |

<One line pointing out what to look at, if not obvious.>

**Performance** — `<command / map / build flags / hardware>`:

| Metric | Before | After | Delta |
| --- | ---: | ---: | ---: |
| Frame time (p95) | 18.4 ms | 11.2 ms | -39% |
| Terrain draw calls | 412 | 196 | -52% |

**Behavior / tooling** — `<short Before/After table or 3-5 line command output showing the fix>`.

## Checked

- [x] `<reproducer test>` failed before the fix, passes now
- [x] `make test-<suite>`: N/N
- [x] `make lint`
- [x] Shots/benchmarks above (ROC and TFT where relevant)

**Network and saves:** <unchanged | what changed and version bumped>.
**Follow-ups:** <issue links, or omit this line if none>.
```

## Proof rules

Every PR needs concrete evidence matching its change:

1. **Visual, UI, renderer, or visible gameplay changes:**
   - Capture whole frames from the **same scripted run** before and after (`tools/oww.py shot` or `+screenshot N`;
     same map/screen, edition, resolution, frame). Include a `Retail 1.29.2` column when matching retail is the goal,
     and a GIF when motion is the point.
   - Resize to JPEG, ~1280 px wide, quality ~85. Never commit extracted retail assets or archive contents.
   - Upload to the orphan `pr-media` branch under `pr-N/` and embed with the **40-character commit SHA** (never a
     floating `pr-media` branch URL):
     ```sh
     git fetch origin pr-media
     git worktree add -B pr-media build/pr-media origin/pr-media
     mkdir -p build/pr-media/pr-N && cp shots/*.jpg build/pr-media/pr-N/
     git -C build/pr-media add pr-N && git -C build/pr-media commit -m "pr-N: before and after shots"
     git -C build/pr-media push origin pr-media
     git -C build/pr-media rev-parse HEAD
     ```
   - Open the PR first to get `N`, push to `pr-media`, then update the body with `gh pr edit N --body-file <file>`.
2. **Performance, memory, or startup optimizations:**
   - Include a **Before | After | Delta** Markdown table with real numbers from the same build mode (usually
     `BUILD=release`), plus the exact map/command so anyone can reproduce it.
3. **Gameplay logic, network, saves, tools, or refactors with no visual change:**
   - Show a compact Before | After behavior table, failing-then-passing test output, or CLI snippet under `## Proof`.
   - Pure doc-only or trivial chore PRs may omit `## Proof` if `--no-proof` is warranted, keeping the TL;DR and
     `## Checked` crisp.

## Human-friendly writing checks

- **Lead with the "why", not the diff:** say "Peasants stalled beside depleted gold mines; they now return to idle
  and alert the player" instead of "Refactored `G_HarvestThink` in `s_harvest.c` to add a branch on line 214."
- **One idea per row / bullet:** multiple visual changes get multiple table rows, each with its own short caption.
- **Correct GitHub closing keywords:** repeat the keyword before every issue (`Fixes #41, fixes #42`, never
  `Fixes #41 and #42`, which leaves `#42` open).
- **No filler:** skip boilerplate ("This PR aims to...", "In order to improve...", "As requested..."), long file
  lists, and comparisons to unrelated engines.
- **No hidden caveats:** if something is out of scope or needs an owner decision, put it cleanly in `**Follow-ups:**`
  or `## Decision for the owner`.

## Validate before opening or updating the PR

Run the bundled validator on your draft description file before calling `gh pr create` or `gh pr edit`:

```sh
python3 .claude/skills/pr-description/scripts/check_pr_description.py --title "<PR title>" <draft.md>
```

Fix every error it prints (word budget, TL;DR length, missing sections, unpinned `pr-media` URLs, broken `Fixes #A
and #B` syntax, or oversized paragraphs) before publishing. Full project PR and merging rules live in
[docs/pull-requests.md](../../../docs/pull-requests.md).
