---
name: pr-description
description: Write, review or tighten an Open Work Work PR description. Use before opening, updating or reviewing one. Validate with check_pr_description.py.
---

# Pull request descriptions

Give reviewers the outcome first. Title ≤80 characters in the user's words. Skip paths, jargon, boilerplate
and implementation narrative. Link the subsystem doc. Aim for 80–220 prose words, maximum 300, paragraphs
under 60. Exclude URLs, images, table separators and fenced code. [Template](../../../docs/pull-requests.md#template).

1. Open with the problem and result in 1–2 sentences (10–50 words). Repeat closing keywords per issue
   (`Fixes #41, fixes #42`).
2. `## What changed` gets 2–6 bullets with bold leads, one outcome each, about 40–100 words.
3. `## Proof` gets evidence below. Give each change its own row and short caption. Only trivial docs
   or chores may omit proof with `--no-proof`.
4. `## Checked` gets 2–6 ticked checks actually run (reproducer, suite counts, lint, ROC/TFT,
   visual or performance runs, CI as applicable).
5. Include `**Network and saves:**` with both impacts and any version bumps. Disclose limitations under
   `**Follow-ups:**` or `## Decision for the owner`.

## Proof rules

- **Screenshots/GIFs are mandatory for anything visible on screen:** HUD, command cards, icons, tooltips,
  cursors, menus/lobbies, unit models/portraits/animations/deaths, projectiles, VFX, Fog of War, terrain,
  lighting, and editor views must use inspected whole frames from `oww shot START --base` with matching
  script, map/screen, edition, resolution and frame — never substitute a text-only Before/After table.
  Use `oww compare A B [C]`. Add Retail 1.29.2 for parity and GIF for motion. Never upload extracted assets
  or archive contents. Open a draft for N, then `oww media N before.jpg after.jpg [retail.jpg]` and paste
  its pr-media table pinned to a 40-character SHA. See [pictures](../../../docs/pull-requests.md#pictures).
- **Measured tables are for performance, memory, and startup:** Before | After | Delta, same build mode
  (usually release), exact map, command, flags and hardware.
- **Text behavior tables are only for genuinely non-visual changes:** backend, networking, audio-only,
  tooling, or pure simulation logic with nothing visible on screen (compact Before/After behavior table,
  failing-then-passing test, or 3–5 lines of command output).

## Validate before opening or updating the PR

Run `python3 .claude/skills/pr-description/scripts/check_pr_description.py --title "<title>" <draft.md>`.
The checker inspects `git diff origin/dev...HEAD` and rejects text-only proof whenever UI, HUD, menu,
renderer, or editor files changed (pass `--require-media` on other visible gameplay PRs, or
`--nonvisual-reason "<why>"` only when a touched visual file truly has no visible change). Fix every
error before publishing. Follow [merge rules](../../../docs/pull-requests.md#merging).
