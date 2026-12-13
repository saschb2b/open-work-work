# Open Work Work agent guide

Open Work Work is an open-source reimplementation of the Warcraft III engine in C (SDL2, OpenGL), built on a
Quake 2 architecture and played with the player's own Warcraft III data. It was forked from
[OpenRealm](https://github.com/corepunch/open-realm) on 2026-12-01 and develops independently. Warcraft III,
Reign of Chaos and The Frozen Throne, is its only game.

This file is loaded into every session, so it holds only what every task needs: scope, the working loop, where the
rules for each part of the tree are, and how a change is verified and merged. `make lint` keeps it short.

## Project and scope

**Quake 2 is the primary reference** for lifecycle, state communication, UI control, movement and entity patterns;
the developer knows its source well. Use **Quake 3** as a secondary reference for what Q2 lacks, such as client-side
UI libraries or renderer module separation.

**The game module is `game.dll`; the client is a universal `client.dll`.** Keep as much logic as possible in
`games/warcraft-3/game/` and out of `client/`. The client decodes, interpolates, predicts the local player's own input
and draws what the game authored; it should be able to run a game it has never heard of. See
[Game logic stays in the game module](.claude/rules/engine.md#game-logic-stays-in-the-game-module).

The engine layers (`client/`, `server/`, `common/`, `renderer/`, `shared/`, `sound/`) stay game-neutral even though
Warcraft III is the only game: the boundary is what keeps game rules testable and the client simple.

### Never

- **Never commit game data.** No MPQs, retail maps, movies, saves or extracted assets; `make lint` (banned-files)
  fails on them. Test fixtures are generated into `build/tests/` from `games/warcraft-3/tests/resources-src/`.
- **Never bring back other games.** World of Warcraft, StarCraft II, Galaxy, Lua, CascLib and per-game `#ifdef`s were
  removed on purpose (owner decision, 2026-12-01); `make lint` (foreign-games) guards it. The SC2API *agent
  interface* is a Warcraft III feature (Blizzard's protocol driving this game) and stays.
- **Never change the wire format or a save format without bumping its version** (`BZ_PROTOCOL_VERSION` in
  `common/net.h`; the save version in [save/load](docs/games/warcraft-3/save-load.md)) and saying so in the PR.
- **Never weaken a test or a baseline to get green.** Fix the code or the test; `tests/lint/*.txt` only shrink.
- **Never let a draw path change game state.** Rendering reads what the server authored.
- **Never force-push or rewrite shared history.** Add commits.

## How to work here

`tools/oww.py` is the one front door. It finds the toolchain and the game data by itself on Linux, macOS and Windows
(from PowerShell, Git Bash or MSYS2; where there is no `python3`, run `python tools/oww.py`), prints only what needs
reading and keeps each run's whole output in `build/logs/`. The project's MCP server ([.mcp.json](.mcp.json)) serves
the same commands as tools and returns pictures inline.

1. **`tools/oww.py doctor` first.** It says what this machine has: toolchain, game data, what is built. Do not probe
   for compilers, paths or data by hand.
2. **Read the rules for the paths you will change** ([Rules by path](#rules-by-path)) and only the doc for the task
   at hand ([The knowledge base](#the-knowledge-base)).
3. **Reproduce before fixing**: a failing test in a new test file, failing for the right reason.
4. **Iterate in the debug build**: `tools/oww.py build check` (every module through the compiler's front end only:
   errors and warnings in seconds), then `tools/oww.py test <suite> '<pattern>'` (builds that suite's program and
   runs only the matching tests), then `tools/oww.py build lint`. Do not iterate with `BUILD=release`, `WERROR=1`
   or `make clean`: each costs a full rebuild of several minutes per edit.
5. **Before pushing, once**: the suites for what you touched ([docs/checks.md](docs/checks.md)) and
   `tools/oww.py build release`, CI's `-O2 -Werror` build in a tree of its own (`build/release/`), which leaves the
   debug tree as it is. Then push: CI runs everything and is the gate.

### Rules that hold everywhere

- **Add, don't append.** Open pull requests conflict wherever they all add to the same file, and every conflict
  costs a merge and a CI run on each of them. Put new work in a new file that a wildcard or an index picks up: the
  changelog entry in `changelog.d/`, a test in a new `t_<topic>.c` or `test_editor_<topic>.c`, a feature in its own
  `.c` and `.h`, a doc page of its own. Where a shared table must grow, add one row, in order where it is ordered.
- **A lint size limit means a new file or a split function**, never packed lines, joined statements or dropped
  comments.
- **No hacks, no silent fallbacks, no hidden errors.** An unavoidable shortcut is marked `/* HACK: */` or
  `/* TODO: */` with its reason, and what was dropped is logged ([c-style](.claude/rules/c-style.md)).
- **Never guess at a bug fix; reproduce it in a test first** ([testing](.claude/rules/testing.md)).
- **Write as little code as possible.** Reuse what exists before adding a function, a field or a fallback.
- **Documentation is part of the task.** What took digging to learn goes into the subsystem's doc before the task
  is done ([docs/documentation-guide.md](docs/documentation-guide.md)); a new doc gets its row in
  [docs/reading-map.md](docs/reading-map.md). A rule for one part of the tree goes into its file in
  `.claude/rules/`, not here.
- **Change files with the edit tool**, not with `sed`, heredocs or a script that patches text: those break on
  quoting, tabs and line endings and cost more round trips than they save.
- Commands over about 30 s (`make test`, release builds, map shots) run in the background with output in a file
  under `build/`; read the result when they finish instead of polling with `sleep`.
- **Retail 1.29.2 runs only through `tools/oww.py retail`**: never `xvfb-run` or `wine` by hand, never Wine on the
  desktop's display ([measuring retail](docs/retail-measurement.md)).
- Batch independent reads and searches into one round trip.
- A handoff says what changed and what ran, with the commands.
- **If a tool fails repeatedly, stop and notify the user.** When a tool fails more than 2-3 times with the same error, do not keep retrying blindly. Inform the user what is failing and why, propose a workaround, and ask whether to continue or wait for help.

## Rules by path

The rules for each part of the tree are files in `.claude/rules/`. Claude Code loads a file by itself when it opens
a path the file's `paths:` name, Antigravity loads the same file through its glob wrapper in `.agents/rules/` (and
skills through `.agents/skills.json`), and any other agent reads the file before changing those paths.
[c-style](.claude/rules/c-style.md) holds for every `.c` and `.h`.

| Path | What lives there | Rules | Doc |
|---|---|---|---|
| `client/` | Universal client: input, prediction, snapshots, layout, screen | [engine](.claude/rules/engine.md) | [docs/architecture/client.md](docs/architecture/client.md) |
| `server/` | Authoritative server, LAN lobby, routing, snapshots | [engine](.claude/rules/engine.md) | [docs/architecture/server.md](docs/architecture/server.md) |
| `common/` | Commands, cvars, filesystem, MPQ, messages, network | [engine](.claude/rules/engine.md) | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| `renderer/` | Game-neutral GL renderer, shaders, UI drawing | [engine](.claude/rules/engine.md) | [docs/renderer-backend.md](docs/renderer-backend.md) |
| `shared/` | Math and type library (`libshared`) | c-style | [ARCHITECTURE.md](ARCHITECTURE.md) |
| `sound/` | Sound mixer, WAV/MP3, UISounds.slk kits | [engine](.claude/rules/engine.md) | [architecture/sound.md](architecture/sound.md) |
| `games/warcraft-3/game/` | Game module: units, abilities, AI, campaign, saves | [game-module](.claude/rules/game-module.md) | [docs/games/warcraft-3/readme.md](docs/games/warcraft-3/readme.md) |
| `games/warcraft-3/jass/` | JASS VM | [game-module](.claude/rules/game-module.md) | [games/warcraft-3/jass-native-coverage.md](games/warcraft-3/jass-native-coverage.md) |
| `games/warcraft-3/menu/`, `ui/`, `game/hud/` | Glue screens, FDF UI, the game-authored HUD | [ui](.claude/rules/ui.md) | [docs/ui-authoring.md](docs/ui-authoring.md) |
| `games/warcraft-3/renderer/` | MDX models, terrain, water, weather | [engine](.claude/rules/engine.md) | [docs/games/warcraft-3/readme.md](docs/games/warcraft-3/readme.md) |
| `editor/` | Game-neutral editor platform: themes, dockable workspace, command registry & palette, polymorphic undo, inspector widgets, multi-tab docs | [editor](.claude/rules/editor.md), [game-design](.claude/rules/game-design.md) | [docs/editor/platform.md](docs/editor/platform.md) |
| `games/warcraft-3/editor/` | The WC3 map editor module (`libeditor`) registered on `editor/`: map document, viewport overlays, palettes, Inspector, Outliner, Object/Trigger/Sound/Import modules, test-play | [editor](.claude/rules/editor.md), [game-design](.claude/rules/game-design.md) | [docs/editor.md](docs/editor.md) |
| `games/warcraft-3/sheet/` | SLK/profile data tables | c-style | [docs/wc3-data-model.md](docs/wc3-data-model.md) |
| `games/warcraft-3/share/` | Shipped defaults (`config.cfg`), installed to `build/share/warcraft-3/` | | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| `games/warcraft-3/tests/`, `games/warcraft-3/game/tests/`, `tests/` | Test suites and fixture sources | [testing](.claude/rules/testing.md) | [CONTRIBUTING.md](CONTRIBUTING.md) |
| `tools/` | Archive/model tools, `lint.py`, `oww.py`, `oww_mcp.py`, parity harness | [tools](.claude/rules/tools.md) | [tools/README.md](tools/README.md) |
| `tests/lint/` | Lint baselines (only shrink) | | [docs/checks.md](docs/checks.md#lint) |
| `changelog.d/` | The unreleased changelog entries, one file per pull request | | [changelog.d/README.md](changelog.d/README.md) |
| `vendor/` | Vendored third-party code | | [docs/vendored-dependencies.md](docs/vendored-dependencies.md) |
| `port/`, `packaging/`, `dist-scripts/` | Browser port, Android/iPad, Flatpak/PortMaster packaging, the release's AppImage and Windows installer (`dist-scripts/*/package.sh`) | | [docs/platform/browser.md](docs/platform/browser.md) |
| `docs/` | The knowledge base | [docs](.claude/rules/docs.md) | [docs/reading-map.md](docs/reading-map.md) |
| `web/` | Product and download pages | | [docs/website.md](docs/website.md) |

A new top-level directory or subsystem gets a row here and a doc; a new set of rules for one part of the tree gets
a file in `.claude/rules/` with its `paths:`, a matching `.agents/rules/` wrapper (`make lint` checks sync), and a
link in this table.

## The knowledge base

Open only the doc for the task at hand. The full map of every doc is [docs/reading-map.md](docs/reading-map.md).

| Task | Read |
|---|---|
| Where code goes, module boundaries, struct/API discipline | [ARCHITECTURE.md](ARCHITECTURE.md), [docs/architecture/game-client-boundary.md](docs/architecture/game-client-boundary.md) |
| Network messages, protocol versions, LAN | [docs/architecture/network.md](docs/architecture/network.md) |
| Cvars, paths, config files, startup order | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| State both the server thread and the client touch, the main loop | [docs/architecture/threads.md](docs/architecture/threads.md) |
| The launcher at every start, finding the game files | [docs/first-run-setup.md](docs/first-run-setup.md) |
| The in-game map browser, epicwar.com, downloaded map folders and duplicates | [docs/map-browser.md](docs/map-browser.md) |
| Releases, their artifacts, the game's own updater, `OWW_VERSION` | [docs/releasing.md](docs/releasing.md), [docs/updates.md](docs/updates.md) |
| Server-authored UI, FDF, menus | [docs/architecture/ui-system.md](docs/architecture/ui-system.md), [docs/ui-authoring.md](docs/ui-authoring.md) |
| Rendering, shaders, model formats | [docs/renderer-backend.md](docs/renderer-backend.md), [docs/architecture/model-shader.md](docs/architecture/model-shader.md) |
| Archives, MPQ loading, data search order | [docs/fs-loading-architecture.md](docs/fs-loading-architecture.md), [docs/wc3-data-model.md](docs/wc3-data-model.md) |
| Coordinates and axes | [AXIS.md](AXIS.md) |
| Gameplay systems, campaign, AI, abilities | [docs/games/warcraft-3/readme.md](docs/games/warcraft-3/readme.md) |
| A design decision retail does not settle: editor and launcher UX, settings beyond retail, accessibility, a custom map's content; "why does WC3 do X" | the `game-design` skill, through [game-design](.claude/rules/game-design.md) (retail stays the spec) |
| Save and load | [docs/games/warcraft-3/save-load.md](docs/games/warcraft-3/save-load.md) |
| What plays and what differs from retail | [docs/games/warcraft-3/progress-report.md](docs/games/warcraft-3/progress-report.md) |
| Writing tests, fixtures, test speed | [CONTRIBUTING.md](CONTRIBUTING.md), [docs/unit-testing-cookbook.md](docs/unit-testing-cookbook.md) |
| What to run for each kind of change, lint baselines, what CI runs | [docs/checks.md](docs/checks.md) |
| Starting the game from a script: scenes, maps, screenshots, command-line conventions | [docs/running-the-game.md](docs/running-the-game.md), [docs/rendering-scene-workflow.md](docs/rendering-scene-workflow.md), [docs/diagnostic-tools.md](docs/diagnostic-tools.md) |
| Build flags, renderer backends, video modes | [docs/build-and-renderer-platforms.md](docs/build-and-renderer-platforms.md) |
| Windows, Flatpak/Steam Deck, browser, Android, iPad | [docs/windows-build.md](docs/windows-build.md), [docs/flatpak-steam-deck.md](docs/flatpak-steam-deck.md), [docs/platform/browser.md](docs/platform/browser.md), [docs/android.md](docs/android.md), [packaging/ipad/README.md](packaging/ipad/README.md) |
| Writing docs | [docs/documentation-guide.md](docs/documentation-guide.md) |
| Writing a pull request: its pictures, the `pr-media` branch | [docs/pull-requests.md](docs/pull-requests.md) |

## Build and verify

Linux needs the packages in [tools/ci/apt-packages.txt](tools/ci/apt-packages.txt) (CI installs exactly that list;
`tools/ci/Dockerfile` bakes it into an image when a matching container helps). Windows builds in MSYS2's MINGW64
([docs/windows-build.md](docs/windows-build.md)); `tools/oww.py` finds it. Retail data is never in the repository:
put the path of your own Warcraft III folder (with `War3.mpq` and `War3x.mpq`; 1.29.2 Legacy is the reference) into
the git-ignored `.wc3data` (the one in the main checkout serves every git worktree), or set `WC3DATA`.

| Command | What it does |
|---|---|
| `tools/oww.py doctor` | What this machine has: toolchain, game data, what is built |
| `tools/oww.py build` | Debug build of `build/bin/openwarcraft3`, libraries and tools (`make -j build`), answering with only the complaints |
| `tools/oww.py build check` | Every module through the compiler's front end only; `check-game`, `check-editor`, ... for one |
| `tools/oww.py test SUITE [PATTERN] [--roc]` | One suite of `make test-<suite>` (`core`, `commands`, `menu`, `wc3-engine`, ...), or only its tests matching PATTERN |
| `tools/oww.py build test` | Every suite (`make test`: unit, engine, fixture MPQs, UI, JASS, renderer); JUnit reports in `build/tests/junit/` |
| `tools/oww.py build lint` | `make lint`: repository checks with ratcheting baselines in `tests/lint/`; `make lint-update` rewrites them after fixing findings (they may only shrink) |
| `tools/oww.py build release` | CI's release build (`BUILD=release FFMPEG=1 WERROR=1`) in `build/release/` |
| `tools/oww.py build TARGET VAR=VALUE ...` | Any make arguments (`FFMPEG=1`, `MSAA=0/2/4/8`, `WERROR=1`); `make clean` after changing a flag in one tree |
| `tools/oww.py linux TARGET ...` | The same make in CI's Linux image (Docker), for suites that need Linux on a Windows machine |
| `tools/oww.py docs` | CI's strict docs build (`mkdocs build --strict`), after a page or a heading moved |
| `tools/oww.py shot [START] [--roc] [--frame N]` | Hidden-window run with your data; captures one frame and prints the picture's path and the log lines that matter |
| `tools/lan_pair.py --guest native\|wine\|ssh:USER@HOST` | A LAN game between this machine's host and the guests: browser join, map download, Start gate, spawn, a screenshot from each. `--rejoin` then kills the first guest mid-game (SIGKILL), restarts it and rejoins through the LAN list, and checks it controls its units again |
| `make run`, `make run-roc`, `make run-map MAP=...` | Play with `WC3DATA` |

Plain `make <target>` is the same run wherever make is on `PATH`. Read the picture before saying a visual change
works. [docs/checks.md](docs/checks.md) has the check for each kind of change (network, saves, UI, renderer,
build files, tools, docs only), what each lint baseline holds back, and what CI runs: on every push and pull
request it lints, builds the docs strictly, and builds with warnings as errors on Linux (debug with `make test`,
and release) and Windows (release with `make test-windows`). CI has no game data; shots stay local. Push and let CI
run the full matrix rather than holding a branch back for a local full run; read a failing job's log and fix
forward, never silence a warning with a flag.

## Pull requests

- **Branches.** `dev` is the integration branch; every pull request targets `dev`, Dependabot's included. `main` only
  moves by fast-forward from `dev` at a release, and each release is an annotated tag `vX.Y.Z` on `main`.
- **Commits** carry only the author (no Co-Authored-By). A commit message is one plain sentence saying what changed
  and why, e.g. "lan_join.c: check snprintf's result so long folder paths are dropped instead of truncated".
- **Each pull request** adds its entry as its own file, `changelog.d/<topic>.md`
  ([changelog.d/README.md](changelog.d/README.md)): a bold lead sentence, then a player-facing line or two. Never
  into `CHANGELOG.md`: one shared file put every open pull request into conflict at every merge.
- **Description** follows the `pr-description` skill ([docs/pull-requests.md](docs/pull-requests.md); checked with
  `.claude/skills/pr-description/scripts/check_pr_description.py`): a 1–2 sentence upfront TL;DR (<= 50 words) with
  `Fixes #N` repeated per issue; scannable `## What changed` bullets; `## Proof` (Before | After | Retail 1.29.2
  whole-frame shots on `pr-media` pinned by SHA, GIF for motion, or a Before | After | Delta perf table); `## Checked`
  list; `**Network and saves:**`; <= 300 prose words total. The mechanism stays in the commits and docs.
- **`dev` moving is not an event.** An open pull request is not brought up to date, re-tested or re-reviewed
  because something else merged, and nobody tells working agents that `dev` moved. A branch meets current `dev`
  once, when it merges.
- **Merging.** When a task is done and verified, always commit, push, open the pull request against `dev`, and arm
  auto-merge automatically — do not wait to be asked (only pause if blocked or holding for a "Decision for the owner").
  `tools/pr_merge.py --arm N` turns on GitHub's auto-merge (a merge commit, never squash), and GitHub merges it once
  every CI job of its head commit has passed, which `dev`'s ruleset requires. Nobody waits to press merge, and a pull
  request is never left green and unarmed. One still being worked on is opened as a draft (`gh pr create --draft`,
  `gh pr ready N` when done). On a conflict, merge `origin/dev` into the branch once (never rebase) and push; it stays
  armed. A pull request held for a "Decision for the owner" is armed once the owner answers. If `dev`'s own CI run
  goes red after your merge, fix forward at once ([how](docs/pull-requests.md#merging)).
- **Releases** follow the release skill: `python3 tools/changelog.py release X.Y.Z` folds `changelog.d/` into
  `CHANGELOG.md` as `## X.Y.Z (YYYY-MM-DD)`, fast-forward `main` to
  `dev`, tag `vX.Y.Z`; [`.github/workflows/release.yml`](.github/workflows/release.yml) builds the Linux and Windows
  archives with that version baked in and publishes them with `update.json` and `SHA256SUMS.txt`, which every copy's
  updater reads ([docs/releasing.md](docs/releasing.md)). Versions are `0.MINOR.PATCH`: minor for features, patch
  for fixes.

### GitHub issues

- Picking backlog work? Use `tools/oww.py queue --claim auto` and [release the claim](docs/retail-measurement.md#queue).
- Before creating a GitHub issue, check available labels with `gh label list`.
- When creating issues, assign appropriate labels (e.g. `enhancement`, `bug`, `renderer`, `ui`).
- If a needed label doesn't exist, create it first with `gh label create`.
- Keep issue titles at most 80 characters.
- A known difference from 1.29.2 is an issue labelled `parity` with one `priority:high|medium|low` (and
  `needs-measurement` when retail's behaviour is unknown), never a line in `progress-report.md`, which only links them.
- Track open work as GitHub issues, never in a `TODO.md` or another list file in the repository; a follow-up found
  while working gets an issue (or goes into the PR description), not a line in a file.

## Owner decisions

- 2026-12-01: Fork of OpenRealm, renamed **Open Work Work**; **Warcraft III only** (World of Warcraft and StarCraft II
  removed); **independent** of upstream (upstream fixes are ported by hand when wanted, not merged); **dev + pull
  requests**, with releases fast-forwarding `main`. The executable keeps its name `openwarcraft3` for now.
- 2026-12-02: Open Work Work gets **its own map editor** ([docs/editor.md](docs/editor.md)), started from **one
  launcher** that grows out of the first-run setup and shows at every start with Play and Editor side by side;
  updates live in the launcher only; the editor is a module (`libeditor`) built with **Nuklear** and ships from
  its version 1.
- 2026-12-06: The editor **ships as a preview**: releases carry `libeditor`, and the launcher shows it as a small
  Editor pill beside Change Folder while Play keeps its place ([docs/editor.md](docs/editor.md), decision 4).
- 2026-12-06: The launcher follows **Blizzard's launcher design** (its own title bar and window controls, the game's
  art column, a blue Play with attached settings, pills, plain cards), with no Blizzard logo or name
  ([docs/first-run-setup.md](docs/first-run-setup.md#how-it-looks)). It is a program of its own: Play and Editor
  start the game and the editor as separate processes and windows, and the launcher stays open.
- 2026-12-03: The editor **reimplements World Editor 1.29.2 from its own data**, as the engine does the game: windows
  from `WorldEditLayout.txt`, texts from `WorldEditStrings.txt`, palettes and brushes from `WorldEditData.txt`, Object
  Editor fields from the `*MetaData.slk` tables, icons from `ReplaceableTextures\WorldEditUI`; no geometry or UI text
  in C. Nuklear only draws. No recompilation of `World Editor.exe`.
- 2026-12-11: The editor **generalizes into a modern pure-C platform** (`editor/` + WC3 domain modules in
  `games/warcraft-3/editor/`): Obsidian Dark / Studio Light themes, dockable workspace & presets, Command Palette
  (`Ctrl+K`), Live Selection Inspector, Scene Outliner, Console drawer, multi-tab maps, polymorphic undo history, and
  an anti-aliased 32-bit-index GL backend. World Editor's data still drives localization, schemas, brushes and icons,
  while modern layout replaces `WorldEditLayout.txt` fixed-pixel dialogs ([docs/editor/platform.md](docs/editor/platform.md)).
- 2026-12-06: The JASS VM **supports the pre-1.24 return bug** (H2I and I2H through a handle table) so pre-1.24 maps
  such as DotA Allstars 6.61c and JDay play, a deliberate superset of 1.29.2, which refuses such scripts
  ([the JASS contracts](docs/games/warcraft-3/custom-map-script-contracts.md#jass)).
