---
paths:
  - "docs/**"
---

# Documentation

- Write down durable findings as you go, including evidence from data, code, history, logs, PRs and
  external sources. Capture owners, lookup order, schema/defaults, sentinels, version differences,
  confirmed causes, pitfalls, exact commands and tests. Label uncertainty. Use the
  [documentation guide](../../docs/documentation-guide.md#completion-checklist).
- Update the relevant page. Give new topics their own page under docs, architecture or games/warcraft-3.
  Add a [reading map](../../docs/reading-map.md) row, nearest index entry and useful cross-links.
  Follow [editor indexing](editor.md) for editor features. Split pages over roughly 40 KB into an
  index and focused pages. Keep workflows in docs, scoped rules in .claude/rules with matching wrappers.
- Fold durable plans into subsystem docs, delete obsolete plans, search for stale references and update
  links, coverage and adjacent contracts. Keep examples short and synchronized with tested behavior.
- Link within docs relatively. Use backticks or GitHub URLs for outside files. Use letters, digits and
  spaces in linked headings so GitHub and MkDocs anchors agree. Run `oww build lint` and after page,
  heading or navigation moves `oww docs` (strict).
