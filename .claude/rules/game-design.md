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

# Game design: where the game-design skill decides

The [game-design skill](../skills/game-design/SKILL.md) is a designer's reference: a cross-game pattern catalog, the
design frameworks (MDA, loops, flow, economy) and an interface layer (menus, HUD, onboarding, feedback, input
prompts, accessibility). Load it before committing a design decision in the cases below, and reason from its
reference files instead of from general knowledge. It decides *what* to build and why; the rules for the path
decide *how*.

## Retail is the spec; the skill fills what retail leaves open

Open Work Work reimplements Warcraft III 1.29.2. Where retail has an answer (a unit's numbers in the SLKs, an
ability's rules, a glue screen's layout, the AI's behavior), retail wins and the skill never overrides it: a parity
change is matched against retail, not redesigned. The skill is for the decisions retail does not settle:

- **The editor** (`editor/`, `games/warcraft-3/editor/`): the modern platform the owner chose over World Editor's
  fixed dialogs (docking, Command Palette, Inspector, Outliner, onboarding of a first map). Use `interface`,
  `teach` and the accessibility floor.
- **Content an agent authors for a map** (`ed_ai_*.c`, trigger text, object data, terrain and placement): a custom
  map is a new game design, so `pitch`, `mechanic`, `loop`, `critique` and `rework` apply to what is placed or
  scripted, within what the engine and retail data allow.
- **The launcher and setup** (`client/cl_launcher*`, [first-run setup](../../docs/first-run-setup.md)): first-run
  flow, how the player learns where the game files go, Play and Editor side by side.
- **Settings and menus beyond retail**: the modern video, graphics, gameplay and sound options
  ([video and graphics](../../docs/video-and-graphics-options.md),
  [gameplay and sound](../../docs/gameplay-and-sound-options.md)), accessibility options, and any screen retail
  never had. Use `interface` and the accessibility page.
- **Analysis questions**: "why does Warcraft III do X", "is this a dominant strategy", comparing a mechanic with
  another game. Use `dissect`, `compare` and `patterns`; the answer explains retail, it does not change it.

## What to keep from it

- Name the decision and the reference file it came from in the PR's What changed, so a reviewer can argue with it.
- The skill's `concept` command writes a concept bundle; in this repository that is only for a custom map's own
  folder, never for the engine, which already has its spec.
