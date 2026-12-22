# Open Work Work agent guide

Independent C/SDL2/OpenGL fork of OpenRealm. Warcraft III (ROC and TFT) only, using the player's data.
Retail 1.29.2 sets behavior. Follow Quake 2 for architecture, Quake 3 where Q2 lacks a pattern.

## How to work here

1. Run `python3 tools/oww.py doctor` first. Use `python` where needed. Below, `oww` means that Python
   invocation of `tools/oww.py`. It finds tools and data. Skip manual environment probes.
2. Read matching [rules](#rules-by-path) once before editing. Search [the index](docs/reading-map.md)
   by topic and read only relevant sections. Batch independent searches. Start with filenames, symbols
   and small excerpts. Expand when evidence is missing.
3. Reproduce in a new failing test before fixing. Verify the cause and use the
   [root-sweep skill](.claude/skills/root-sweep/SKILL.md) to uncover sibling gaps beneath a symptom.
   Reuse existing code and fixtures. Use the edit tool for changes. No sed, heredocs or scripts to patch files.
4. Add files picked up by wildcards or indexes (feature, test, doc, changelog). Add only necessary rows
   to shared tables, preserving order. Split oversized files/functions. Never pack lines or drop comments to fit.
5. Record durable findings and the reproducer once in the subsystem doc. Index new docs in the reading
   map and nearest index. Keep updates to new results, blockers or decisions. Report changes, commands run,
   outcomes and gaps briefly. Link evidence instead of repeating logs, patches or the PR.

## Never

- Never commit game data, extracted assets, maps, movies, saves or captures. Generate fixtures under
  `build/tests/` from `games/warcraft-3/tests/resources-src/`. Keep scratch under this checkout's `build/`.
- No other games, Galaxy, Lua, CascLib or per-game ifdefs. Keep WC3's SC2API agent interface.
- Keep engine layers game-neutral. `game.dll` authors results. Universal `client.dll` decodes, interpolates,
  predicts local input and draws. Drawing never mutates game state.
- Ask before widening network state or changing wire format. Bump `BZ_PROTOCOL_VERSION` in `common/net.h`
  for wire changes and the [save version](docs/games/warcraft-3/save-load.md) for save changes. Report both.
- Never weaken tests or baselines (`tests/lint/` only shrinks), hide errors or silently substitute data.
  Mark unavoidable shortcuts `/* HACK: */` or `/* TODO: */`, explain why and log what's dropped.
- No force pushes, rebasing shared work or rewriting history. Add commits.

## Rules by path

`wc3/` below means `games/warcraft-3/`. Apply all matching rules, including overlapping tests and HUD.
Claude loads these by glob. Antigravity uses the matching `.agents/rules/` wrappers. Keep both in sync.

| Files | Rules |
|---|---|
| All C and headers, including shared and sheet | [c-style](.claude/rules/c-style.md) |
| client, server, common, renderer, sound, wc3/renderer | [engine](.claude/rules/engine.md) |
| wc3/game and wc3/jass | [game-module](.claude/rules/game-module.md) |
| Anything a player sees: menu, HUD, options, launcher, editor, web, docs/design | [design](.claude/rules/design.md) |
| wc3/menu, game/hud and game/generated | [ui](.claude/rules/ui.md) |
| editor, wc3/editor, editor tests and docs | [editor](.claude/rules/editor.md) |
| Editor, launcher, menu, options, custom map design or analysis beyond retail | [game-design](.claude/rules/game-design.md) |
| C and headers under tests, all wc3/tests and wc3/game/tests | [testing](.claude/rules/testing.md) |
| tools and tests/*.py | [tools](.claude/rules/tools.md) |
| docs | [docs](.claude/rules/docs.md) |

New subsystem or top-level directory gets a row and doc. Scope new rules with `paths:`, a wrapper and a link here.

## Build and verify

- Debug cycle with `oww build check`, `oww test SUITE 'pattern'` and `oww build lint`. For repeated edits,
  `oww loop 'pattern' [PROBE]` checks, tests (default wc3-engine, or `--suite SUITE`) and optionally replays.
  `oww loop` repeats that selection. Never iterate with release, WERROR or clean.
- [Retail](docs/retail-measurement.md#repeatable-comparisons) starts with docs, `oww data` and existing
  `tools/parity/probes/`. Use `oww parity NAME --ensure` once for a deterministic probe, then `oww parity NAME`
  for native replay. Only the managed `oww retail` runner may launch retail. Never start Wine or Xvfb by hand,
  use the desktop display or wrap the runner in a namespace. Inspect actual pictures for visual changes.
- Keep long runs (about 30 s or more) in the background with output under `build/`. Read the result on completion,
  never sleep-poll. Check summaries first, then relevant lines in `build/logs/`. After 2–3 identical tool errors
  stop, notify the user, propose a workaround and ask whether to proceed.
- Before pushing, run the [checks for changed paths](docs/checks.md#checks-by-change), including affected suites.
  Add `oww build release` once for build rules, platforms, dependencies, packaging or releases.
  Run `oww docs` for moved pages/headings or changed navigation. Fix warnings and failures.

## Pull requests

- For backlog work use `oww queue --claim auto` and [release the claim](docs/retail-measurement.md#queue).
  Track follow-ups in issues or the PR. Before filing check labels, create missing ones and apply them.
  Titles ≤80 characters. Retail gaps get `parity`, one `priority:high|medium|low` and `needs-measurement`
  if unknown. Keep the progress report an index.
- Add a [changelog fragment](changelog.d/README.md) per PR. Commit one plain sentence saying
  what changed and why, author only. Use the [PR skill](.claude/skills/pr-description/SKILL.md) and validator.
- When verified **always commit, push, open against dev and arm** `python3 tools/pr_merge.py --arm N`
  automatically unless blocked or awaiting a Decision for the owner. Draft until ready. Merge commit only.
  [Merge rules](docs/pull-requests.md#merging) apply. Ignore unrelated dev movement. Only on conflict merge
  origin/dev once and push. Fix forward immediately if the merge breaks dev.
- [Releases](.claude/skills/release/SKILL.md) require publication authorization before merging the release
  PR. Review [parity evidence](docs/releasing.md#parity-release-check). Only releases fast-forward main
  from dev with an annotated tag. Verify downloads and live Pages.

## Owner decisions

See [project decisions](docs/project-decisions.md) for the fork, launcher, editor and legacy JASS contracts.
