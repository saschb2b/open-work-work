---
paths:
  - "editor/**"
  - "games/warcraft-3/editor/**"
  - "client/cl_launcher*"
  - "games/warcraft-3/menu/**"
  - "docs/video-and-graphics-options.md"
  - "docs/gameplay-and-sound-options.md"
  - "docs/first-run-setup.md"
---

# Game design

## Retail is the spec; the skill fills what retail leaves open

Match 1.29.2 where it defines behavior, numbers, layout or AI. For decisions beyond retail, load the
[game-design skill](../skills/game-design/SKILL.md) before deciding. Use its relevant references for
design rationale and path rules for implementation. What we have decided about the interface is in the
[design system](../../docs/design/index.md): follow it, or change its page in the same PR.

- Modern editor, [launcher](../../docs/first-run-setup.md), onboarding, new menus, accessibility and
  settings beyond retail use interface, teach and the accessibility floor.
- Custom map content (ed_ai_*, triggers, placement, terrain and objects) uses pitch, mechanic, loop,
  critique and rework within data and engine constraints.
- For analysis of retail choices, dominant strategies or comparisons use dissect, compare and patterns.
  Preserve retail behavior.

## What to keep from it

Include the decision and source reference in the PR's What changed. Write concept bundles only in a
custom map's own folder.
