# Tools

This directory contains the standalone command-line tools used to inspect
Warcraft III assets and game data, plus the repository's own checks.

## Repository checks and agent tools

- `build_site.py`: assembles the [product and download pages](../docs/website.md) beside the wiki and browser port.
  Run `make test-site` to check the published links and filenames.
- `site_parity.py`: builds the [parity evidence](../docs/website.md#parity-evidence) for both the homepage and report.
- `site_history.py`: combines [reviewed cases and GitHub reports](../docs/website.md#parity-history) into the history chart.
- `site_design.py`: makes the website's [design pages](../docs/website.md#the-design-pages) out of `docs/design/`.
  `tests/test_site_design.py`.

- `design_system.py` and `design_settings.py`: `oww.py design`, also part of `make lint`. They check the
  [design system](../docs/design/index.md#how-it-is-kept) against the code: links, the names each page's header lists,
  colors and sizes, the examples and the table of every setting. `--write` updates the CSS variables and that table.
  `tests/test_design_system.py`, `make test-design-system`.
- `ccache_cc.py`: the CC `oww.py` gives make when ccache is installed. It turns the Makefile's unity builds (sources
  on standard input) and compile-and-link calls into the one-source compiles ccache caches
  ([compiler cache](../docs/build-and-renderer-platforms.md#compiler-cache)). `tests/test_oww_ccache.py`.
- `changelog.py`: prints the unreleased changelog entries (`changelog.d/<area>/`, one file per pull request) by area,
  `check`s their form and area (part of `make lint`), and `release X.Y.Z` folds them into `CHANGELOG.md` under one
  `### ` heading per area. `make test-changelog`.
- `lint.py`: `make lint` / `make lint-update`. Ratcheting repository checks; baselines live in `tests/lint/`.
- `sanitizer_report.py`: the findings of a `SANITIZE=1` test log against `tests/lint/sanitizers.txt`; CI's
  `sanitizers` job fails on a new one ([sanitizers](../docs/sanitizers.md)).
- `oww.py`: use `--help` for the index, `COMMAND --help` for options and `--examples` for recipes.
  It runs from any shell on Linux, macOS and Windows (it finds MSYS2 MINGW64 and the game
  data by itself; where there is no `python3`, `python tools/oww.py`). Each command prints only the complaints and
  keeps its whole output in `build/logs/`. What it starts (make, the game, a test program) it stops on every way
  out, Ctrl-C and SIGTERM included; other scripts get the same from `oww.run_owned` and `oww.stop_on_signals`
  (`tests/test_oww_owned.py`):
  - `doctor`: what this machine has (toolchain, game data, what is built);
  - `release-check SHA` (`oww_release.py`) verifies nightly or manual CI for legacy tag builds.
    Normal [releases](../docs/releasing.md#release-flow) start when the authorized release PR merges.
  - `broadcast` (`oww_broadcast.py`) shares a window selected in a browser as a delayed video feed for OBS or
    late LAN viewers. See [Tournament and Cinema](../docs/games/warcraft-3/observers.md#tournament-and-cinema).
  - `build [build|check|check-<module>|test|lint|release|<any make arguments>]`: `check` runs every module through
    the compiler's front end only (seconds), `release` is CI's `-O2 -Werror` build in `build/release/`, which leaves
    the debug tree as it is, and every compile goes through one ccache shared by all worktrees when ccache is installed
    (`ccache_cc.py`; the summary line counts its hits and misses; `OWW_CCACHE=0` builds without it;
    [compiler cache](../docs/build-and-renderer-platforms.md#compiler-cache));
  - `test SUITE [PATTERN] [--roc]`: one suite of `make test-<suite>`, or only its tests matching PATTERN, after
    building every prerequisite make's database names for that target (the tools its tests start included;
    `tests/test_oww_test.py`). Passing shard summaries are totaled. Failures, warnings and zero-test runs
    take priority over sample diagnostics. Full logs stay under `build/logs/`;
  - `loop [PATTERN [PROBE]] [--suite SUITE]`: check, run matching tests (default wc3-engine) and optionally
    replay against a saved retail reference. No arguments repeats the selection in `build/loop.json`.
    [Example and options](../docs/retail-measurement.md#repeatable-comparisons). `tests/test_oww_iteration.py`;
  - `data cat|ls|find|grep|slk|str|img` (`oww_data.py`): any retail file as the engine loads it, in its archive order
    for TFT or `--roc`, a map first with `--map`; an SLK row with its profile section, a string key, a BLP as PNG
    ([diagnostic tools](../docs/diagnostic-tools.md#retail-data)). `tests/test_oww_data.py`;
  - `linux [--reset] <make arguments>`: the same make in CI's Linux image (Docker), incremental in a volume of this
    checkout, for the suites that need Linux on a Windows machine;
  - `docs`: CI's `mkdocs build --strict`, with mkdocs from `PATH` or in a Python container where it is not installed;
  - `shot [menu|menu_<scene>|Maps/...]`: a frame with your own data (`.wc3data` or `WC3DATA`); `--home DIR` runs it
    with the user folder `DIR/warcraft-3` instead of yours, so a map a tool built
    (`maptool -save DIR/warcraft-3/Maps/x.w3m`) shows in Custom Game without landing in your own `Maps`;
    `--base [REF]` also shoots it with REF's build (default: the merge-base with `origin/dev`) from one detached
    worktree that every worktree shares, the main checkout's `build/baseline/src`, under a lock (`oww_compare.py`,
    `oww_shared.py`);
  - `compare A B [C] [--labels ...] [--crop x,y,w,h] [--zoom N]`: one labelled side-by-side JPEG and A's and B's
    mean and largest difference and changed box. With C, also compare A and B against C on A's pixel grid
    before zoom or JPEG encoding (`oww_compare.py`, Pillow, `tests/test_oww_retail_delta.py`);
  - `media PR FILE...`: pictures onto the `pr-media` branch under `pr-PR/`, printing the SHA-pinned URLs and the
    PR's table, committed in the main checkout's `build/pr-media-upload`, which every worktree shares under a lock
    (`oww_media.py`, [pull requests](../docs/pull-requests.md#the-pr-media-branch)).
    `tests/test_oww_compare.py` and `tests/test_oww_media.py`, `make test-oww-media`;
  - `clean [--yes] [--no-fetch] [--no-gh]`: what finished agent sessions left, with each item's size and reason:
    worktrees of this repository whose work is in `origin/dev`/`origin/pr-media` or whose pull request merged or
    closed (clean, with no process inside, nested ones first), ended test runs' `openwarcraft3-tests-<pid>` folders,
    day-old gcc temp files and agent scratch idle for a day; it removes them only with `--yes` and nothing outside
    the roots it knows. `doctor` points at it when a disk is over 90% full
    ([running the game](../docs/running-the-game.md#what-sessions-leave-behind); `oww_clean.py`).
    `tests/test_oww_clean.py`, `make test-oww-clean`;
  - `tick Maps/... [--ticks N] [--runs N] [--budget-ms MS]`: the server tick of one map, tick by tick, in the release
    build with `-com_fast_forward`: mean, p50, p95, p99 and max of the tick and of each part (JASS, entities,
    pathing, fog, snapshots, ...), a CSV in `build/logs/`, exit 1 over the budget (`oww_tick.py`,
    [server tick](../docs/games/warcraft-3/server-tick.md)). `tests/test_oww_tick.py`. `--profile [--under F,...]
    [--top N]` adds CPU samples by function without perf: `tickprof.c` preloaded, addresses resolved with
    `addr2line`, Linux only (`oww_tickprof.py`,
    [function-level profile](../docs/diagnostic-tools.md#function-level-profile-of-the-server-tick)).
    `tests/test_oww_tickprof.py`. `--hash` plays two runs or more with the per-tick state hash and names the first
    frame and edicts where they differ, exit 1 then (`oww_tickhash.py`,
    [same game every run](../docs/games/warcraft-3/server-tick.md#same-game-every-run)). `tests/test_oww_tickhash.py`.
  - `match Maps/... A B [--games N] [--minutes M] [--jobs J] [--seed S] [--import PATH=FILE]`: two computers against
    each other on dedicated servers, several games at once, each with a seed of its own; who won, how likely that is
    between equal sides, and each side's economy by the minute in `build/match/`. Exit 1 when a game crashed
    (`oww_match.py`, `parity/match_watch.j`, [computer against computer](../docs/games/warcraft-3/match-runner.md)).
    `tests/test_oww_match.py`, `make test-oww-match`;
  - `roundtrip [map ...]`: `maptool -roundtrip` over the given maps or every map of that data, with the data's
    archives so `war3map.wtg` and `war3map.wct` decode; its last line counts the maps whose triggers came back byte
    for byte and their variables, triggers, functions and parameters (`build/logs/roundtrip-triggers.log`).
  - `jassgen [map ...]`: `maptool -jassgen` over the same maps; counts the scripts rewritten and written whole byte
    for byte and, per piece World Editor writes from the triggers (variables, `InitGlobals`, custom script code,
    `InitCustomTriggers`, `RunInitializationTriggers`, custom-text triggers), the maps whose own script holds it as
    generated (`build/logs/jassgen.log`).
  - `melee [map ...]`: `maptool -melee` over the same maps; prints the ones whose melee flag World Editor's rule does
    not predict.
  - `misc [map ...]`: `maptool -misc` over the same maps; sums the keys of their `war3mapMisc.txt` and
    `war3mapSkin.txt` and prints the maps with a key the editor's text edit would lose.
  - `trace SUITE|game [PATTERN] --at LOC [FORMAT] EXPR ... | --break LOC | --watch EXPR`: values at source lines
    of a test or a game run under gdb, without editing or rebuilding code (`oww_trace.py`,
    [print values without editing code](../docs/diagnostic-tools.md#print-values-without-editing-code)).
    `tests/test_oww_trace.py`.
  - `editor [--launch] [--shot] CMD ...`: drives a live map editor window over its atomic AI bridge mailbox
    (`oww_editor.py`, [AI bridge](../docs/editor/ai-bridge.md)).
  - `queue [--claim auto|AREA | --release]`: group GitHub bugs and parity work, reserve a batch across local
    worktrees (`oww_queue.py`). [Queue](../docs/retail-measurement.md#queue).
  - `parity NAME|FILE [--ensure|--record] [--timeout S] [--import PATH=FILE]`: use a name from `parity/probes/`
    or a file. Record twice on cache miss with `--ensure`, always with `--record`, otherwise replay
    the saved retail observations (`oww_parity.py`), after `make build`. A retail run stops after `--timeout` seconds (120),
    our replay after as many of game time but not under 360, so a probe that writes its file later needs a larger one.
    `--import` writes a file into the map under PATH first (repeatable), e.g.
    `war3mapMisc.txt=build/misc.txt` for other gameplay constants. [Comparison](../docs/retail-measurement.md#repeatable-comparisons).
    `tests/test_parity_workflow.py` covers both commands in `make test-render-harness`.
  - `tower-bench [--ensure|--record] [--misc FILE]` compares a generated TFT firing range with retail
    and writes CSV and JSON under `build/tower-bench/`. [Cases and replay](../docs/games/warcraft-3/tower-defense.md#tower-benchmark).
    `tests/test_oww_tower_bench.py` covers the generator and reports in `make test-render-harness`.
  - `shot START --do "wait 2; click 640 400; key Escape; shot a"` (or `--do-file FILE`), `retail MAP --do "..."`:
    one input script for both engines, with clicks, drags, keys, typed text, chat cheats and named shots
    (`oww_input.py`, [input scripts](../docs/running-the-game.md#input-scripts)). `tests/test_oww_input.py`.
  - `retail MAP [--result NAME] [--driver CMD]`, `retail --cleanup`: retail 1.29.2 under Wine on an Xvfb and in a
    Wine prefix of its own, stopped on every way out (`oww_retail.py`,
    [retail measurement](../docs/retail-measurement.md)), at High detail (`oww_retail_video.py`).
    `tests/test_oww_retail.py`, `tests/test_oww_retail_video.py`. `--clicks NAME` clicks what
    the map asks for in its PreloadGenEnd file NAME (`oww_clicks.py`). `tests/test_oww_clicks.py`.
    `retail MAP --menu --do-file FILE` starts at the main menu with MAP in its list, for what only a lobby sets.
    `retail [MAP] --lan --driver CMD`: a host and a guest instance on one LAN, each in a network namespace of its own
    ([two instances](../docs/retail-measurement.md#two-instances-on-one-lan)). `--video FILE` and `--audio FILE`
    record the screen (ffmpeg) and the game's sound (a PipeWire sink of the run's own)
    ([recording](../docs/retail-measurement.md#recording-the-screen-and-the-sound)).
- `oww_editor.py`: cross-platform client for the map editor's live AI bridge (`session.json`, `request.cmd` ->
  `response.json`), used by `oww.py editor`. `tests/test_oww_editor.py`.
- `winenv.py`: where the toolchain is on Windows (`add_tool_dirs()`), for `oww.py`, `lint.py` and any script that
  starts `gcc`, `make` or `git`.
- `pr_merge.py`: `pr_merge.py --arm N` turns on auto-merge for pull request N (GitHub merges it once the CI jobs
  that `dev`'s ruleset requires pass); `pr_merge.py N` makes the checks of [Merging](../docs/pull-requests.md#merging) and merges pull
  request N into `dev`: no conflict and no file both sides changed, every check of the head commit finished and
  passed, `dev` not red, no open question to the owner in the description; `--check N` only reports.
  `make test-pr-merge`.
- `lan_pair.py`: a LAN game between a native host and native, Wine or SSH guests, checked end to end
  (browser join, map download, Start gate, spawn) with a screenshot from every player; `--slow-host SECONDS`
  freezes the host while the guests load, as a slow map load. `--ally-plans` (`lan_ally_plans.py`): two allies and an
  enemy, hidden windows, what each was sent of the others' [plans](../docs/games/warcraft-3/ally-plans.md), and a
  picture of each step that must show it (Pillow). `--host-transfer` (`lan_host_transfer.py`): a host and three guests
  whose game [goes on](../docs/architecture/host-migration.md) when one host after another leaves or is killed, with
  every unit, control group and order checked after each move. `make test-lan-pair`.
- `wc3_campaign_complete.py`: plays every retail campaign mission to its end, headless with cheats and
  fast-forward, and reports per mission whether it finished or what blocked it
  ([campaign completion](../docs/games/warcraft-3/campaign-completion.md)). `make audit-wc3-campaign-complete`,
  `make test-wc3-campaign-complete`.
- `make_stress_map.py`: a Footmen Frenzy-style stress map from your own install, or with `--bench N` a fixed
  render scene of N units ([long spawn games](../docs/games/warcraft-3/long-spawn-games.md#measuring-it)).
- `make_app_icon.py`: generates `dist-scripts/windows/open-work-work.ico`, `dist-scripts/linux/open-work-work.png`,
  `share/open-work-work-icon.png`, and `packaging/android/res/` launcher icons and leanback banner from
  `docs/images/open-work-work-icon.png` (Pillow; run by hand, the results are committed;
  [icon and program name](../docs/windows-build.md#icon-and-program-name), [Android](../docs/android.md)).
- `ci/`: the Ubuntu package list CI installs and a Dockerfile with the same environment.

See [AGENTS.md](../AGENTS.md#build-and-verify).

## Every other tool

Every C file directly in `tools/` builds to `build/bin/<name>` and prints its usage when run without arguments; none
opens a window unless asked (`mdxtool` without `--info`, `--once` or `-o`). The ones with a section of their own are
below this index.

| Tool | What it is for |
|---|---|
| `ability_map` | Ability rawcodes to Game.dll C++ class names ([diagnostic tools](../docs/diagnostic-tools.md)) |
| `blp2jpg` | BLP (BLP1 JPEG and paletted, BLP2) and TGA, loose or from MPQs, to JPEG or (`-o x.png`) PNG; `oww.py data img` calls it |
| `blpgen`, `mdxgen` | Deterministic BLP and MDX fixtures for `build/tests/tests.mpq` (`make test-assets`) |
| `imgdiff` | Image compare for the golden renders ([parity harness](parity/README.md)) |
| `jass.c` | The standalone JASS interpreter, built as `build/bin/jass` |
| `wc3setup`, `isoextract` | Import the game MPQs from install CDs ([ISO import](../dist-scripts/portmaster/WC3-ISO-IMPORT.md)) |
| `tickprof/tickprof.c` | The CPU-time sampler `oww.py tick --profile` builds into `build/tickprof/` and preloads (Linux) |
| `xctraceprof` | Summarizes an Instruments time profile on macOS ([diagnostic tools](../docs/diagnostic-tools.md)) |
| `tool_common.h`, `viewer_common.h` | Archive and viewer helpers the C tools share |
| `check_wc3_ability_registry.py`, `generate_ability_registry.py`, `wc3_ability_class_audit.py`, `r2_ability.sh` | The ability registry in `s_skills.c` against AbilityData.slk and the retail classes ([ability implementation](../docs/games/warcraft-3/ability-implementation.md)) |
| `engine_boundary_audit.py`, `menu_boundary_audit.py`, `game_abi_audit.py` | Module-boundary guards that `make test` runs ([game-client boundary](../docs/architecture/game-client-boundary.md)) |
| `wc3_map_audit.py`, `wc3_hero_saveload_audit.py` | Headless runs over every retail campaign map: crashes, and Hero save/load ([save/load](../docs/games/warcraft-3/save-load.md)) |
| `wc3fixturegen.py`, `wc3terrainfixturegen.py` | Redistributable test maps generated for the suites |
| `wc3_make_creep_ability_sandbox.py`, `wc3_make_item_pickup_sandbox.py` | Sandbox maps from your own data ([creeps](../docs/games/warcraft-3/creep-ability-sandbox.md), [items](../docs/games/warcraft-3/item-pickup-sandbox.md)) |
| `export_wc3_jass.py` | Every map script of War3.mpq into `data/maps` (`make dump-wc3-jass`) |
| `list_setup_mpq.py`, `WarcraftIIIFileListZezulaLadik.txt` | Names for the entries of an install CD's `Setup.mpq`, which has no listfile |
| `retail_camera_trace.py`, `compare_wc3_camera_trace.py` | Retail camera samples against ours ([camera tracing](../docs/games/warcraft-3/retail-camera-tracing.md)) |
| `frida/`, `ghidra/` | Retail 1.29.2 measurement: read-only traces and evidence-backed binary maps ([audio analysis](../docs/games/warcraft-3/audio-retail-analysis.md)) |
| `parity/` | Retail and Open Work Work side by side, probes, golden renders ([parity harness](parity/README.md)) |
| `release_notes.py`, `update_manifest.py` | A release's notes and its `update.json` ([releasing](../docs/releasing.md)) |
| `mkdocs_editor_nav.py`, `mkdocs_raw_paths.py` | The mkdocs hooks: the editor section of the wiki, and the pictures its pages show in raw HTML ([release notes](../docs/releases/overview.md)) |
| `prepare_sc2api_proto.py` | Blizzard's s2client-proto schemas made buildable here |
| `unity_shards.awk` | The Makefile's split of a unity module into parallel shards ([parallel unity shards](../docs/build-and-renderer-platforms.md#parallel-unity-shards)) |
| `build-windows.ps1`, `ipad/`, `android/`, `docker-sandbox/` | Platform builds and the development sandbox (`android/build_probe.py`, `android/setup_sdk.sh`, `make test-android-build`; [Windows](../docs/windows-build.md), [iPad](../packaging/ipad/README.md), [Android](../docs/android.md), [sandbox](../docs/docker-sandbox-dependencies.md)) |

## `ability_audit`

Dump one ability's ROC and TFT contract from the installed MPQs. First command
when implementing a WC3 ability. See
[Mechanical Workflow](../docs/games/warcraft-3/ability-implementation.md#mechanical-workflow).

```sh
make build/bin/ability_audit
build/bin/ability_audit -data 'data/Warcraft III' -raw Aams
build/bin/ability_audit -data 'data/Warcraft III' -roc -raw Aams
build/bin/ability_audit -data 'data/Warcraft III' -tft -raw Aam2
build/bin/ability_audit -data 'data/Warcraft III' -tft -statuses
```

`-raw` prints class/parent, targs, cost, durations, DataA–I, BuffID tokens,
strings, and `code=` aliases. `-roc` opens War3.mpq only; `-tft` searches
War3x.mpq first. Without either flag, `-raw` prints both sections.
`-statuses` exports every AbilityData row and rank as CSV
(`id,code,level,buffID`), including aliases and blank BuffID fields.

## `extract_wc3_ability_classes.py`

Extract the demo/TFT binaries' actual FOURCC-to-class registration mappings using Python's
standard library. Each output row includes the parent type and binary offsets.

```sh
python3 tools/extract_wc3_ability_classes.py data/warcraft3demo/game.dll -o /tmp/demo-abilities.txt
python3 tools/extract_wc3_ability_classes.py "data/Warcraft III/Warcraft III.exe" --all-classes -o games/warcraft-3/tft-ability-classes.txt
```

The default exports 197 demo or 489 TFT `CAbility*` classes; `--all-classes`
exports 526 demo or 1,076 TFT static classes. TFT also includes a separate appendix
for four unregistered ability database/helper RTTI names with binary offsets.
The tool recognizes the verified
demo and TFT 1.29.2.9231 builds by SHA-256. See the
[offset documentation and saved reference](../docs/games/warcraft-3/demo-ability-classes.md).

## `mpqtool`

Archive utility for MPQ files.

Use it to list contents, dump files, inspect image headers, or create and
pack test archives. To read a retail file as the game loads it (the right archive of several, the edition filter, a
map first), use `tools/oww.py data` instead; it runs this tool on each archive.

Syntax:

```bash
build/bin/mpqtool -mpq "<archive.mpq>" <command> [args...]
```

Commands:

- `ls [path]` list archive entries under a path
- `list` every listed file's whole name, one a line
- `size <file>` the file's size through the hash table, as the engine opens it; exit 1 when the archive lacks it
- `cat <file>` print a file to stdout
- `info <file>` show file size, flags, and compression state
- `imginfo <file>` inspect texture metadata
- `grep <text> [path]` search file contents for a string (case-insensitive, skips binary files, prints `file:line:content`)
- `create [max-files]` create a new archive
- `pack <src> <archive-file> [<src> <archive-file> ...]` add files to an archive
- `verify` check a map's strong signature against Blizzard's map key, as the map pane's seal does; prints the time
  and exits 2 when it does not verify ([strong signatures](../docs/fs-loading-architecture.md#strong-signatures))

Examples:

```bash
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" ls UI/FrameDef
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" cat UI/FrameDef/Glue/MainMenu.fdf
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" imginfo UI/Widgets/Glues/GlueScreen-Button1-Border.blp

# Find which FDF file mentions a frame name:
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" grep "ConsoleUI" UI/FrameDef
```

## `fdfbindgen`

FDF binding header generator. It writes generated C to stdout, so redirect it
to whichever checked-in or temporary header path you want. Name generated
headers after the consuming `.c` file: `games/warcraft-3/menu/screens/main_menu.c` should include
`games/warcraft-3/menu/generated/main_menu.h`.

Use it to generate per-screen C structs and binding functions from FDF frame
names, so screen controllers do not hand-write lookup structs or assign
`UI_FindFrame` / `UI_FindChildFrame` strings themselves. It emits `<Prefix>_t`
and `<Prefix>_Load(...)`; the struct uses flat direct fields, e.g.
`main_menu.ExitButton`. The load function parses configured FDF paths once,
then binds the selected root from the global FDF frame table.
For single-root headers it also emits `<Prefix>_Bind(...)`, which binds the
same generated fields against an existing root frame. Use this for cloned FDF
trees such as reusable row or pane templates.

When more than one FDF input is passed, matching frame paths are merged. Frames
that only exist in some inputs are emitted as optional bindings, so one checked-in
header can cover RoC/TFT shape differences and the screen controller can branch
on whether an optional pointer is present.

Syntax:

```bash
build/bin/fdfbindgen [-prefix Name] [-root FrameName] [-optional-root FrameName] [-load path] [-include path] [-no-include] [-optional-children] <file.fdf|->...
```

Useful options:

- `-prefix <Name>` choose the C type/function prefix
- `-root <FrameName>` bind only one root frame; pass it more than once for multiple roots
- `-optional-root <FrameName>` bind a selected root without failing when it is absent
- `-load <path>` emit a parse-once load for a runtime FDF path before binding
- `-include <path>` choose the generated header include, defaulting to `../menu_local.h`
- `-no-include` omit the include if the includer already provides UI declarations
- `-optional-children` keep selected roots required but bind all child frames as optional

Examples:

```bash
# UI module (glue menus):
build/bin/fdfbindgen -prefix MainMenu -root MainMenuFrame -load "UI\\FrameDef\\Glue\\MainMenu.fdf" MainMenu.fdf > games/warcraft-3/menu/generated/main_menu.h
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" cat UI/FrameDef/Glue/MainMenu.fdf | build/bin/fdfbindgen -prefix MainMenu -root MainMenuFrame -load "UI\\FrameDef\\Glue\\MainMenu.fdf" -

# Game module (in-game HUD panels, info panels, dialogs):
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" cat UI/FrameDef/UI/InfoPanelUnitDetail.fdf | build/bin/fdfbindgen -prefix InfoPanelUnitDetail -root InfoPanelUnitDetail -load "UI\\FrameDef\\UI\\InfoPanelTemplates.fdf" -load "UI\\FrameDef\\UI\\InfoPanelUnitDetail.fdf" -include "../g_local.h" - > games/warcraft-3/game/generated/info_panel_unit_detail.h
build/bin/mpqtool -mpq "data/Warcraft III/War3.mpq" cat UI/FrameDef/UI/ConsoleUI.fdf | build/bin/fdfbindgen -prefix ConsoleUI -root ConsoleUI -load "UI\\FrameDef\\UI\\ConsoleUI.fdf" -include "../g_local.h" - > games/warcraft-3/game/generated/console_ui.h
```

## `img2sysfont`

Console font PCX to embedded renderer header converter. It copies the raw PCX
bytes into a C array so `renderer/r_sysfont.c` can load the built-in console
font through the normal in-memory PCX decoder.

Syntax:

```bash
build/bin/img2sysfont <input.pcx> <output.h> <symbol>
```

Example:

```bash
build/bin/img2sysfont renderer/conchars.pcx renderer/conchars_sysfont.h conchars_sysfont_pcx
```

The repo shortcut is:

```bash
make font
```

## `isoextract`

Dependency-free ISO 9660/Joliet extractor for installer discs such as the original
Warcraft III CDs.

Syntax:

```bash
build/bin/isoextract ls "<image.iso>"
build/bin/isoextract extract "<image.iso>" "<output-dir>"
build/bin/isoextract "<image.iso>" "<output-dir>"
```

Examples:

```bash
build/bin/isoextract ls "/path/to/Warcraft3.iso"
build/bin/isoextract "/path/to/Warcraft3.iso" "build/wc3-iso"
```

## `mdxtool`

MDX model viewer and inspector.

Use it to inspect model metadata, preview sequences, compare UI models against
game models, and render models with different camera modes.

Syntax:

```bash
build/bin/mdxtool -mpq "<archive.mpq>" -model "<file.mdx>" [options]
```

Useful options:

- `--anim "<sequence>"` choose a sequence to preview
- `--use-model-camera` use the model's own camera if present
- `--front-ortho` force the front-facing UI preview camera
- `--info` print model metadata and exit
- `--dump-all` print detailed model contents
- `--once` render one frame and exit

Examples:

```bash
build/bin/mdxtool -mpq "data/Warcraft III/War3.mpq" -model "UI\\Glues\\SpriteLayers\\TopRightPanel.mdx" --front-ortho
build/bin/mdxtool -mpq "data/Warcraft III/War3.mpq" -model "UI\\Glues\\MainMenu\\WarCraftIIILogo\\WarCraftIIILogo.mdx" --info
build/bin/mdxtool -mpq "data/Warcraft III/War3.mpq" -model "units\\orc\\Peon\\Peon.mdx" --use-model-camera
```

## `maptool`

Map viewer for Warcraft III world maps, and the round-trip check of the map-file codecs.

Use it to open a map and inspect the world renderer with the current camera, or with `-roundtrip` to read every
file of a map through the codecs (`games/warcraft-3/common/w3_mapfiles.c`), write each back and compare the bytes,
then save the map as a new archive and compare that copy file by file. `-roundtrip` opens no window and exits 0 only
when every file came back byte for byte. With `-data` archives it also decodes `war3map.wtg` and `war3map.wct`
(they need `UI\TriggerData.txt`), writes them back and prints their counts, or why they do not read. `-v` lists every file with its codec and layout; `-save` keeps the copy
(test-assets makes `Maps/Launch-saved.w3m` this way). See
[the editor's codecs](../docs/editor/codecs.md).

`-pathing` rebuilds a map's `war3map.wpm` as World Editor 1.29.2 builds it, with the editor's own code
(`games/warcraft-3/common/w3_pathing.c`), from the map's terrain and doodads and the tables of the `-data` archives (a
later one over an earlier, as `War3x.mpq` over `War3.mpq`), and prints how many cells differ from the ones the map
holds; `-v` lists each pair of values (rebuilt, map) with its count and first cell. See
[the editor's pathing](../docs/editor/pathing.md).

`-tileset` compares a map's ground tiles and cliff types with its tileset's own lists (the `-data` archives'
`TerrainArt\Terrain.slk` tiles whose id begins with the tileset's letter and `CliffTypes.slk` cliff types whose id's
second letter it is, in the tables' order), `war3map.w3e`'s tileset letter with `war3map.w3i`'s, and counts the cliff
types laying a tile the map does not list and the boundary vertices, all and inside the playable area; `-v` prints the
lists. It exits 0 when the letters agree and a map without a custom tileset has its own lists. See
[Modify Tileset](../docs/editor/tileset.md).

`-doodads` compares every placement of a map's `war3map.doo` with the defaults World Editor 1.29.2 gives a new one
(`games/warcraft-3/common/w3_placing.c`: variation, facing, scale, the grid, z, flags, life, item drops), with the
`-data` archives' tables, and prints how many keep every rule, how many break each, how many are of objects no table
lists or the map's palette would not offer, and the next creation number; `-v` describes the first placement breaking
each rule. Placements a map's maker edited break rules by design, so it exits 1 only when the map or a table cannot be
read. See [the editor's placement](../docs/editor/placement.md).

`-units` does the same for `war3mapUnits.doo` (`games/warcraft-3/common/w3_units.c`: units, buildings, heroes, items
and start locations against variation, facing, scale, the grid, z, flags, life, gold, acquire range, level, item drops,
inventory, random and custom colour), and also counts the placements of ids no table lists, the owners that are no
player of the map's `war3map.w3i` nor its neutrals, and the start locations away from their player's start; `-v`
describes the first placement breaking each rule. `-set N:FIELD=VALUE` (`owner`, `facing` in degrees, `life` in
percent, `mana`, `level`, `gold`) first changes placement N as the editor's Unit Properties dialog writes it
(`W3_SetUnitField`: full life and the unit's own mana stay `-1`), and `-save` writes the map; test-assets makes
`Maps/Launch-units.w3m` so. It exits 1 only when the map or a table cannot be read, a `-set` names no field or the save
fails. See [the editor's units](../docs/editor/units-and-items.md) and
[object properties](../docs/editor/object-properties.md).

`-shadows` bakes a map's `war3map.shd` as World Editor 1.29.2 bakes it, with the editor's own code
(`games/warcraft-3/common/w3_shadow.c`), from the map's terrain and doodads and the `-data` archives' tables, cliff and
doodad models and sun (`UI\MiscData.txt`), and prints how many cells are shadowed in both, only in the map and only in
the bake; `-save` writes the baked cells to a file. It exits 0 only when every cell matches. See
[the editor's shadows](../docs/editor/shadows.md).

`-minimap` rebuilds a map's `war3mapMap.blp` and `war3map.mmp` as World Editor 1.29.2 builds them, with the editor's
own code (`games/warcraft-3/common/w3_minimap.c` and `w3_blp.c`), from the map's terrain, doodads and units and the
`-data` archives' tables and textures. It prints how far the rebuilt picture is from the map's: the average
difference per colour band, the share of bands within 16, and the pixels only one of them shows. It then compares the
icons record by record. `-save` writes the rebuilt picture as a `.blp`, or, when it names a `.w3m` or `.w3x`, the map
with both files rebuilt, as the editor saves a changed one; `-v` lists the icons that differ. It exits 0
only when every icon matches. See [the editor's minimap](../docs/editor/minimap.md).

`-models` resolves every placement of a map's `war3map.doo` and `war3mapUnits.doo` to the model the editor's viewport
draws for it (`games/warcraft-3/common/w3_models.c`), through the map's own object data, in the map's archive and the
`-data` archives, and counts per layer those whose own model exists (apart, the custom objects'), whose model is
missing, the start locations, the random units and buildings, the ids no table lists, and the types (id and
variation) the editor keeps a model for; `-v` names each missing model and unlisted id. It exits 1 only when the map
or a table cannot be read. See [the editor's models](../docs/editor/models.md).

`-props` checks a map's `war3map.w3i` as World Editor 1.29.2 writes it (`games/warcraft-3/common/w3_props.c`): whether
the playable area and camera bounds follow the camera margins, and how many of its ten texts are `war3map.wts`
references, literal, empty or unresolved. `-set FIELD=TEXT` (`name`, `players`, `desc`, `author`, `loadTitle`,
`loadSub`, `loadText`, `prolTitle`, `prolSub`, `prolText`) and `-margins L,R,B,T` change them as the editor's Map
Properties dialog does, `-resize L,R,B,T` adds tiles at the map's sides (negative: takes them) with every file
after it as the dialog's Modify Map Bounds does (`w3_resize.c`; `-data` gives the tables the added pathing and shadows
are built from), and `-save` writes the map (test-assets makes `Maps/Launch-props.w3m` and `Maps/Launch-resized.w3m`
this way). It exits 0 only when the bounds follow the margins and every reference resolves. See
[the editor's Map Properties](../docs/editor/map-properties.md) and [map size](../docs/editor/map-size.md).

`-regions` checks every region of a map's `war3map.w3r` against what World Editor 1.29.2 gives a new one
(`games/warcraft-3/common/w3_regions.c`): edges on the 32-unit grid, at least a step wide and high, the colour's end
byte, an index of its own, a weather effect of the `-data` archives' `TerrainArt\Weather.slk` and a sound of the map's
`war3map.w3s`; it counts the regions still named "word NNN", those whose NNN is their index and those in World
Editor's colour. `-cameras` checks `war3map.w3c`'s cameras (near clipping 100, no roll, no z offset), counts those
still named "word NNN" with the next number, and those holding the game's default view. `-v` names the first record
breaking each rule; both exit 1 only when the map or its file cannot be read. `-add -region L,B,R,T -camera X,Y -save
<out>` adds a region and a camera of the default view as the editor's palettes add them (test-assets makes
`Maps/Launch-regions.w3m` this way). See [the editor's regions and cameras](../docs/editor/regions-and-cameras.md).

`-script` checks a map's `war3map.j` as World Editor 1.29.2 checks a script before it saves (`jass_check`,
`games/warcraft-3/jass/jcheck.c`), against `Scripts\common.j` and `Scripts\Blizzard.j` (the map's own, else the `-data`
archives'), and lists each error with its line and World Editor's name for it (`WESTRING_SCRIPTERR_<name>`). `-j`
puts another file in the script's place, and adds `war3map.j` to a map that has none, as a map New Map made;
`-save` writes the map only when the script has no error (test-assets makes `Maps/Launch-script.w3m` and
`Maps/Launch-newmap.w3m`/`.w3x` this way). It exits 0 only when the script has no error. See
[the editor's script](../docs/editor/script.md).

`-newmap` builds the map World Editor 1.29.2's File > New Map makes (`games/warcraft-3/common/w3_newmap.c`) at a map's
size, tileset, tile lists and camera margins and compares it with the map: the terrain's centre, its map edge vertex
by vertex, the playable area and the camera bounds, what a map keeps from New Map until its author resizes it. `-v`
prints what else New Map decides as the map holds it: the most common value of each field of the map edge's
vertices, the dry water level, `war3map.w3i`'s versions, flags, fog, players and forces, and where `war3map.wts`
numbers its texts from. It exits 0 when all four agree. Without a map, `-save` writes the map New Map makes from the
`-data` archives' World Editor files at `[WorldEditMisc]`'s size and tileset, with the default triggers of `UI\TriggerData.txt` in `war3map.wtg` and
`war3map.wct`, a `.w3x` in The Frozen Throne's format
(test-assets makes `Maps/Launch-newmap.w3m` and `.w3x` from the editor's fixture data). See
[the editor's New Map](../docs/editor/new-map.md).

`-jassgen` regenerates the parts of `war3map.j` World Editor 1.29.2 writes from the map's own files (the globals, the
Sounds, Regions, Cameras, Unit Creation, Items, Destructable Objects, item table and random group sections, config,
the player, team and ally-priority functions, the upgrade and tech tree sections, main;
`games/warcraft-3/common/w3_jassgen*.c`), compares each with the map's own (same, differs, absent, or in another form
and left alone; `-v` prints the first differing line), rewrites the script and checks it comes back byte for byte,
then writes the whole script from the map's `war3map.wtg` and `war3map.wct` and compares that too (or says why it
makes none: variables, parameters, custom text). It needs the `-data` archives for `UI\WorldEditData.txt`,
`UI\TriggerData.txt`, the unit, item and ability tables and the sound files, and exits 0 only when the rewrite leaves
the script as it is. With `-save` it writes the map as the editor's save does, the whole script for a map without
one, else its parts rewritten (test-assets makes `Maps/Launch-generated.w3m` and `.w3x` this way from a `-newmap`
map with a unit, a region and a camera added). See [the generated script](../docs/editor/map-script.md).

`-melee` lists the reasons a map is no melee map as World Editor 1.29.2 decides it
(`games/warcraft-3/common/w3_melee.c`: its `WESTRING_NOTMELEE_*` list, with the default triggers from the `-data`
archives' `UI\TriggerData.txt`) and exits 0 when `war3map.w3i`'s melee flag says the same; `-v` prints the flags, the
game data set and `war3map.wtg`'s size. See [melee maps](../docs/editor/melee.md).

`-imports` lists `war3map.imp`'s entries with their archive paths, whether the archive holds each file and how many
of the map's files name it (`games/warcraft-3/common/w3_imports.c`). `-set file=DISKFILE` imports that file below
`war3mapImported\` as the editor's Import Manager does (`-set path=PATH`: under that path, written whole), `-set
sound=1` makes its sound in `war3map.w3s` as the Sound Editor's Use As Sound, `-set region=N` gives region N that
sound, and `-save` writes the map (test-assets makes `Maps/Launch-sound.w3m` and `.w3x` this way, then `-jassgen
-save`). It exits 0 when every listed file is in the archive and every `-set` worked. See
[the Import Manager](../docs/editor/import-manager.md) and [the Sound Editor](../docs/editor/sound-editor.md). The
usage text of every mode is `tools/maptool_usage.inc`.

`-misc` reads a map's `war3mapMisc.txt` and `war3mapSkin.txt` with the `-data` archives' `Units\MiscMetaData.slk`
and `UI\SkinMetaData.slk` (`games/warcraft-3/common/w3_misc.c`): the keys, the ones no field names or whose value its
field does not take (`-v` names them), the `war3map.wts` references, and the keys the editor's text edit does not
find again; it exits 0 when there is none of the last and every reference resolves. `-set SECTION.KEY=VALUE` sets a
key as the Gameplay Constants and Game Interface dialogs do, `-set SECTION.KEY` takes it out, `-save` writes the map
(test-assets makes `Maps/Launch-misc.w3m` this way). See
[Gameplay Constants and Game Interface](../docs/editor/gameplay-constants.md).

`-scenario` prints `war3map.w3i`'s players (with their names and start locations), forces and scenario flags.
`-player N,TYPE,RACE` adds a player (controller and race as `war3map.w3i` numbers them), `-force I,FLAGS` sets a
force's flags (adding forces up to it), `-team N,I` puts a player in a force and `-unavailable ID` takes a unit from
every player, as the editor's Scenario dialog does (`games/warcraft-3/common/w3_scenario.c`); `-save` writes the map
with its script rewritten. New names come from the `-data` archives' `UI\WorldEditStrings.txt`. test-assets makes
`Maps/Launch-scenario.w3m` this way. See [the editor's Scenario dialog](../docs/editor/scenario.md).

Syntax:

```bash
build/bin/maptool -mpq "<archive.mpq>" -map "<file.w3m>"
build/bin/maptool -roundtrip "<file.w3m>" [-mpq "<archive.mpq>"] [-data "<War3.mpq>"]... [-save "<out.w3m>"] [-v]
build/bin/maptool -pathing "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -tileset "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -doodads "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -units "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v] [-set N:FIELD=VALUE]... [-save "<out.w3m>"]
build/bin/maptool -shadows "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-save "<out.shd>"]
build/bin/maptool -minimap "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-save "<out.blp>"] [-v]
build/bin/maptool -models "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -props "<file.w3m>" [-mpq "<archive.mpq>"] [-set FIELD=TEXT]... [-margins L,R,B,T] [-save "<out.w3m>"]
build/bin/maptool -regions "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -cameras "<file.w3m>" [-mpq "<archive.mpq>"] [-v]
build/bin/maptool -add "<file.w3m>" [-mpq "<archive.mpq>"] -region L,B,R,T -camera X,Y -save "<out.w3m>"
build/bin/maptool -script "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-j "<war3map.j>"] [-save "<out.w3m>"] [-v]
build/bin/maptool -jassgen "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -scenario "<file.w3m>" [-mpq "<archive.mpq>"] [-data "<War3.mpq>"]... [-player N,TYPE,RACE]... \
    [-force I,FLAGS]... [-team N,I]... [-unavailable ID]... [-save "<out.w3m>"]
build/bin/maptool -newmap "<file.w3m>" [-mpq "<archive.mpq>"] [-v]
build/bin/maptool -newmap -data "<War3.mpq>" [-data "<War3Local.mpq>"]... -save "<out.w3m|out.w3x>"
build/bin/maptool -melee "<file.w3m>" [-mpq "<archive.mpq>"] -data "<War3.mpq>" [-data "<War3x.mpq>"] [-v]
build/bin/maptool -imports "<file.w3m>" [-set file=Horn.wav] [-set sound=1] [-set region=0] [-save "<out.w3m>"]
tools/oww.py roundtrip            # every map of your .wc3data install
tools/oww.py jassgen              # the generated script and its trigger pieces against every one of them
tools/oww.py melee                # the melee rule against every one of them
```

Example:

```bash
build/bin/maptool -mpq "data/Warcraft III/War3.mpq" -map "Maps\\Campaign\\Human02.w3m"
build/bin/maptool -roundtrip "data/Warcraft III/Maps/FrozenThrone/(2)EchoIsles.w3x" -v
build/bin/maptool -roundtrip "Maps\\FrozenThrone\\Campaign\\HumanX01.w3x" -mpq "data/Warcraft III/War3x.mpq"
build/bin/maptool -pathing "data/Warcraft III/Maps/(4)LostTemple.w3m" -data "data/Warcraft III/War3.mpq" \
    -data "data/Warcraft III/War3x.mpq" -v
build/bin/maptool -tileset "data/Warcraft III/Maps/(4)LostTemple.w3m" -data "data/Warcraft III/War3.mpq" \
    -data "data/Warcraft III/War3x.mpq" -v
build/bin/maptool -doodads "data/Warcraft III/Maps/FrozenThrone/(2)EchoIsles.w3x" -data "data/Warcraft III/War3.mpq" \
    -data "data/Warcraft III/War3x.mpq" -v
build/bin/maptool -units "data/Warcraft III/Maps/(4)LostTemple.w3m" -data "data/Warcraft III/War3.mpq" -v
build/bin/maptool -units "data/Warcraft III/Maps/(4)LostTemple.w3m" -data "data/Warcraft III/War3.mpq" -set 3:gold=7777 -set 0:owner=1 -save LostTemple-units.w3m
build/bin/maptool -shadows "data/Warcraft III/Maps/(4)LostTemple.w3m" -data "data/Warcraft III/War3.mpq" \
    -data "data/Warcraft III/War3x.mpq"
build/bin/maptool -minimap "data/Warcraft III/Maps/FrozenThrone/(2)EchoIsles.w3x" -data "data/Warcraft III/War3.mpq" \
    -data "data/Warcraft III/War3x.mpq" -save EchoIsles.blp -v
build/bin/maptool -models "data/Warcraft III/Maps/FrozenThrone/(4)TwistedMeadows.w3x" \
    -data "data/Warcraft III/War3.mpq" -data "data/Warcraft III/War3x.mpq" -v
build/bin/maptool -props "data/Warcraft III/Maps/(4)LostTemple.w3m"
build/bin/maptool -props "data/Warcraft III/Maps/(4)LostTemple.w3m" -set "author=Me" -margins 4,4,4,4 -save LostTemple.w3m
build/bin/maptool -jassgen "data/Warcraft III/Maps/(4)LostTemple.w3m" -data "data/Warcraft III/War3.mpq" -v
build/bin/maptool -scenario "data/Warcraft III/Maps/(2)BootyBay.w3m" -data "data/Warcraft III/War3.mpq" \
    -data "data/Warcraft III/War3Local.mpq" -player 2,2,1 -force 0,3 -unavailable hfoo -save BootyBay.w3m
build/bin/maptool -newmap "data/Warcraft III/Maps/FrozenThrone/(4)TwistedMeadows.w3x" -v
build/bin/maptool -newmap -data "data/Warcraft III/War3.mpq" -data "data/Warcraft III/War3Local.mpq" \
    -data "data/Warcraft III/War3x.mpq" -data "data/Warcraft III/War3xLocal.mpq" -save New.w3x
build/bin/maptool -script New.w3x -data "data/Warcraft III/War3.mpq" -data "data/Warcraft III/War3x.mpq" \
    -j war3map.j -save New-scripted.w3x
build/bin/maptool -regions "data/Warcraft III/Maps/Scenario/(4)WarChasers.w3m" -data "data/Warcraft III/War3.mpq" -v
build/bin/maptool -cameras "Maps\\Campaign\\Human02Interlude.w3m" -mpq "data/Warcraft III/War3Local.mpq" -v
build/bin/maptool -add "data/Warcraft III/Maps/(4)LostTemple.w3m" -region -64,-64,64,64 -camera 0,0 -save LostTemple.w3m
```

## Notes

- Paths inside MPQs usually use forward slashes, but most tools accept either
  `\` or `/` on the command line.
- The `build/bin/...` paths are the default build outputs used by this repo.
- Git Bash and MSYS turn a `/d/...` argument into `D:\...` only when it holds no `'` or `[`; a path such as
  `/d/Warcraft III/Maps/(4)Lost Temple's.w3m` reaches the tool unconverted. Write `D:/...`, or set
  `MSYS_NO_PATHCONV=1` and pass Windows paths.

## `wc3_peasant_crowd_sim.py`

Deterministic Human02 resource-worker crowd simulation used to evaluate local avoidance policies independently of static routing. It seeds the logged Gold Mine/Town Hall corridor, runs 30-Peasant return and counterflow scenarios, and can stress randomized 30-Peasant layouts. The simulation and measured results are documented in [`docs/games/warcraft-3/worker-crowd-routing.md`](../docs/games/warcraft-3/worker-crowd-routing.md).

```sh
python3 tools/wc3_peasant_crowd_sim.py --stress-seeds 100
python3 tools/wc3_peasant_crowd_sim.py --stress-seeds 1000
```

Matplotlib is optional; without it the numeric simulation and CSV output still run.
