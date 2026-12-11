---
paths:
  - "docs/**"
---

# Documentation

For everything under `docs/`. [docs/documentation-guide.md](../../docs/documentation-guide.md) has what to capture,
the recommended shape and the completion checklist.

- **Documentation is part of the task, not optional cleanup.** Any fact that required looking through code, authoritative game data,
  runtime logs, history, issues/PRs, or external references must be written into reusable agent-facing documentation before finishing.
- Capture the answer a future agent would otherwise have to reconstruct: ownership and data flow, schema/field meanings, defaults and
  sentinels, lookup chains, version differences, exact diagnostic commands, confirmed root cause, and misleading approaches to avoid.
- When implementing or changing a feature, add or adjust agent-friendly documentation if the change introduces a new workflow, tool,
  convention, subsystem, or non-obvious constraint.
- Put durable documentation under `docs/`: shared workflows at `docs/`, engine architecture at `docs/architecture/`, and game material at `docs/games/warcraft-3/`.
- Keep AGENTS.md as a concise index and rule set. Detailed workflows and reference material belong in dedicated files.
- Keep documentation concise and actionable — prefer command examples and file paths over prose.
- **Populate docs as you go.** Do not leave findings only in conversation context, terminal output, or code comments. If no document
  exists for the subsystem, create one.
- Add every new dedicated document to [docs/reading-map.md](../../docs/reading-map.md) and the nearest index (a game `readme.md` or an architecture index) and add
  cross-links from adjacent workflow/reference documents when that makes the knowledge easier to find.
- Follow [docs/documentation-guide.md](../../docs/documentation-guide.md) for what to capture, where to put it, and the completion checklist.
- **Docs move with code; plans do not survive.** Fold durable plan content (target model, constraints) into the subsystem doc, delete the plan file, fix its links, and grep for other references. Update coverage docs to list only what the subsystem doc still calls remaining, and check adjacent docs (construction, race mechanics, save/load, JASS) for stale statements.
- **AGENTS.md is loaded into every session of every agent**, so `make lint` holds its size down. A rule for one
  part of the tree goes into the file in `.claude/rules/` whose `paths:` cover it (loaded by Claude Code and, via its
  `.agents/rules/` wrapper, by Antigravity when a matching file is opened); a workflow or a reference goes into a doc.
  AGENTS.md gets one line that points there.
- **A growing page gets split before it is slow to read.** Past about 40 KB, turn the page into a short index and
  move each section to a page of its own in a folder beside it; a new feature then adds a page, not a section to a
  file every other pull request also edits.
- **Links stay inside `docs/`.** A page links other pages relatively; a file outside `docs/` is named by its path in
  backticks or by its GitHub URL (`mkdocs build --strict` fails on a relative link that leaves `docs/`, and
  `make lint` says so first).
- **After moving a page or renaming a heading, run `tools/oww.py docs`**: CI's strict build, which fails on a link
  to a heading that is not there. Keep headings to letters, digits and spaces where they are linked: GitHub and
  mkdocs make different anchors from a heading with an arrow or a slash in it (`## Change → checks` was
  `#change--checks` on GitHub and `#change-checks` in the site).
